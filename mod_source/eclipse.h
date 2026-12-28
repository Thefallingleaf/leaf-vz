#pragma once
#include "eclipse_rules.h"

// Included by pvzopt.cpp after the native drawing helpers. All gameplay state
// belongs to the game thread. No wall timers or worker-thread board writes.
extern "C" {
    volatile LONG g_eclipse = 0;
    void EclipseBank(), EclipseFinish(), EclipseChooser(), EclipseCanPlant(), EclipseMouse(), EclipseSun(), EclipseWave();
    void EclipseSleep(BYTE*, int);
    int EclipseEmpty(BYTE*, int, int);
}
static void WriteNamePtr(void*, const char*);
namespace Eclipse {
constexpr int baseMode = 37, saveSlot = 83;
static bool installed, launching;
constexpr DWORD titleSlot = 0x6a2bb4 + (baseMode-1)*24;
static const char* savedTitle;
static char zhTitle[48];
static const char* local(const char* en, const wchar_t* zh) {
    return LangIsZh() ? LangWideToGbk(zh) : en;
}
struct Round {
    BYTE* board;
    int gameId, last;
    Clock clock;
    bool armed;
    int bloomX, bloomY, flash, notice;
    const char* message;
    const wchar_t* zhMessage;
};
static Round round;
static int& field(BYTE* p, int off) { return *reinterpret_cast<int*>(p + off); }
static BYTE* ptr(BYTE* p, int off) { return *reinterpret_cast<BYTE**>(p + off); }
static bool playing(BYTE* b) {
    if (!g_eclipse || !b) return false;
    BYTE* app = ptr(b,0x8c);
    return app && ptr(app,0x768)==b && field(app,0x7f8)==baseMode && field(app,0x7fc)==3;
}
static void reset() {
    if (savedTitle) {
        WriteNamePtr((void*)titleSlot,savedTitle);
        savedTitle = nullptr;
    }
    g_eclipse = 0;
    round = {};
}
static void leaveIfMenu() {
    if (!g_eclipse || launching) return;
    BYTE* app = *reinterpret_cast<BYTE**>(0x6a9ec0);
    if (!app) return;
    int scene=field(app,0x7fc);
    if ((scene==1 || scene==7) && !ptr(app,0x768)) reset();
}
static void message(const char* s,const wchar_t* zh) {
    round.zhMessage = zh;
    round.notice = 180;
    round.message = s;
}
static bool launch() {
    BYTE* app = *reinterpret_cast<BYTE**>(0x6a9ec0);
    if (!installed || !app || field(app,0x338) || !ptr(app,0x82c) || ptr(app,0x768) || g_esOpen || g_sbScreen ||
        g_cursorUiOpen || g_debugUiOpen || g_editing) return false;
    int scene = field(app,0x7fc);
    bool home = scene == 1 && ptr(app,0x770);
    if (!home && !(scene == 7 && ptr(app,0x780))) return false;
    g_lawnApp = app;
    ModeNote(nullptr,baseMode);
    launching = true;
    savedTitle = *(const char**)titleSlot;
    WideCharToMultiByte(936,0,L"昼夜颠倒",-1,zhTitle,sizeof zhTitle,nullptr,nullptr);
    WriteNamePtr((void*)titleSlot,LangIsZh()?zhTitle:"Eclipse");
    g_eclipse = 1;
    LOG("eclipse: starting hidden challenge from scene %d",scene);
    DWORD close = home ? 0x44f9e0 : 0x44fd00;
    __asm__ __volatile__("movl %0, %%esi; call *%1"
        :: "r"(app), "r"(close) : "eax","ecx","edx","esi","cc","memory");
    __asm__ __volatile__("movl %0, %%esi; pushl $0; pushl $37; movl $0x44f560, %%eax; call *%%eax"
        :: "r"(app) : "eax","ecx","edx","esi","cc","memory");
    launching = false;
    return true;
}
static void begin(BYTE* b) {
    round = {};
    round.board = b;
    round.gameId = field(b,0x5790);
    field(b,0x5560) = startingSun;
    BYTE* bank = ptr(b,0x144);
    int n = bank ? field(bank,0x24) : 0;
    for (int i=0; i<n && i<int(std::size(hand)); ++i) {
        BYTE* pkt = bank+0x28+i*0x50;
        // SeedPacket::SetPacketType uses ESI, EDI, EDX in the English 1051 build.
        int imitater = -1;
        __asm__ __volatile__("movl $0x489b50, %%eax; call *%%eax"
            : "+d"(imitater) : "S"(pkt),"D"(hand[i]) : "eax","ecx","memory","cc");
    }
    LOG("eclipse: day, %d seeds, %d waves, %d sun",n,field(b,0x5564),startingSun);
}
template<class F> static void each(BYTE* b, int offset, int stride, int dead, F fn) {
    BYTE* a = ptr(b,offset);
    int n = field(b,offset+4);
    if (!a || n<1 || n>4096) return;
    for (int i=0; i<n; ++i) {
        BYTE* p = a+i*stride;
        if ((field(p,stride-4)&0xffff0000u) && !p[dead]) fn(p);
    }
}
static void apply(BYTE* b, bool flipped) {
    const bool night = round.clock.night;
    const int tick = round.clock.elapsed;
    int sleeps = 0, wakes = 0, kills = 0;
    each(b,0xac,0x14c,0x141,[&](BYTE* p) {
        if (p[0x142] || !p[0x144]) return;
        int id = field(p,0x24);
        // The imitater has no gameplay ability until the native transformation.
        if (id==48) return;
        auto t = plant(id);
        if (managesSleep(t)) {
            bool sleep = asleep(t,night);
            // Native daytime sleep also affects our all-hours mushrooms.
            // Put existing plants to sleep on transitions only, so a coffee
            // bean can wake one without being immediately undone next tick.
            if ((flipped || !sleep) && !!p[0x143] != sleep) {
                EclipseSleep(p,sleep);
                if (sleep) ++sleeps; else ++wakes;
            }
        }
        if (!flipped && !p[0x143]) {
            int& counter = field(p,0x58);
            // Cattail fires its second shot at precisely 50.
            if (id!=43 || (counter!=50 && counter!=51))
                counter += launchDelta(t,night,tick,counter);
            if (tick%100==0 && t.reaction==Reaction::Health) {
                int& hp = field(p,0x40);
                hp = healthAfter(hp,field(p,0x44),healthDelta(t,night));
            }
        }
    });
    if (flipped || tick%100 == 0) {
        each(b,0x90,0x15c,0xec,[&](BYTE* z) {
            if ((field(z,0x28)>=1 && field(z,0x28)<=3) || field(z,0x6c)<0 || !DbgZombieOk((const char*)z) || z[0xb8]) return;
            auto t = enemy(field(z,0x24));
            int& hp = field(z,0xc8);
            if (hp<=0) return;
            if (dies(t,night)) {
                using Die = void(__thiscall*)(void*);
                ((Die)0x530510)(z);
                ++kills;
            } else if (!flipped && z[0xba]) {
                hp = healthAfter(hp,field(z,0xcc),healthDelta(t,night));
            }
        });
    }
    if (flipped || kills || sleeps || wakes)
        LOG("eclipse: %s sun=%d cd=%d sleep=%d wake=%d perish=%d",
            night?"night":"day", field(b,0x5560),round.clock.cooldown,sleeps,wakes,kills);
}

extern "C" int EclipseTick(BYTE* b) {
    if (!playing(b)) return 0;
    int now = field(b,0x5568);
    if (round.board!=b || round.gameId!=field(b,0x5790) || now<round.last) begin(b);
    round.last = now;
    if (round.flash) --round.flash;
    if (round.notice) --round.notice;
    round.clock.tick(field(b,0x5560));
    apply(b,false);
    return round.clock.night;
}
extern "C" void EclipseFilter(BYTE* b) {
    if (!playing(b)) return;
    int w=field(b,0x557c);
    if (w<0 || w>=field(b,0x5564) || w>=100) return;
    auto slots = reinterpret_cast<int*>(b+0x6b4)+w*50;
    int replaced = 0;
    for (int i=0; i<50 && slots[i]>=0; ++i) {
        int next = spawn(slots[i],round.clock.night,w+i);
        replaced += next != slots[i];
        slots[i] = next;
    }
    LOG("eclipse: wave=%d night=%d replacements=%d",w+1,round.clock.night,replaced);
}
extern "C" int EclipseBlocked(BYTE* b,int id) {
    return playing(b) && !allowed(plant(id),round.clock.night);
}
constexpr int cardX=5, cardY=563, cardW=153, cardH=35;
extern "C" int EclipseClick(BYTE* b,int x,int y,int clicks) {
    if (!playing(b) || b!=round.board || b[0x164] || b[0x55fc] || b[0x560c]) return 0;
    int& sun=field(b,0x5560);
    BYTE* cursor=ptr(b,0x138);
    if (!cursor) return 0;
    if (clicks<0 && round.armed) { round.armed=false; return 1; }
    if (clicks<=0) return 0;
    int tool=field(cursor,0x30);
    if (tool) {
        round.armed=false;
        if (tool<=5) {
            int id=field(cursor,0x28);
            if (id==48) id=field(cursor,0x2c);
            if (EclipseBlocked(b,id)) {
                if (round.clock.night) message("Day seed only",L"只能在白天种植");
                else message("Night seed only",L"只能在夜晚种植");
            }
        }
        return 0;
    }
    if (x>=cardX && x<cardX+cardW && y>=cardY && y<cardY+cardH) {
        if (round.clock.cooldown) message("Recharging",L"冷却中");
        else if (!round.clock.ready(sun)) message("Need more sun",L"阳光不足");
        else { round.armed=!round.armed; round.notice=0; }
        return 1;
    }
    if (!round.armed) return 0;
    if (x<40 || x>=760 || y<80 || y>=580) { round.armed=false; return 0; }
    int col=(x-40)/80,row=(y-80)/100;
    bool empty = EclipseEmpty(b,col,row)==0;
    if (!round.clock.plantBloom(sun,empty)) {
        if (empty) message("Need more sun",L"阳光不足");
        else message("Pick empty lawn",L"请选择空地");
        return 1;
    }
    round.armed=false;
    round.bloomX=80+col*80;
    round.bloomY=130+row*100;
    round.flash=95;
    round.notice=0;
    apply(b,true);
    return 1;
}

static void box(void* g,int x,int y,int w,int h,unsigned rgb,int a=255) {
    DbgSetColor(g,rgb>>16,(rgb>>8)&255,rgb&255,a);
    DbgGfxFill(g,x,y,w,h);
}
static void bloom(void* g,int x,int y,int s) {
    // Two opposing crowns share one stem. The lit half swaps on activation.
    unsigned left=round.clock.night?0x97caff:0xffc74c;
    unsigned right=round.clock.night?0xffc74c:0x97caff;
    box(g,x-s,y,2*s,8*s,0x76ba66);
    box(g,x-5*s,y+4*s,4*s,2*s,0x8ecc61);
    box(g,x+s,y+3*s,4*s,2*s,0xb0e379);
    for (int i=-5;i<=5;++i) {
        int w=6-abs(i)/2;
        box(g,x-w*s,y+(i-2)*s,w*s,s,left);
        box(g,x,y+(i-2)*s,w*s,s,right);
    }
    box(g,x-2*s,y-4*s,4*s,4*s,0x372a52);
    box(g,x-s,y-3*s,2*s,2*s,0xfff4cc);
}
static void draw(void* g,BYTE* b) {
    if (round.board!=b || !playing(b)) return;
    bool night=round.clock.night;
    unsigned accent=night?0x9ddcff:0xffd170;
    auto font=SbFontPtr(0x6a7498);
    auto text=[&](int x,int y,const char* s,unsigned c) {
        if (font) SbTextRGBA(g,x,y,s,c>>16,(c>>8)&255,c&255,255,font,0,0);
    };
    if (night) {
        box(g,0,0,(int)g_canvasW,600,0x0f1d59,99);
        box(g,0,0,(int)g_canvasW,80,0x0f1d59,27);
    }
    if (round.flash) {
        int x=round.bloomX,y=round.bloomY;
        bloom(g,x,y,3);
        if (round.flash>65) box(g,0,0,(int)g_canvasW,600,accent,(round.flash-65)*3);
    }
    BYTE* bank=ptr(b,0x144);
    if (bank) for (int i=0;i<field(bank,0x24) && i<10;++i) {
        BYTE* p=bank+0x28+i*0x50;
        int id=field(p,0x34);
        auto t=plant(id,field(p,0x38));
        int x=field(bank,8)+field(p,8), y=field(bank,12)+field(p,12);
        unsigned c=t.affinity==Affinity::Day?0xffcb55:t.affinity==Affinity::Night?0x96d8ff:0xa6e39c;
        box(g,x,y+68,46,4,c);
        if (!allowed(t,night)) {
            box(g,x,y+6,46,56,0x11122d,143);
            text(x+4,y+36,night?local("DAY",L"白天"):local("NIGHT",L"夜晚"),c);
        }
    }
    box(g,cardX,cardY,cardW,cardH,round.armed?0xffffff:accent);
    box(g,cardX+2,cardY+2,cardW-4,cardH-4,0x172638);
    bloom(g,cardX+17,cardY+18,2);
    text(40,579,local("Duskbloom",L"暮晓花"),accent);
    char label[32];
    if (round.clock.cooldown) snprintf(label,sizeof label,local("%d s",L"%d 秒"),(round.clock.cooldown+99)/100);
    else snprintf(label,sizeof label,local("%d sun",L"%d 阳光"),cost);
    text(40,594,label,round.clock.ready(field(b,0x5560))?0xd4ffaa:0xffad85);
    box(g,160,568,305,28,0x102134,225);
    text(167,586,night?local("NIGHT",L"夜晚"):local("DAY",L"白天"),accent);
    char income[72];
    snprintf(income,sizeof income,local("Moonlight +%d / %ds",L"月光 +%d / %d 秒"),nightIncome,nightPeriod/100);
    text(230,586,round.notice?local(round.message,round.zhMessage):
        round.armed?local("Plant on empty lawn",L"选择空地，右键取消"):
        night?income:local("Eclipse   |   Sunlight",L"昼夜颠倒  晴空"),0xf2f3e5);
}
static void install() {
    const BYTE chooser[]={0x56,0x8b,0xb7,0x8c,0,0,0};
    const BYTE finish[]={0x51,0x53,0x55,0x56,0x8b,0xf0};
    const BYTE placement[]={0x83,0xec,0x18,0x53,0x55};
    const BYTE mouse[]={0x55,0x8b,0xec,0x83,0xe4,0xf8};
    auto calls=[](DWORD site,DWORD orig) {
        return *(BYTE*)site==0xe8 && *(DWORD*)(site+1)==orig-site-5;
    };
    if (!calls(0x415b2f,0x413a70) || !calls(0x413fdf,0x412ee0) ||
        !DebugPatchCode(0x41bee0,chooser,7,(void*)EclipseBank) ||
        !DebugPatchCode(0x452310,finish,6,(void*)EclipseFinish) ||
        !DebugPatchCode(0x40bd30,chooser,7,(void*)EclipseChooser) ||
        !DebugPatchCode(0x40e020,placement,5,(void*)EclipseCanPlant) ||
        !DebugPatchCode(0x411f20,mouse,6,(void*)EclipseMouse)) {
        LOG("eclipse: incompatible 1051 hooks; F8 disabled");
        return;
    }
    SbPatchCall(0x415b2f,(void*)EclipseSun);
    SbPatchCall(0x413fdf,(void*)EclipseWave);
    installed=calls(0x415b2f,(DWORD)EclipseSun) && calls(0x413fdf,(DWORD)EclipseWave);
    LOG("eclipse: F8 ready=%d",installed);
}
}
