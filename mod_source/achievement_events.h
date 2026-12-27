// Main-thread adapters for the verified 1051 EN executable. Inside Ach.
struct Session {
    Round round;
    BYTE* board;
    DWORD user;
    int mode,level,clock,until,id;
};
static Session run;
extern "C" { int g_achNotice=0; }
static bool active(BYTE* b) {
    return b && ownsProfile() && b==at<BYTE*>(app(),0x768) &&
        !g_adv6xActive && !g_esFreeOn && !g_moonMode &&
        unsigned(at<int>(app(),0x7f8))<=70;
}
static bool playing(BYTE* b) {
    return active(b) && run.board==b && run.user==account.value.user &&
        run.mode==at<int>(app(),0x7f8) && at<int>(app(),0x7fc)==3;
}
static void earn(unsigned mask,bool immediate=false) {
    if(!mask || !ownsProfile()) return;
    auto& p=account.value;
    mask&=all&~p.earned;
    if(!mask) return;
    p.earned|=mask;
    ui.earned=p.earned;
    if(immediate && playing(run.board) && run.clock>=run.until) {
        run.id=__builtin_ctz(mask);
        run.until=run.clock+250;
        g_achNotice=1;
        playSound();
    }
    LOG("ach: new=%05x mode=%d level=%d shown=%05lx",mask,run.mode,run.level,p.shown);
    if(!account.blocked) save();
}
static void checkTrophy() {
    // The game increments the trophy record after the victory observer.
    if(ownsProfile() && !(account.value.earned&bit(1)) &&
       at<int>(account.player,0x2c)>0 && goldTrophy()) earn(bit(1));
}
static void notice(void* g,void* b) {
    if(run.board==b && run.clock<run.until && playing(run.board)) {
        banner(g,run.id);
        if(g_achNotice==1) g_achNotice=2;
    }
}
static void maintenance() {
    if(g_achNotice==2) {
        acknowledge(bit(run.id));
        g_achNotice=3;
    }
    if(account.dirty && LONG(GetTickCount()-account.retry)>=0) save();
    bool flag=at<BYTE>(app(),0x8b8)!=0;
    if(flag!=mustache) {
        mustache=flag;
        earn(bit(19),true);
    }
}
static void menuUpdate() {
    static unsigned ticks;
    run={};
    g_achNotice=0;
    if(!ownsProfile()) {
        if((++ticks%20)==1) updateProfile();
        else ui.earned=0;
        return;
    }
    maintenance();
    if(++ticks%100==0) {
        // Catch shop purchases while its modal dialog is still on screen.
        unsigned extra=review()&~account.value.earned;
        if(extra) earn(extra);
    }
}
static void bindBoard(BYTE* b,bool fresh) {
    run={};
    g_achNotice=0;
    if(!active(b)) return;
    run.board=b;
    run.user=account.value.user;
    run.mode=at<int>(app(),0x7f8);
    run.level=at<int>(b,0x5550);
    run.round.known=fresh;
    LOG("ach: board mode=%d level=%d fresh=%d",run.mode,run.level,fresh);
}
extern "C" void AchBeginC(BYTE* b) { bindBoard(b,true); }
// Bind one sidecar to the exact stock save, including the player generation.
// A missing or stale sidecar cannot prove an absence of forbidden plants.
struct Checkpoint {
    DWORD magic,user;
    FILETIME created;
    int mode,level;
    BYTE hash[32];
    DWORD traits;
    int coins,giants;
    DWORD check;
};
static bool saveFingerprint(BYTE* hash) {
    char name[480];
    snprintf(name,sizeof name,"%s\\game%lu_%d.dat",EsDataDir(),run.user,run.mode);
    HANDLE f=CreateFileA(name,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(f==INVALID_HANDLE_VALUE) return false;
    DWORD size=GetFileSize(f,nullptr),n;
    auto data=size>0 && size<=16777216?(BYTE*)malloc(size):nullptr;
    bool ok=data && ReadFile(f,data,size,&n,nullptr) && n==size && fingerprint(data,n,hash);
    free(data);
    CloseHandle(f);
    return ok;
}
extern "C" void AchCheckpointC(BYTE* b,int loadGame) {
    if(!active(b)) return;
    if(loadGame) bindBoard(b,false);
    if(run.board!=b || run.user!=account.value.user || account.blocked ||
       run.mode!=at<int>(app(),0x7f8)) return;
    auto& r=run.round;
    Checkpoint cp={0x31435a56,run.user,account.value.created,run.mode,run.level};
    if(!saveFingerprint(cp.hash)) {
        LOG("ach: save fingerprint unavailable user=%lu mode=%d",run.user,run.mode);
        return;
    }
    char path[480];
    snprintf(path,sizeof path,"%s\\achievements\\game%lu_%d.dat",EsDataDir(),run.user,run.mode);
    if(loadGame) {
        Checkpoint disk;
        if(!readData(path,disk) || !matches(disk.created,cp.created) || disk.magic!=cp.magic ||
           disk.user!=cp.user || disk.mode!=cp.mode || disk.level!=cp.level ||
           memcmp(cp.hash,disk.hash,sizeof cp.hash) ||
           disk.traits>=32 || unsigned(disk.coins)>1000000 || unsigned(disk.giants)>1000000) {
            LOG("ach: unknown round history user=%lu mode=%d",run.user,run.mode);
            return;
        }
        r.known=disk.traits&1;
        r.pea=disk.traits&2;
        r.lobber=disk.traits&4;
        r.shroom=disk.traits&8;
        r.onlyShrooms=disk.traits&16;
        r.coins=disk.coins; r.giants=disk.giants;
        cp=disk;
    } else {
        cp.traits=r.known|r.pea<<1|r.lobber<<2|r.shroom<<3|r.onlyShrooms<<4;
        cp.coins=r.coins; cp.giants=r.giants;
        if(!replaceData(path,cp)) { LOG("ach: checkpoint write failed"); return; }
    }
    LOG("ach: checkpoint %s user=%lu mode=%d traits=%lu coins=%d giants=%d",
        loadGame?"restored":"saved",run.user,run.mode,cp.traits,r.coins,r.giants);
}
static int zombies(BYTE* b,bool yeti) {
    auto base=at<BYTE*>(b,0x90);
    int count=at<int>(b,0x94),total=0;
    if(!base || unsigned(count)>4096) return 0;
    for(int i=0;i<count;++i) {
        auto z=base+i*0x15c;
        if(!(at<DWORD>(z,0x158)&0xffff0000) || at<BYTE>(z,0xec)) continue;
        int type=at<int>(z,0x24),wave=at<int>(z,0x6c),phase=at<int>(z,0x28);
        if(yeti) {
            if(type==19 && wave>=0) return 1;
        } else if((type==23 || type==32) && at<BYTE>(z,0xba) &&
                  (phase<1 || phase>3) && wave!=-2 && wave!=-3) ++total;
    }
    return total;
}
static int flags(BYTE* b) {
    int result;
    __asm__ __volatile__("movl $0x413260,%%edx\n\tcall *%%edx"
        : "=a"(result),"+S"(b) : : "ecx","edx","memory","cc");
    return result;
}
extern "C" void AchFrameC(BYTE* b) {
    if(!active(b)) return;
    int t=at<int>(b,0x5568);
    // Loaded boards bypass NewGame. No proof of earlier plant choices.
    if(b!=run.board || t<run.clock || run.user!=account.value.user ||
       run.mode!=at<int>(app(),0x7f8)) bindBoard(b,false);
    run.clock=t;
    if(!playing(b)) return;
    maintenance();
    if(run.clock>=run.until) g_achNotice=0;
    unsigned missing=~account.value.earned;
    if(run.mode==50 && (missing&bit(18)) && at<int>(account.player,0xf4)>=100)
        earn(bit(18),true);
    if(!run.mode && run.level==40 && (missing&bit(10)) && zombies(b,true))
        earn(bit(10),true);
    if(run.mode>=11 && run.mode<=15 && (missing&bit(17)) && at<void*>(b,0x160))
        earn(survival(run.mode,flags(b)),true);
    if((run.mode==60 || run.mode==70) && at<void*>(b,0x160))
        earn(streak(run.mode,at<int>(at<void*>(b,0x160),0x6c)),true);
}
extern "C" int AchVictoryC(BYTE* a) {
    auto b=at<BYTE*>(a,0x768);
    if(!b || !at<BYTE>(b,0x55fc)) return 0;
    if(panel.owner==b) {
        if(panel.count) return 1;
        detachPanel(b);
        return 0;
    }
    if(!active(b) || run.board!=b || run.user!=account.value.user ||
       run.mode!=at<int>(a,0x7f8)) return 0;
    unsigned games=account.value.games;
    unsigned mask=run.round.win(run.mode,run.level,at<int>(b,0x554c),games);
    if(games!=account.value.games) {
        account.value.games=games;
        if(!account.blocked) save();
    }
    unsigned newly=mask&~account.value.earned;
    earn(mask);
    LOG("ach: victory mode=%d level=%d candidates=%05x",run.mode,run.level,mask);
    // 1051 skips AwardScreen on most adventure replays and repeat mini
    // wins. Keep the completed board until Continue, then let the stock
    // path advance the profile and choose the destination exactly once.
    auto p=account.player;
    bool replay=!run.mode && at<int>(p,0x2c)>0 && run.level<50 && run.level%10!=9;
    bool repeat=run.mode>=16 && run.mode<=35 && at<int>(p,0x2c+4*run.mode)>0;
    if(newly && (replay || repeat)) {
        present(b,at<BYTE*>(a,0x320));
        return panel.owner==b;
    }
    return 0;
}
extern "C" void AchPlantC(BYTE* b,int type,int imitater) {
    if(b==run.board && active(b)) run.round.plant(type,imitater);
}
extern "C" void AchCoinC(BYTE* coin,int expired) {
    if(playing(at<BYTE*>(coin,4))) earn(run.round.coin(at<int>(coin,0x58),expired),true);
}
extern "C" void AchSunC(BYTE* b,int amount) {
    if(playing(b) && amount>0 && at<int>(b,0x5560)>=8000) earn(bit(12),true);
}
extern "C" void AchBowlC(BYTE* p) {
    // Native code has already checked type 3 and the early adventure exception.
    if(playing(at<BYTE*>(p,4)) && at<int>(p,0x58)>=5) earn(bit(8),true);
}
static int* blast;
extern "C" void AchHitC(BYTE* z) {
    int phase=at<int>(z,0x28);
    if(blast && (at<BYTE>(z,0xec) || (phase>=1 && phase<=3))) ++*blast;
}
template<int source> static void __stdcall explode(BYTE* b,int row,int x,int y,
        int radius,int rows,int burn,int damage) {
    using Fn=void (__stdcall*)(BYTE*,int,int,int,int,int,int,int);
    bool track=playing(b) && !(account.value.earned&bit(source));
    int killed=0,before=track && source==13?zombies(b,false):0;
    int* previous=blast;
    blast=track && source!=13?&killed:nullptr;
    ((Fn)0x41d8a0)(b,row,x,y,radius,rows,burn,damage);
    blast=previous;
    if(!track) return;
    if(source==13) killed=before-zombies(b,false);
    earn(run.round.explosion(source,killed),true);
}
extern "C" void AchBegin(),AchFrame(),AchSave(),AchLoad(),AchVictory(),AchPlant(),AchPick(),AchExpire(),
    AchSun(),AchPickupSun(),AchBowl(),AchBurn(),AchDamage();
static bool installEvents() {
    struct Call {DWORD site,target;void* replacement;};
    const Call calls[]={
        {0x408d59,0x4820d0,(void*)AchSave},{0x44f80e,0x408de0,(void*)AchLoad},
        {0x40b000,0x40a550,(void*)AchBegin},{0x415b2f,0x413a70,(void*)AchFrame},
        {0x452722,0x4524f0,(void*)AchVictory},{0x4309d3,0x432dd0,(void*)AchPick},
        {0x431584,0x432dd0,(void*)AchExpire},{0x4667e0,0x41d8a0,(void*)explode<5>},
        {0x466a6a,0x41d8a0,(void*)explode<4>},{0x46d85b,0x41d8a0,(void*)explode<13>},
        {0x41d929,0x532b70,(void*)AchBurn},{0x41d93a,0x5317c0,(void*)AchDamage}
    };
    struct Jump {DWORD site;void* replacement;int length;const char* bytes;};
    const Jump jumps[]={
        {0x40d198,(void*)AchPlant,5,"\x5f\x5e\x5d\x5b\x59"},
        {0x462fef,(void*)AchBowl,7,"\x83\x47\x58\x01\x8b\x47\x58"},
        {0x430a11,(void*)AchPickupSun,6,"\x01\x88\x60\x55\0\0"},
        {0x41b960,(void*)AchSun,6,"\x01\x88\x60\x55\0\0"}
    };
    for(auto& c:calls)
        if(*(BYTE*)c.site!=0xe8 || *(DWORD*)(c.site+1)!=c.target-c.site-5) {
            LOG("ach: unexpected call %lx",c.site);return false;
        }
    for(auto& j:jumps)
        if(memcmp((void*)j.site,j.bytes,j.length)) {
            LOG("ach: unexpected bytes %lx",j.site);return false;
        }
    for(auto& c:calls) SbPatchCall(c.site,c.replacement);
    for(auto& j:jumps) SbPatchJmp(j.site,j.replacement,j.length);
    return true;
}
