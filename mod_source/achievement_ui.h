// The selector in 1051 adds its buttons to WidgetManager as siblings.
// Keep the page and pedestal in that same coordinate system.
namespace Ach {
constexpr int Height=16150, MaxScroll=Height-650, Frames=75;
struct State {
    BYTE *selector,*wm,*entry,*page;
    int frame,scroll,speed,dir,pressed;
    bool opening,top;
    unsigned earned;
};
static State ui;
extern "C" int g_achMounted;
template<class T> static T& at(void* base,int offset) {
    return *reinterpret_cast<T*>((BYTE*)base+offset);
}
template<class ...T> static void method(void* self,int slot,T... args) {
    using Fn=void (__thiscall*)(void*,T...);
    ((Fn)(*(void***)self)[slot/4])(self,args...);
}
static void rect(void* widget,int x,int y,int w,int h) {
    method(widget,0xa0,x,y,w,h);
}
static void draw(void* g,Slot i,int x,int y) {
    auto art=!LangIsZh() && i<=TopHot && english[i]?english[i]:images[i];
    SbDrawImageAsm(g,art,x,y);
}
extern "C" void AchRegion(void*,Art*,float,float,const int*);
static void print1073(void* g,const wchar_t* text,int face,int x,int baseline,
                      int width,bool centered,int r,int green,int b) {
    auto& atlas=fonts[face];
    int old[4],rgb[]={r,green,b,255};
    memcpy(old,(BYTE*)g+0x30,16);
    memcpy((BYTE*)g+0x30,rgb,16);
    BYTE tint=at<BYTE>(g,0x48);
    at<BYTE>(g,0x48)=1;
    if(centered) {
        int n=0;
        for(auto p=text;*p;p++) n+=atlas.map[indices[*p]].advance;
        x-=n/2;
    }
    int pen=0;
    for(auto p=text;*p;++p) {
        auto& glyph=atlas.map[indices[*p]];
        if(pen+glyph.advance>width) {pen=0;baseline+=12;}
        if(glyph.rect[2]) AchRegion(g,atlas.texture,x+pen+glyph.dx,
            baseline-atlas.ascent+glyph.dy,glyph.rect);
        pen+=glyph.advance;
    }
    at<BYTE>(g,0x48)=tint;
    memcpy((BYTE*)g+0x30,old,16);
}
static void title(void* g,int index,int x,int y,int width,bool centered=false,bool large=false) {
    const auto& s=labels[index];
    if(LangIsZh()) {
        print1073(g,s.chinese,large?2:1,x,y,width,centered,
                  large?220:21,large?220:175,large?220:0);
    } else {
        auto f=SbFontPtr(large?0x6a7714:0x6a72ec);
        if(centered) x-=CursorNativeTextWidth(f,s.english)/2;
        SbTextRGBA(g,x,y,s.english,large?220:21,large?220:175,large?220:0,255,f,0,0);
    }
}
static void describe(void* g,int id,int x,int y,int width) {
    auto& label=labels[2*id+1];
    if(LangIsZh()) {
        print1073(g,label.chinese,0,x,y+10,width,false,255,255,255);
        return;
    }
    auto f=SbFontPtr(0x6a7630);
    const char* p=label.english;
    while(*p) {
        char line[128]={};
        int n=0,last=0;
        while(p[n]) {
            if(p[n]==' ') last=n;
            line[n]=p[n];
            if(CursorNativeTextWidth(f,line)>width && n) {
                if(last) n=last;
                line[n]=0;break;
            }
            ++n;
        }
        SbTextWhite(g,x,y+12,line,f,0,0);
        p+=n; while(*p==' ') ++p;
        y+=12;
    }
}
static int hit(void* widget,int x,int y) {
    if(widget==ui.entry)
        return !ui.frame && SbInRect(x,y,0,0,139,165)?1:0;
    if(ui.frame!=Frames || !ui.opening) return 0;
    if(SbInRect(x,y,120,35,130,80)) return 2;
    if(SbInRect(x,y,710,470,67,70)) return 3;
    return 0;
}
static int hover(void* widget) {
    return hit(widget,at<int>(ui.wm,0xe0)-at<int>(widget,0x30),
                     at<int>(ui.wm,0xe4)-at<int>(widget,0x34));
}
static Slot pedestalArt() {
    return ui.pressed==1 && hover(ui.entry)==1?Pressed:Pedestal;
}
// Both trophy cels include the pot, leaves and plinth. The 1073 selector
// paints them over the pedestal, leaving the lower inscription exposed.
// Derive both layers from the same BG_Left track, including during travel.
extern "C" void AchPedestalUnderlay(void* g,float trophyX,float trophyY) {
    // Unadjusted 1051 trophy offset (10,390), pedestal offset (20,480).
    draw(g,pedestalArt(),int(trophyX+10.f),int(trophyY+90.f));
}
static void __thiscall paint(BYTE* widget,void* g) {
    if(!ready || !ui.selector) return;
    if(widget==ui.entry) {
        // With no trophy there is no native trophy call to draw the base.
        if(!at<BYTE>(ui.selector,0x12c)) draw(g,pedestalArt(),0,0);
        return;
    }
    if(!ui.frame) return;
    const int hot=hover(widget);
    if(ui.frame==Frames) ClearClassicMargin(g);
    const int origin=at<int>(widget,0x34);
    if(origin>-225) draw(g,Header,0,0);
    for(int tile=1+(origin<-225?(-origin-225)/225:0);tile<=70 && origin+tile*225<600;++tile)
        draw(g,Tile,0,tile*225);
    constexpr int yPos[]={1125,2250,4500,6750,9000,11250,15875};
    for(int k=0;k<7;++k) {
        int y=yPos[k]+origin;
        if(y<600 && y>-225) draw(g,Slot(Book+k),0,yPos[k]);
    }
    if(hot==2) draw(g,Back,128,55);
    for(int id=0;id<Count;++id) {
        int x=120+290*(id%2),y=178+57*(id/2);
        if(origin+y>=600 || origin+y < -84) continue;
        DbgDrawImageScaled(g,icons[id][(ui.earned>>id)&1],x,y,.8f,.8f);
        title(g,2*id,x+70,y+16,212);
        describe(g,id,x+70,y+19,212);
    }
    if(origin>-570) {
        draw(g,Rock,700,450);
        draw(g,ui.top?(hot==3?TopHot:Top):(hot==3?MoreHot:More),700,450);
    }
}
static void __thiscall wheel(BYTE*,int delta) {
    if(ui.frame!=Frames || !delta) return;
    ui.dir=delta>0?-1:1;
    ui.speed=30;
}
static void __thiscall key(BYTE* self,int vk) {
    if(vk==VK_UP || vk==VK_DOWN) wheel(self,vk==VK_UP?1:-1);
    else if(vk==VK_ESCAPE) ui.opening=false;
}
static void __thiscall down(BYTE* w,int x,int y,int button,int) {
    ui.pressed=button==0?hit(w,x,y):0;
    if(ui.pressed) {
        auto app=at<void*>(ui.selector,0x8c);
        method(app,0x134,3);
        SbMarkDirty(w==ui.entry?ui.selector:w);
    }
}
static void __thiscall up(BYTE* w,int x,int y,int button,int) {
    int h=ui.pressed;
    ui.pressed=0;
    if(h==1) SbMarkDirty(ui.selector);
    if(button || !h || h!=hit(w,x,y)) return;
    if(h==1) {
        ui.opening=true;
        method(ui.wm,0x20,ui.page);
    } else if(h==2) ui.opening=false;
    else {
        ui.dir=ui.top?-1:1;
        ui.top=!ui.top;
        ui.speed=20;
    }
    LOG("ach: button=%d scroll=%d",h,ui.scroll);
}
static void __thiscall tick(BYTE* widget) {
    ((void (__thiscall*)(BYTE*))0x539d30)(widget);
    if(!ui.selector) return;
    if(widget==ui.page && ui.speed && ui.frame==Frames) {
        int y=ui.scroll+ui.dir*--ui.speed;
        ui.scroll=y<0?0:(y>MaxScroll?MaxScroll:y);
        rect(widget,0,-ui.scroll,800,Height);
#ifdef LEAFVZ_QA_ACH
        if(!ui.speed) LOG("ach: scroll=%d",ui.scroll);
#endif
    }
    if(hover(widget)) SbSetCursorEx(widget,1);
}
static void* vtable[0x118/4];
static BYTE* widget() {
    auto mem=((void* (__cdecl*)(size_t))0x61c130)(0x88);
    if(!mem) return nullptr;
    auto w=((BYTE* (__stdcall*)(void*))0x5396f0)(mem);
    at<void*>(w,0)=vtable;
    return w;
}
using Attach=void (__thiscall*)(BYTE*,BYTE*);
#include "achievement_award.h"
static void updateProfile();
static void menuUpdate();
static bool installEvents();
static void __thiscall added(BYTE* selector,BYTE* wm) {
    ((Attach)0x44bbc0)(selector,wm);
    if(ui.selector || !load()) return;
    static const bool installed=installAwards() && installEvents();
    if(!installed) { LOG("ach: incompatible event sites"); return; }
    ui={};
    ui.entry=widget(); ui.page=widget();
    if(!ui.page || !ui.entry) {
        if(ui.entry) method(ui.entry,0,1);
        if(ui.page) method(ui.page,0,1);
        return;
    }
    ui.selector=selector; ui.wm=wm;
    rect(ui.entry,-200,480,139,165);
    rect(ui.page,0,600,800,Height);
    method(wm,0xc,ui.entry);
    method(wm,0xc,ui.page);
    g_achMounted=1;
    updateProfile();
    present(selector,wm);
    LOG("ach: selector mounted selector=%p page=%p",selector,ui.page);
}
static void __thiscall removed(BYTE* selector,BYTE* wm) {
    if(selector==ui.selector) {
        detachPanel(selector);
        g_achMounted=0;
        for(auto w:{ui.page,ui.entry}) {
            method(wm,0x10,w);
            method(w,0,1);
        }
        ui={};
    }
    ((Attach)0x44bca0)(selector,wm);
}
// Same track lookup as 1051's selector buttons. The stock scene has its
// leftmost track at x=0, whereas the 1073 selector starts one canvas earlier.
static void anchor(BYTE* selector,BYTE* pedestal) {
    __asm__ __volatile__(
        "pushl $0x43f00000\n\t" // 480
        "pushl $0x41a00000\n\t" // 20
        "pushl $0x658aa4\n\t"
        "movl $0x44bb20,%%edx\n\tcall *%%edx"
        : "+a"(selector),"+D"(pedestal) : : "ecx","edx","memory","cc");
}
static int travel(int frame) {
    float t=frame/float(Frames);
    return int(600*t*t*(3-2*t)+.5f);
}
static void shift(int dy) {
    if(!dy) return;
    at<int>(ui.selector,0x34)+=dy;
    for(int o=0x90;o<=0xbc;o+=4)
        at<int>(at<BYTE*>(ui.selector,o),0x34)+=dy;
}
static void __thiscall selectorTick(BYTE* s) {
    const int old=ui.frame;
    if(ui.selector==s) shift(travel(old));
    ((void (__thiscall*)(BYTE*))0x44b2a0)(s);
    if(ui.selector!=s) return;
    menuUpdate();
    anchor(s,ui.entry);
    if(ui.opening && ui.frame<Frames) ++ui.frame;
    if(!ui.opening && ui.frame>0) --ui.frame;
    int distance=travel(ui.frame);
    shift(-distance);
    at<int>(ui.entry,0x34)-=distance;
    if(old!=ui.frame) {
        if(!ui.frame) {
            method(ui.wm,0x20,s);
            ui.scroll=ui.speed=0; ui.top=false;
        }
        rect(ui.page,0,600-distance-ui.scroll,800,Height);
        if(!ui.frame || ui.frame==Frames) LOG("ach: transition complete=%d",ui.frame);
    }
    SbMarkDirty(ui.page);
}

extern "C" void AchTrophy(),AchTrophyMouseY();
extern "C" { int g_achMounted=0; }
#include "achievement_progress.h"
#include "achievement_events.h"
static void install() {
    auto selector=(void**)0x665540;
    if(selector[0x50/4]!=(void*)0x44bbc0 || selector[0x54/4]!=(void*)0x44bca0 ||
       selector[0x58/4]!=(void*)0x44b2a0 || *(DWORD*)0x66f794!=0x539780 ||
       *(BYTE*)0x44aaee!=0xe8 || *(DWORD*)0x44aaef!=0x512570-0x44aaf3 ||
       memcmp((void*)0x44b13f,"\x8b\x88\xe4\0\0\0",6)) {
        LOG("ach: unsupported selector, skipped"); return;
    }
    memcpy(vtable,(void*)0x66f794,sizeof vtable);
    vtable[0x58/4]=(void*)tick;
    vtable[0x68/4]=(void*)paint;
    vtable[0xc0/4]=(void*)key;
    vtable[0xd4/4]=(void*)down;
    vtable[0xdc/4]=(void*)up;
    vtable[0xec/4]=(void*)wheel;
    DWORD old,unused;
    if(!VirtualProtect(selector,0x5c,PAGE_READWRITE,&old)) return;
    selector[0x50/4]=(void*)added;
    selector[0x54/4]=(void*)removed;
    selector[0x58/4]=(void*)selectorTick;
    VirtualProtect(selector,0x5c,old,&unused);
    SbPatchCall(0x44aaee,(void*)AchTrophy);
    SbPatchJmp(0x44b13f,(void*)AchTrophyMouseY,6);
    LOG("ach: native selector hooks ready");
}
} // Ach
