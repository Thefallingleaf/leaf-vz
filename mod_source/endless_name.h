// Keep 5077's EditWidget and its selection, caret, focus and OK/Cancel.
// Its native indices are byte offsets. Convert them to character positions
// before modifying the string and convert back once the edit is complete.
static bool SbEncodeName(const wchar_t* text, char* out, int cap) {
    BOOL replaced = FALSE;
    bool utf8 = GetACP() == CP_UTF8;
    return WideCharToMultiByte(CP_ACP, utf8 ? WC_ERR_INVALID_CHARS : WC_NO_BEST_FIT_CHARS,
        text, -1, out, cap, nullptr, utf8 ? nullptr : &replaced) > 0 && !replaced;
}
static bool SbNameCharacter(wchar_t c) {
    return EsNameChar(c) || (c >= 0x3400 && c <= 0x9fff) || c == L'·' || c == L'（' || c == L'）';
}
static bool SbValidSaveName(const char* name) {
    wchar_t s[16];
    int length = MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, name, -1, s, 16) - 1;
    if (length <= 0 || s[0] == L'.' || s[0] == L' ' || s[length-1] == L'.' || s[length-1] == L' ') return false;
    for (int i=0; i<length; ++i) if (!SbNameCharacter(s[i])) return false;
    s[wcscspn(s, L".")] = 0;
    for (auto k : {L"CON", L"PRN", L"AUX", L"NUL"}) if (!_wcsicmp(s,k)) return false;
    if (wcslen(s)==4 && (!_wcsnicmp(s,L"COM",3) || !_wcsnicmp(s,L"LPT",3)) &&
        s[3]>=L'1' && s[3]<=L'9') return false;
    return true;
}

static bool SbEditNameMessage(HWND h, UINT msg, WPARAM key, LPARAM lp) {
    if (msg != WM_CHAR && msg != WM_UNICHAR && msg != WM_KEYDOWN && msg != WM_PASTE &&
        msg != WM_IME_COMPOSITION && msg != WM_IME_CHAR) return false;
    auto ed = g_sbNameEditor;
    auto wm = *(BYTE**)((BYTE*)g_esApp + 0x320);
    if (!wm || *(BYTE**)(wm+0x88) != ed) return false;
    if (msg == WM_UNICHAR && key == UNICODE_NOCHAR) return true;
    wchar_t add[64] = {};
    if (msg == WM_IME_COMPOSITION) {
        if (!(lp & GCS_RESULTSTR)) return false;
        auto mod = GetModuleHandleW(L"imm32.dll");
        auto get = (decltype(&ImmGetContext))GetProcAddress(mod,"ImmGetContext");
        auto read = (decltype(&ImmGetCompositionStringW))GetProcAddress(mod,"ImmGetCompositionStringW");
        auto release = (decltype(&ImmReleaseContext))GetProcAddress(mod,"ImmReleaseContext");
        if (!get || !read || !release) return false;
        HIMC context = get(h);
        if (!context) return false;
        LONG n = read(context, GCS_RESULTSTR, add, sizeof(add)-2);
        release(h,context);
        if (n <= 0 || n >= (LONG)sizeof(add)) return true;
    } else if (msg == WM_PASTE || (msg == WM_CHAR && key == 22)) {
        if (!OpenClipboard(h)) return true;
        auto data = GetClipboardData(CF_UNICODETEXT);
        auto src = data ? (const wchar_t*)GlobalLock(data) : nullptr;
        if (src) {
            wcsncpy(add,src,63);
            GlobalUnlock(data);
        }
        CloseClipboard();
        if (!add[0]) return true;
    } else if (msg == WM_KEYDOWN) {
        if (key != VK_BACK && key != VK_DELETE && key != VK_LEFT && key != VK_RIGHT &&
            key != VK_HOME && key != VK_END && !(key == 'A' && GetKeyState(VK_CONTROL)<0)) return false;
    } else {
        if (key == 8 || key == 1) return true;
        if (key < 32) return false;
        if (key > 0xffff || !SbNameCharacter((wchar_t)key)) return true;
        add[0] = (wchar_t)key;
    }
    auto& value = *(SelectorArt::PathString*)(ed+0x8c);
    if (value.size > 63 || value.size > value.capacity) return true;
    wchar_t text[64] = {};
    int n = MultiByteToWideChar(CP_ACP,MB_ERR_INVALID_CHARS,value.data(),-1,text,64)-1;
    if (n < 0) return true;
    int& cursor = *(int*)(ed+0xdc);
    int& anchor = *(int*)(ed+0xe0);
    auto index = [&](int pos) {
        if (pos >= (int)value.size) return n;
        for (; pos>0; --pos) {
            int i=MultiByteToWideChar(CP_ACP,MB_ERR_INVALID_CHARS,value.data(),pos,nullptr,0);
            if (i) return i;
        }
        return 0;
    };
    int a=index(cursor), b=anchor<0 ? a : index(anchor);
    int first=a<b?a:b, last=a>b?a:b;
    auto offset = [&](int i) {return i ? WideCharToMultiByte(CP_ACP,0,text,i,nullptr,0,nullptr,nullptr) : 0;};
    if (msg==WM_KEYDOWN && key!=VK_BACK && key!=VK_DELETE) {
        bool extend=GetKeyState(VK_SHIFT)<0;
        int next=key==VK_HOME ? 0 : key==VK_LEFT ? (!extend && a!=b ? first : (a>0?a-1:0)) :
                 key==VK_RIGHT ? (!extend && a!=b ? last : (a<n?a+1:n)) : n;
        anchor = key=='A' ? 0 : (extend?offset(b):-1);
        cursor = offset(next);
    } else {
        if (msg==WM_KEYDOWN && a==b) {
            if (key==VK_BACK && first>0) --first;
            if (key==VK_DELETE && last<n) ++last;
        }
        int size=(int)wcslen(add);
        if (n+size-(last-first)>15) return true;
        for (int i=0;i<size;++i) if (!SbNameCharacter(add[i])) return true;
        wmemmove(text+first+size,text+last,n-last+1);
        wmemcpy(text+first,add,size);
        char encoded[64];
        if (!SbEncodeName(text,encoded,sizeof(encoded))) return true;
        SelectorArt::PathString next = {};
        SbSetString(&next,encoded);
        using SetText=void (__thiscall*)(void*,const void*,bool);
        ((SetText)(*(void***)ed)[0x124/4])(ed,&next,true);
        SbDestroySexyString(&next);
        cursor = offset(first+size);
        anchor = -1;
    }
    ed[0x2c]=1;
    return true;
}
