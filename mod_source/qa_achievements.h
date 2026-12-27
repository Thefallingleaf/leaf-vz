// Test executable only. Drive the stock game's own factories and transitions.
// Never call achievement handlers, set award bits or edit an achievement file.
#ifndef LEAFVZ_QA_SUITE
#error Dedicated test build required
#endif
namespace AchTest {
using Ach::at;
static int failures,checks,step,wait,scenario;
static BYTE* a;
static BYTE* p;
static BYTE* b;
static bool busy,done;

static void check(int id,bool want,const char* why,bool prerequisite=true) {
    auto& state=Ach::account.value;
    bool have=(state.earned&(1u<<id))!=0;
    bool ok=prerequisite && have==want && Ach::ownsProfile() && !Ach::account.blocked &&
        !Ach::account.dirty && (!Ach::ui.selector || Ach::ui.earned==state.earned);
    if(state.earned || state.games) {
        Ach::Progress disk;
        ok=ok && Ach::readData(Ach::account.path,disk) &&
           memcmp(&disk,&state,sizeof disk)==0;
    }
    ++checks;
    if(!ok) ++failures;
    LOG("suite: id=%02d want=%d got=%d valid=%d %s mask=%05lx shown=%05lx games=%05lx %s",
        id,want,have,prerequisite,ok?"PASS":"FAIL",state.earned,state.shown,state.games,why);
}
static void finish() {
    LOG("suite: DONE case=%d checks=%d failures=%d app=%p",scenario,checks,failures,a);
    done=true;
}
static void start(int mode,int level=1) {
    LOG("suite: start mode=%d level=%d",mode,level);
    at<int>(p,0x24)=level;
    // Dismiss selector/challenge screen, PreNewGame, skip the chooser.
    if(at<void*>(a,0x770))
        __asm__ volatile("mov $0x44f9e0,%%eax; call *%%eax"::"S"(a):"eax","ecx","edx","memory","cc");
    if(at<void*>(a,0x778))
        __asm__ volatile("mov $0x44faf0,%%eax; call *%%eax"::"S"(a):"eax","ecx","edx","memory","cc");
    if(at<void*>(a,0x780))
        __asm__ volatile("mov $0x44fd00,%%eax; call *%%eax"::"S"(a):"eax","ecx","edx","memory","cc");
    __asm__ volatile("push $0; push %0; mov $0x44f560,%%eax; call *%%eax"
        ::"r"(mode),"S"(a):"eax","ecx","edx","memory","cc");
    b=at<BYTE*>(a,0x768);
    if(scenario!=10 && at<int>(a,0x7fc)==2)
        __asm__ volatile("mov $0x44f6b0,%%eax; call *%%eax"::"S"(a):"eax","ecx","edx","memory","cc");
    LOG("suite: started mode=%d scene=%d bg=%d board=%p",at<int>(a,0x7f8),at<int>(a,0x7fc),at<int>(b,0x554c),b);
}
static void endLevel() {
    // Let the engine's own CheckForGameEnd consume the level-complete flag.
    LOG("suite: complete mode=%d level=%d bg=%d pea=%d lob=%d mushroom=%d only=%d",
        at<int>(a,0x7f8),at<int>(b,0x5550),at<int>(b,0x554c),
        Ach::run.round.pea,Ach::run.round.lobber,Ach::run.round.shroom,Ach::run.round.onlyShrooms);
    at<BYTE>(b,0x55fc)=1;
}
static BYTE* plant(int type,int row,int col,int imitater=-1) {
    BYTE* result;
    // Board::AddPlant(row in EAX, board, column, type, imitater).
    int v[]={row,int(b),col,type,imitater};
    __asm__ volatile("push 16(%1);push 12(%1);push 8(%1);push 4(%1);mov (%1),%%eax;"
                     "mov $0x40d120,%%edx;call *%%edx"
        :"=a"(result):"r"(v):"edx","ecx","memory","cc");
    LOG("suite: plant type=%d actual=%d row=%d x=%d y=%d",type,at<int>(result,0x24),
        at<int>(result,0x1c),at<int>(result,8),at<int>(result,12));
    return result;
}
static BYTE* zombie(int type,int row,int x) {
    BYTE* z=b;
    __asm__ volatile("push %2;push %1;xor %%ebx,%%ebx;mov $0x40ddc0,%%edx;call *%%edx"
        :"+a"(z):"r"(type),"r"(row):"ebx","ecx","edx","memory","cc");
    at<int>(z,8)=x;
    at<float>(z,0x2c)=float(x);
    return z;
}
static void coin(int type,bool expired=false) {
    auto c=((BYTE* (__thiscall*)(BYTE*,int,int,int,int))0x40cb10)(b,320,250,type,0);
    if(expired) at<int>(c,0x3c)=1;
    __asm__ volatile("call *%1":"+a"(c):"r"(expired?0x431500:0x4309d0):"ecx","edx","memory","cc");
}
static void blast(int type,int row,int col,int count) {
    auto pl=plant(type,row,col);
    for(int i=0;i<count;++i) zombie(0,row,at<int>(pl,8)-20);
    ((void (__stdcall*)(BYTE*))0x4666a0)(pl);
    LOG("suite: blast type=%d targets=%d",type,count);
}
static void cob(int type,int row) {
    auto z=zombie(type,row,400);
    at<int>(z,0xc8)=1000;
    int y=at<int>(z,12)+88;
    BYTE* ball=b;
    __asm__ volatile("push $11;push %1;push $300000;push %2;push $380;mov $0x40d620,%%edx;call *%%edx"
        :"+a"(ball):"r"(row),"r"(y):"ecx","edx","memory","cc");
    at<float>(ball,0x38)=0.f;
    at<float>(ball,0x44)=1.f;
    at<int>(ball,0x74)=127;
    LOG("suite: cob target=%d row=%d head=%d wave=%d x=%d y=%d projectile=%d",
        type,row,z[0xba],at<int>(z,0x6c),at<int>(z,8),at<int>(z,12),at<int>(ball,0x5c));
    ((void (__stdcall*)(BYTE*))0x46d490)(ball);
    LOG("suite: cob target state=%d dead=%d hp=%d count=%d",at<int>(z,0x28),z[0xec],
        at<int>(z,0xc8),Ach::run.round.giants);
}
static void field() {
    switch(step++) {
    case 0: start(0,3);break;
    case 1: {
        at<int>(b,0x5560)=7974;
        coin(4);
        check(12,false,"sun-7999",at<int>(b,0x5560)==7999);
        at<int>(b,0x5560)=7975;
        coin(4);
        check(12,true,"sun-8000",at<int>(b,0x5560)==8000);
        break;
    }
    case 2:
        for(int i=0;i<29;++i) coin(1);
        check(11,false,"29-silver",Ach::run.round.coins==29);
        coin(2,true);coin(1);
        check(11,false,"expired-gold",Ach::run.round.coins==1);
        for(int i=0;i<28;++i) coin(2);
        coin(3);
        check(11,false,"diamond",Ach::run.round.coins==29);
        coin(2);
        check(11,true,"30-coins",Ach::run.round.coins==30);
        break;
    case 3:
        blast(4,0,1,0);check(4,false,"empty-mine");
        blast(4,0,5,1);check(4,true,"one-mine-kill");break;
    case 4:
        blast(2,2,1,5);blast(2,2,6,5);check(5,false,"two-groups-of-5");
        blast(2,4,1,9);check(5,false,"9-cherry");
        blast(2,4,6,10);check(5,true,"10-cherry");break;
    case 5: start(0,4);break;
    case 6:
        cob(23,0);check(13,false,"one-giant",Ach::run.round.giants==1);
        cob(0,2);check(13,false,"non-giant",Ach::run.round.giants==1);
        cob(32,4);check(13,true,"second-giant",Ach::run.round.giants==2);
        break;
    default: finish();
    }
}
static void adventure() {
    // Replay account: pair each disqualifying plant with a clean win.
    struct Row {int id,level,bg,type,mimic;bool expect;};
    static constexpr Row table[]={
        {7,21,2,48,0,false},{7,21,2,1,-1,true},
        {9,41,4,44,-1,false},{9,41,4,1,-1,true},
        {14,22,2,16,-1,false},{14,3,0,8,-1,true},
        {15,11,1,48,8,false},{15,11,1,35,-1,true}
    };
    if(step>=24) {finish();return;}
    auto& row=table[step/3];
    static bool valid;
    switch(step++%3) {
    case 0: start(0,row.level);break;
    case 1: {
        if(row.bg==4) plant(33,2,4);
        auto pl=plant(row.type,2,4,row.mimic);
        if(row.expect && row.id==14) plant(35,2,4);
        if(row.type==48) ((void (__stdcall*)(BYTE*))0x4679b0)(pl);
        valid=at<int>(b,0x554c)==row.bg && Ach::run.level==row.level && Ach::run.round.known;
        endLevel();break;
    }
    case 2: check(row.id,row.expect,row.expect?"qualified-win":"forbidden-plant",
                  valid && at<int>(p,0x24)==row.level+1 &&
                  (!row.expect || (Ach::account.value.shown&Ach::bit(row.id))));break;
    }
}
static void endless() {
    auto c=b?at<BYTE*>(b,0x160):nullptr;
    switch(step++) {
    case 0: start(60);break;
    case 1: case 4: at<int>(c,0x6c)=step==2?14:9;break;
    case 2: case 5:
        check(step==3?3:2,false,"one-short",at<int>(c,0x6c)==(step==3?14:9));
        __asm__ volatile("mov $0x429e50,%%eax;call *%%eax"::"D"(c):"eax","ecx","edx","memory","cc");
        LOG("suite: streak after next board=%d",at<int>(c,0x6c));
        break;
    case 3: check(3,true,"vase-15",at<int>(c,0x6c)==15);start(70);break;
    case 6: check(2,true,"IZ-10",at<int>(c,0x6c)==10);start(13);break;
    case 7:
        at<int>(c,0x6c)=9;
        at<int>(b,0x557c)=11;
        break;
    case 8:
        LOG("suite: survival flags=%d",Ach::flags(b));
        check(17,false,"19-flags",Ach::flags(b)==19);
        at<int>(c,0x6c)=10;at<int>(b,0x557c)=0;break;
    case 9:
        LOG("suite: survival flags=%d",Ach::flags(b));
        check(17,true,"20-flags",Ach::flags(b)==20);finish();break;
    }
}
static void discovery() {
    switch(step++) {
    case 0: start(0,39);break;
    case 1: zombie(19,1,515);break;
    case 2: check(10,false,"yeti-level-39");start(0,40);break;
    case 3: zombie(0,1,515);break;
    case 4: check(10,false,"level-40-normal");zombie(19,2,560);break;
    case 5: check(10,true,"level-40-yeti",Ach::zombies(b,true)>0);start(50);break;
    case 6: at<int>(p,0xf4)=99;break;
    case 7: check(18,false,"tree-99");at<int>(p,0xf4)=100;break;
    case 8: check(18,true,"tree-100");finish();break;
    }
}
static void bowl() {
    static BYTE* nut;
    if(step++==0) {start(17);return;}
    if(step==2) {
        nut=plant(3,2,1);
        for(int i=1;i<=5;++i) {
            int x=at<int>(nut,8);
            auto z=zombie(0,2,x);
            // Return the same rolling nut to lane centre before each hit.
            at<int>(nut,0x3c)=0;
            at<int>(nut,0x1c)=2;
            at<int>(nut,12)=280;
            __asm__ volatile("mov $0x462ce0,%%eax;call *%%eax"::"D"(nut):"eax","ecx","edx","memory","cc");
            LOG("suite: bowl x=%d y=%d hit=%d count=%d hp=%d",x,at<int>(nut,12),i,at<int>(nut,0x58),at<int>(z,0xc8));
            if(i>=4) check(8,i==5,i==5?"five-hits":"four-hits",at<int>(nut,0x58)==i);
        }
        finish();
    }
}
static void finale() {
    switch(step++) {
    case 0: start(0,49);break;
    case 1: endLevel();break;
    case 2: check(0,false,"first-run-49",at<int>(p,0x24)==50); start(0,50);break;
    case 3: endLevel();break;
    case 4: check(0,true,"first-run-50",at<int>(p,0x2c)==1 && Ach::panel.count>0);
        finish();break;
    }
}
static void trophies() {
    switch(step++) {
    case 0:
        for(int i=0;i<69;++i)
            if(i<10 || (i>=15 && i<35) || (i>=50 && i<59) || i>=60)
                at<int>(p,0x30+i*4)=10;
        at<int>(p,0x30+34*4)=0;
        for(int i=0;i<8;++i) at<int>(p,0x1c0+i*4)=1;
        wait=135;break;
    case 1:
        check(1,false,"47-trophies",!Ach::goldTrophy());
        check(6,false,"48-plants");
        at<int>(p,0x1e0)=1;
        wait=135;break;
    case 2:
        check(6,true,"49-plants");start(35);break;
    case 3: endLevel();break;
    case 4:
        check(1,true,"48-trophies",Ach::goldTrophy() && (Ach::account.value.shown&Ach::bit(1)));
        finish();break;
    }
}
static void minis() {
    int i=step/3;
    if(i==21) {finish();return;}
    int mode=i==0?16:15+i;
    switch(step++%3) {
    case 0:
        if(i==20) at<int>(p,0x2c+4*mode)=1; // already won before migration
        start(mode);break;
    case 1:endLevel();break;
    case 2:
        check(16,i==20,i==20?"20-distinct":i==1?"repeat-first":"partial-set",
            Ach::account.value.games==((1u<<(i?i:1))-1) &&
            (i!=20 || (at<int>(p,0x2c+4*mode)==2 && (Ach::account.value.shown&Ach::bit(16)))));
        break;
    }
}
static void typeKeys(const char* keys) {
    for(;*keys;++keys) {
        PostMessageW(g_game,WM_KEYDOWN,*keys,1);
        PostMessageW(g_game,WM_KEYUP,*keys,0xc0000001);
    }
}
static void mustache() {
    static bool original;
    switch(step++) {
    case 0: start(0,3);break;
    case 1: original=a[0x8b8];typeKeys("MUSTACH");break;
    case 2: check(19,false,"partial-code",a[0x8b8]==original);typeKeys("E");break;
    case 3: check(19,true,"toggle-on",a[0x8b8]!=original);typeKeys("MUSTACHE");break;
    case 4: check(19,true,"toggle-back",a[0x8b8]==original && (Ach::account.value.shown&Ach::bit(19)));finish();break;
    }
}
static void advance() {
    if(!step && !Ach::ui.selector) return;
    if(b && Ach::panel.owner==b && Ach::panel.count) {
        if(Ach::overContinue(400,530) && wait>=0) {
            LOG("suite: continue count=%d age=%d",Ach::panel.count,Ach::panel.age);
            typeKeys("\r");
            wait=-1;
        }
        return;
    }
    if(wait<0) wait=12;
    if(wait>0) {--wait;return;}
    wait=12;
    LOG("suite: case=%d step=%d scene=%d",scenario,step,at<int>(a,0x7fc));
    switch(scenario) {
    case 1: field();break;
    case 2: adventure();break;
    case 3: endless();break;
    case 4: discovery();break;
    case 5: bowl();break;
    case 6: finale();break;
    case 7: trophies();break;
    case 8: minis();break;
    case 9: mustache();break;
    case 10:
        if(!step) {start(13);++step;}
        else if(step==1 && at<int>(a,0x7fc)==3) {
            auto c=at<BYTE*>(b,0x160);
            at<int>(c,0x6c)=9;
            at<int>(b,0x557c)=20;
            at<int>(b,0x5600)=50;
            ++step;wait=750;
        } else if(step==2) {
            check(17,true,"round-change",at<int>(at<BYTE*>(b,0x160),0x6c)==10 && at<void*>(a,0x774));
            finish();
        }
        break;
    case 11:
        switch(step++) {
        case 0: start(0,21);break;
        case 1: plant(8,2,3);endLevel();break;
        case 2:
            check(7,true,"pool-and-mushrooms",at<int>(p,0x24)==22 && !Ach::pending());
            check(14,true,"both-shown",!Ach::panel.panel);start(0,21);break;
        case 3: plant(8,2,3);endLevel();break;
        case 4: check(7,true,"repeat-win",at<int>(p,0x24)==22 && !Ach::panel.panel);finish();break;
        }
        break;
    case 12:
        if(!step) {
            for(int i=0;i<8;++i) at<int>(p,0x1c0+i*4)=1;
            ++step;wait=130;
        } else if(step==1) {
            check(6,false,"before-shop");++step;
        } else if(at<int>(p,0x1e0)>0 && (Ach::account.value.earned&Ach::bit(6))) {
            check(6,true,"shop-purchase",at<int>(p,0x28)<55000);
            finish();
        }
        break;
    case 13:
        if(!step) {
            at<int>(p,0xf4)=99;at<int>(p,0x230)=1002;
            start(50);++step;wait=160;
        } else if(step==1) {
            check(18,false,"before-feeding",at<int>(p,0xf4)==99);++step;
        } else if(at<int>(p,0xf4)>=100 && (Ach::account.value.earned&Ach::bit(18))) {
            check(18,true,"tree-fed",at<int>(p,0xf4)==100 && at<int>(p,0x230)==1001);
            finish();
        }
        break;
    default: ExitProcess(129);
    }
}
}
static void QaAchievements() {
    using namespace AchTest;
    if(busy || done || !Ach::ownsProfile()) return;
    busy=true;
    if(!scenario) {
        FILE* f=fopen("fixture.qa","r");
        unsigned user=0;
        if(!f || fscanf(f,"%d%u",&scenario,&user)!=2 || !scenario || user!=Ach::account.value.user) ExitProcess(128);
        fclose(f);
        wait=120;
    }
    a=Ach::app();p=Ach::player();b=at<BYTE*>(a,0x768);
    advance();
    busy=false;
}
