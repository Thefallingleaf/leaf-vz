// Included in Ach after the native Widget and font adapters.
struct Presentation {
    BYTE *owner,*wm,*panel,*focus;
    int ids[Count],count,age;
    bool pressed;
};
static Presentation panel;
static void message(void* g,int id,int format,int x,int y) {
    bool bar=format==40;
    int r=bar?253:224,green=bar?245:187,b=bar?173:98;
    // Both formats start with %s in the verified resource table.
    if(LangIsZh()) {
        wchar_t value[260];
        swprintf(value,260,L"%ls%ls",labels[id*2].chinese,labels[format].chinese+2);
        print1073(g,value,bar?2:1,x,y,740,true,r,green,b);
    } else {
        char value[260];
        snprintf(value,260,"%s%s",labels[id*2].english,labels[format].english+2);
        auto font=SbFontPtr(bar?0x6a7714:0x6a72ec);
        SbTextRGBA(g,x-CursorNativeTextWidth(font,value)/2,y,value,r,green,b,255,font,0,0);
    }
}
static void banner(void* g,int id) {
    int saved[4];
    memcpy(saved,(BYTE*)g+0x30,16);
    DbgSetColor(g,0,0,0,160);
    DbgGfxFill(g,0,476,800,100);
    message(g,id,40,400,535);
    memcpy((BYTE*)g+0x30,saved,16);
}
static bool overContinue(int x,int y) {
    return panel.age>=150+300*(panel.count-1)+100 && SbInRect(x,y,324,515,156,42);
}
static bool hoverContinue() {
    return overContinue(at<int>(panel.wm,0xe0),at<int>(panel.wm,0xe4));
}
static void __thiscall awardDraw(BYTE*,void* g) {
    if(!panel.count) return;
    ClearClassicMargin(g);
    draw(g,Award,0,0);
    title(g,42,400,358,780,true,true);
    int item=DbgClamp((panel.age-150)/300,0,panel.count-1);
    int t=panel.age-150-300*item;
    if(t<0) return;
    int id=panel.ids[item];
    float u=DbgClamp(t,0,100)/100.f;
    int y=750-int(328*u*u*(3-2*u)+.5f);
    SbDrawImageAsm(g,icons[id][1],220,y+10);
    message(g,id,41,450,y+25);
    describe(g,id,300,y+34,300);
    if(!overContinue(400,530)) return;
    int by=515+(panel.pressed && hoverContinue());
    SbDrawImageAt(g,0x6a79cc,324,by);
    if(hoverContinue()) SbDrawImageAt(g,0x6a77e0,324,by);
    if(LangIsZh()) print1073(g,L"继续",1,402,by+26,156,true,213,159,43);
    else {
        auto font=SbFontPtr(0x6a72ec);
        SbTextRGBA(g,402-CursorNativeTextWidth(font,"Continue")/2,by+26,
                   "Continue",213,159,43,255,font,0,0);
    }
}
static void __thiscall awardTick(BYTE* w) {
    ((void (__thiscall*)(BYTE*))0x539d30)(w);
    if(!panel.count) return;
    if(panel.age<150+300*(panel.count-1)+100) {
        ++panel.age;
        if((panel.age-150)%300==0 && panel.age>=150) {
            playSound();
            LOG("ach: presenting id=%d sound=%lu",panel.ids[(panel.age-150)/300],soundHandle);
        }
    }
    if(hoverContinue()) SbSetCursorEx(w,1);
    SbMarkDirty(w);
}
static void dismiss() {
    panel.count=0;
    rect(panel.panel,0,600,800,600);
    method(panel.wm,0x20,panel.focus);
    SbMarkDirty(panel.owner);
    LOG("ach: continue");
}
static void __thiscall awardDown(BYTE*,int x,int y,int button,int) {
    panel.pressed=!button && overContinue(x,y);
    if(panel.pressed) method(at<void*>(panel.wm,0x5c),0x134,3);
}
static void __thiscall awardUp(BYTE*,int x,int y,int button,int) {
    if(panel.pressed && !button && overContinue(x,y)) dismiss();
    panel.pressed=false;
}
static void __thiscall awardKey(BYTE*,int vk) {
    if(panel.count && overContinue(400,530) &&
       (vk==VK_RETURN || vk==VK_SPACE || vk==VK_ESCAPE)) dismiss();
}
static void* awardVtable[0x118/4];
static unsigned pending();
static void acknowledge(unsigned mask);
static void present(BYTE* owner,BYTE* wm) {
    if(!ready || panel.panel) return;
    unsigned mask=pending();
    if(!mask) return;
    auto w=widget();
    if(!w) return;
    at<void*>(w,0)=awardVtable;
    panel.owner=owner; panel.panel=w; panel.wm=wm;
    panel.focus=owner;
    for(int i=0;i<Count;++i)
        if(mask&(1u<<i)) panel.ids[panel.count++]=i;
    rect(w,0,0,ViewCanvasW(),600);
    method(wm,0xc,w);
    method(wm,0x20,w);
    acknowledge(mask);
}
static void detachPanel(BYTE* owner) {
    if(panel.owner!=owner) return;
    method(panel.wm,0x10,panel.panel);
    method(panel.panel,0,1);
    panel={};
}
static void checkTrophy();
static void __thiscall awardAdded(BYTE* w,BYTE* wm) {
    ((Attach)0x407740)(w,wm);
    checkTrophy();
    present(w,wm);
}
static void __thiscall awardRemoved(BYTE* w,BYTE* wm) {
    detachPanel(w);
    ((Attach)0x407750)(w,wm);
}
static bool installAwards() {
    auto slots=(void**)0x655b90;
    if(slots[0x50/4]!=(void*)0x407740 || slots[0x54/4]!=(void*)0x407750) return false;
    memcpy(awardVtable,(void*)0x66f794,sizeof awardVtable);
    awardVtable[0x58/4]=(void*)awardTick;
    awardVtable[0x68/4]=(void*)awardDraw;
    awardVtable[0xc0/4]=(void*)awardKey;
    awardVtable[0xd4/4]=(void*)awardDown;
    awardVtable[0xdc/4]=(void*)awardUp;
    DWORD old,unused;
    if(!VirtualProtect(slots,0x58,PAGE_READWRITE,&old)) return false;
    slots[0x50/4]=(void*)awardAdded;
    slots[0x54/4]=(void*)awardRemoved;
    VirtualProtect(slots,0x58,old,&unused);
    return true;
}
