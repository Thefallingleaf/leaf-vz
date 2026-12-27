// The achievements subdirectory in main_el.pak has its own image/font namespace.
#include <wincrypt.h>
#include <shlwapi.h>
namespace Ach {
using Art = SelectorArt::Image;
constexpr int Count=20;
enum Slot {
    Pedestal, Pressed, Header, Tile, Book, Gems, Chuzzle, Peggle, Pipe, Zuma, China,
    Back, Rock, More, MoreHot, Top, TopHot, Award, Sheet, Sound, Strings, Font12, Font15, Font28, Data12, Data15, Data28, FileCount
};
static const char* const files[FileCount]={
    "images\\achievements_pedestal.png", "images\\achievements_pedestal_press.png",
    "images\\selectorscreen_achievements_bg.png", "images\\acheesements_hole_tile.png",
    "images\\acheesements_bookworm.png", "images\\acheesements_bejeweled.png",
    "images\\acheesements_chuzzle.png", "images\\acheesements_peggle.png",
    "images\\acheesements_pipe.png", "images\\acheesements_zuma.png",
    "images\\acheesements_china.png", "images\\acheesements_back_highlight.png",
    "images\\acheesements_more_rock.png", "images\\acheesements_more_button.png",
    "images\\acheesements_more_button_highlight.png", "images\\acheesements_top_button.png",
    "images\\acheesements_top_button_highlight.png", "images\\challenge_background_new.jpg",
    "images\\acheesements_icons.png", "sounds\\achievement.ogg", "properties\\default.xml",
    "data\\dwarventodcraft12.png","data\\dwarventodcraft15.png","data\\houseofterror28.png",
    "data\\dwarventodcraft12.txt","data\\dwarventodcraft15.txt","data\\houseofterror28.txt"
};
static Art* images[Sheet];
static Art* english[TopHot+1];
static Art* icons[Count][2];
struct Line { char english[128]; wchar_t chinese[128]; };
static Line labels[Count*2+3];
static BYTE sound[15381];
static DWORD soundHandle;
static bool ready;
static void playSound() {
    auto& bass=MenuMusic::Original();
    if(!bass.create || !bass.play) return;
    if(!soundHandle) soundHandle=bass.create(TRUE,sound,0,sizeof sound,0);
    if(soundHandle) bass.play(soundHandle,TRUE);
}
static void releaseArt(Art*& a) {
    if(a) ((SelectorArt::Destroy)a->vt[0])(a,1);
    a=nullptr;
}
// The three verified 1073 text files share the same Unicode character list.
// Use their actual advances, offsets and source rectangles on 1051 Graphics.
struct Glyph { int rect[4],dx,dy,advance; };
struct Atlas {
    Art* texture;
    int ascent;
    Glyph map[1600];
};
static Atlas fonts[3];
static unsigned short indices[65536];
static int number(const char*& p) {
    while(*p && *p!='-' && (*p<'0'||*p>'9')) ++p;
    char* end;
    int v=(int)strtol(p,&end,10);
    p=end;
    return v;
}
static bool fontData(Atlas& font,const BYTE* data,int length) {
    char* text=(char*)malloc(length+1);
    if(!text) return false;
    memcpy(text,data,length); text[length]=0;
    const char *c=strstr(text,"Define CharList0"), *w=strstr(text,"Define WidthList0");
    const char *r=strstr(text,"Define RectList0"), *o=strstr(text,"Define OffsetList0");
    const char *asc=strstr(text,"LayerSetAscent");
    if(!c||!w||!r||!o||!asc) {free(text);return false;}
    const char* end=w;
    w+=17; r+=16; o+=18;
    font.ascent=number(asc);
    int count=0;
    while((c=strchr(c,'\''))!=nullptr && c<end) {
        ++c;
        if(*c=='\\') ++c;
        int size=(BYTE)*c<128?1:((BYTE)*c<224?2:3);
        wchar_t ch;
        if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,c,size,&ch,1) ||
           c[size]!='\'' || ++count>=1600) {free(text); return false;}
        c+=size+1;
        indices[ch]=count;
        Glyph& glyph=font.map[count];
        glyph.advance=number(w);
        for(int& v:glyph.rect) v=number(r);
        glyph.dx=number(o); glyph.dy=number(o);
    }
    free(text);
    LOG("ach: GOTY glyphs=%d ascent=%d",count,font.ascent);
    return count>1400;
}
static void unload() {
    for(auto& a:images) releaseArt(a);
    for(auto& a:english) releaseArt(a);
    for(auto& pair:icons) for(auto& a:pair) releaseArt(a);
    for(auto& f:fonts) releaseArt(f.texture);
    ready=false;
}
static Art* makeArt(const DWORD* src,int w,int h) {
    auto mem=((void* (__cdecl*)(size_t))0x61c130)(0xec);
    if(!mem) return nullptr;
    auto a=((Art* (__stdcall*)(void*))0x56b910)(mem);
    ((SelectorArt::SetBits)SelectorArt::kSetBits)(a,src,w,h,1);
    return a;
}
// The verified 1073 PNGs carry their own Chinese lettering. Only replace
// the inscriptions in a private English copy. Keep the original hit boxes.
static void clearInscription(DWORD* pixels,int stride,int left,int right,
                             int top,int bottom,float slope=0) {
    auto row=[&](int x,int y) {
        return (y+int((right-x)*slope+.5f))*stride+x;
    };
    // Blend all four surrounding edges. Sampling along the pedestal's
    // incline keeps the lettering below the lip and away from the grass.
    for(int y=top+1;y<bottom;++y) {
        DWORD a=pixels[row(left,y)],b=pixels[row(right,y)];
        for(int x=left+1;x<right;++x) {
            DWORD c=pixels[row(x,top)],d=pixels[row(x,bottom)];
            int dx=(x-left)*(right-x),dy=(y-top)*(bottom-y);
            DWORD rgb=0xff000000;
            for(int shift=0;shift<24;shift+=8) {
                auto channel=[&](DWORD pixel){return (pixel>>shift)&255;};
                unsigned across=channel(a)*(right-x)+channel(b)*(x-left);
                unsigned down=channel(c)*(bottom-y)+channel(d)*(y-top);
                rgb|=((across*dy+down*dx)/((right-left)*dy+(bottom-top)*dx))<<shift;
            }
            pixels[row(x,y)]=rgb;
        }
    }
}
static bool inscribe(Bitmap& dest,const char* text,float cx,float cy,float w,float h,
                     float angle,DWORD ink,DWORD edge) {
    constexpr int sw=384,sh=56;
    DWORD mask[sw*sh];
    auto font=SbFontPtr(0x6a7714);
    if(!font || !NativeStoneMask(font,text,strlen(text),40,mask,sw,sh)) return false;
    int l=sw,r=-1,t=sh,b=-1;
    for(int y=0;y<sh;++y) for(int x=0;x<sw;++x) {
        auto& v=mask[y*sw+x];
        v=(v&255)<<24;
        if(!v) continue;
        if(x<l) l=x;
        if(x>r) r=x;
        if(y<t) t=y;
        if(y>b) b=y;
    }
    if(l>r || t>b) return false;
    Graphics gr(&dest);
    gr.SetPixelOffsetMode(PixelOffsetModeHalf);
    gr.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    gr.TranslateTransform(cx,cy);
    gr.RotateTransform(angle);
    auto layer=[&](DWORD rgb,float dy) {
        for(auto& v:mask) v=(v&0xff000000)|rgb;
        Bitmap glyph(sw,sh,sw*4,PixelFormat32bppARGB,(BYTE*)mask);
        return gr.DrawImage(&glyph,RectF(-w*.5f,dy-h*.5f,w,h),float(l),float(t),
                            float(r-l+1),float(b-t+1),UnitPixel)==Ok;
    };
    return layer(edge,1.f) && layer(ink,0.f);
}
static bool localizeStone(Slot i,DWORD* px,int w,int h) {
    constexpr DWORD black=0x09080e, bevel=0x9190a0;
    Bitmap surface(w,h,w*4,PixelFormat32bppARGB,(BYTE*)px);
    switch(i) {
    case Pedestal: case Pressed:
        if(w!=139 || h!=165) return false;
        clearInscription(px,w,63,114,100,133,.32f);
        return inscribe(surface,"ACHIEVEMENTS",86,125,81,15,-18,
                        i==Pressed?0xfffb94:black,i==Pressed?0x5c4114:bevel);
    case Header:
        if(w!=800 || h!=225) return false;
        clearInscription(px,w,139,207,54,93);
        clearInscription(px,w,345,439,62,107);
        return inscribe(surface,"BACK",173,74,66,23,-10,black,bevel) &&
               inscribe(surface,"ACHIEVEMENTS",400,84,240,32,0,0xffdc78,0x453129);
    case Back:
        if(w!=93 || h!=39) return false;
        memset(px,0,w*h*4);
        return inscribe(surface,"BACK",45,19,66,23,-10,0x39ff24,0x175308);
    case More: case MoreHot: case Top: case TopHot: {
        if(w!=92 || h!=120) return false;
        bool top=i==Top || i==TopHot,hot=i==TopHot || i==MoreHot;
        // Keep the original directional arrow and its highlighted variant.
        if(top) memset(px+62*w,0,(h-62)*w*4);
        else memset(px,0,56*w*4);
        return inscribe(surface,top?"TOP":"MORE",43,top?73:44,top?37:51,16,-4,
                        hot?0xffce15:black,hot?0x9b4d0d:bevel);
    }
    default:return false;
    }
}
static bool decode(Slot i,const BYTE* data,int length) {
    if(i>=Data12) return fontData(fonts[i-Data12],data,length);
    if(i==Sound) {
        if(length!=sizeof sound) return false;
        memcpy(sound,data,length);
        return true;
    }
    if(i==Strings) {
        if(length!=3593) return false;
        char xml[3594]={};
        memcpy(xml,data,length);
        const char* next=strstr(xml,"<String id=\"Home Lawn Security\"");
        for(auto& line:labels) {
            if(!next || !(next=strstr(next,"<String id=\""))) return false;
            next+=12;
            const char* end=strstr(next,"\">");
            if(!end || end-next>=128) return false;
            memcpy(line.english,next,end-next);
            next=end+2;
            end=strstr(next,"</String>");
            if(!end || !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,next,end-next,line.chinese,127))
                return false;
            next=end+9;
        }
        return !strcmp(labels[39].english,"Enable Mustache Mode") &&
               !strcmp(labels[42].english,"ACHIEVEMENTS");
    }
    // GDI+ only decodes PNG/JPEG. Rendering goes through the native DDImage.
    auto stream=SHCreateMemStream(data,length);
    if(!stream) return false;
    bool ok=false;
    {
        Bitmap img(stream);
        int w=img.GetWidth(),h=img.GetHeight();
        BitmapData bits={};
        Rect r(0,0,w,h);
        if(w>0 && h>0 && w<=1840 && h<=1748 &&
           img.LockBits(&r,ImageLockModeRead,PixelFormat32bppARGB,&bits)==Ok) {
            if(i>=Font12 && bits.Stride==4*w) {
                auto& f=fonts[i-Font12];
                f.texture=makeArt((DWORD*)bits.Scan0,w,h);
                ok=f.texture!=nullptr;
            } else if(i==Sheet && w==512 && h==256) {
                ok=true;
                for(int id=0;id<Count;++id) {
                    DWORD cell[70*70];
                    for(int y=0;y<70;++y) {
                        auto row=(DWORD*)((BYTE*)bits.Scan0+(id/7*70+y)*bits.Stride);
                        memcpy(cell+70*y,row+id%7*70,70*4);
                    }
                    icons[id][1]=makeArt(cell,70,70);
                    for(auto& c:cell) c=(c&0xffffff)|((((c>>24)*32+127)/255)<<24);
                    icons[id][0]=makeArt(cell,70,70);
                    ok=ok && icons[id][0] && icons[id][1];
                }
            } else if(i<Sheet && bits.Stride==4*w) {
                images[i]=makeArt((DWORD*)bits.Scan0,w,h);
                ok=images[i]!=nullptr;
                if(ok && (i<=Header || i==Back || (i>=More && i<=TopHot))) {
                    auto px=(DWORD*)malloc(w*h*4);
                    if(px) memcpy(px,bits.Scan0,w*h*4);
                    if(px && localizeStone(i,px,w,h)) english[i]=makeArt(px,w,h);
                    free(px);
                    ok=english[i]!=nullptr;
                }
            }
            img.UnlockBits(&bits);
        }
    }
    stream->Release();
    return ok;
}
static bool fingerprint(const BYTE* bytes,DWORD size,BYTE* digest) {
    HCRYPTPROV ctx=0;
    HCRYPTHASH hash=0;
    DWORD len=32;
    bool ok=CryptAcquireContextW(&ctx,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(ctx,CALG_SHA_256,0,0,&hash) && CryptHashData(hash,bytes,size,0) &&
        CryptGetHashParam(hash,HP_HASHVAL,digest,&len,0) && len==32;
    if(hash) CryptDestroyHash(hash);
    if(ctx) CryptReleaseContext(ctx,0);
    return ok;
}
// Read only the catalog and the selected resources. Don't make a second
// decoded copy of the entire bilingual PAK or depend on its entry order.
static bool parse(const BYTE* bytes,DWORD size) {
    constexpr char prefix[]="achievements\\";
    constexpr DWORD capacity=5343437; // 27 little-endian lengths + payloads
    constexpr BYTE expected[32]={
        0x6a,0x95,0x2b,0x4f,0xb2,0x3e,0x38,0x30,0x58,0x69,0xd4,0x70,0x05,0xb5,0x6f,0x78,
        0x74,0x03,0xcb,0xf0,0x13,0x47,0x2c,0xb5,0x15,0x44,0x6e,0x1a,0x79,0xdd,0xd6,0xa2};
    auto read32=[&](DWORD pos) {
        DWORD v;
        memcpy(&v,bytes+pos,4);
        return v^0xf7f7f7f7u;
    };
    if(size<9 || read32(0)!=0xbac04ac0 || read32(4)!=0) return false;
    DWORD start[FileCount]={},length[FileCount]={},p=8,pos=0;
    while(p<size && bytes[p]==0xf7) {
        if(size-p<14) return false;
        DWORD n=bytes[p+1]^0xf7;
        if(size-p<14+n) return false;
        DWORD k=read32(p+2+n);
        if(k>size-pos) return false;
        char key[256]={};
        for(DWORD j=0;j<n;++j) key[j]=char(bytes[p+2+j]^0xf7);
        if(!strncmp(key,prefix,sizeof(prefix)-1)) {
            for(int j=0;j<FileCount;++j) {
                if(strcmp(key+sizeof(prefix)-1,files[j])) continue;
                if(length[j] || !k) return false;
                start[j]=pos;
                length[j]=k;
                break;
            }
        }
        pos+=k;
        p+=14+n;
    }
    if(p>=size || bytes[p++]!=(0x80^0xf7) || pos!=size-p) return false;
    // Bind each length and payload to its slot before decoding. Unrelated
    // changes to other modes and languages do not invalidate this checksum.
    auto data=(BYTE*)malloc(capacity);
    if(!data) return false;
    DWORD used=0;
    for(int j=0;j<FileCount;++j) {
        DWORD len=length[j];
        if(!len || capacity-used<4 || len>capacity-used-4) {free(data);return false;}
        memcpy(data+used,&len,4);
        used+=4;
        const BYTE* src=bytes+p+start[j];
        start[j]=used;
        for(DWORD i=0;i<len;++i) data[used++]=src[i]^0xf7;
    }
    BYTE digest[32];
    bool ok=used==capacity && fingerprint(data,used,digest) && !memcmp(digest,expected,32);
    for(int j=0;ok && j<FileCount;++j) {
        ok=decode(Slot(j),data+start[j],length[j]);
        if(!ok) LOG("ach: invalid %s",files[j]);
    }
    free(data);
    return ok;
}
static bool load() {
    if(ready) return true;
    wchar_t path[MAX_PATH]={};
    DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(!n || n>=MAX_PATH) return false;
    auto leaf=wcsrchr(path,L'\\');
    constexpr wchar_t name[]=L"main_el.pak";
    if(!leaf || (leaf+1-path)+sizeof(name)/sizeof(*name)>MAX_PATH) return false;
    memcpy(leaf+1,name,sizeof name);
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(file==INVALID_HANDLE_VALUE) {LOG("ach: cannot open main_el.pak");return false;}
    LARGE_INTEGER size={};
    HANDLE mapping=GetFileSizeEx(file,&size) && size.QuadPart>0 && size.QuadPart<=0x7fffffff
        ?CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr):nullptr;
    CloseHandle(file);
    auto view=mapping?(const BYTE*)MapViewOfFile(mapping,FILE_MAP_READ,0,0,0):nullptr;
    if(mapping) CloseHandle(mapping);
    EnsureGdiplus();
    ready=view && parse(view,size.LowPart);
    if(view) UnmapViewOfFile(view);
    if(!ready) unload();
    LOG("ach: main_el.pak resources=%d localized pairs=%d bytes=%lu",ready,ready?Count:0,size.LowPart);
    return ready;
}
} // Ach
