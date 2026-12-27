// Test builds only. Fail closed outside the disposable workspace copy.
static bool QaIsolate() {
    wchar_t path[MAX_PATH], cwd[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, path, MAX_PATH) ||
        !GetCurrentDirectoryW(MAX_PATH, cwd)) return false;
    auto leaf = wcsrchr(path, L'\\');
    if (!leaf || _wcsicmp(leaf, L"\\PlantsVsZombies.exe")) return false;
    *leaf = 0;
    if (_wcsicmp(path, cwd) || !wcsstr(path, L"\\build\\LeafVZ-live2") ||
        GetFileAttributesW(L"userdata\\users.dat") == INVALID_FILE_ATTRIBUTES) return false;
    // BASS loads after the engine selects common appdata. Change its
    // existing appdata string to the local directory before profile load.
    auto folder = (SelectorArt::PathString*)0x6a533c;
    if (folder->capacity < 16 || folder->size > folder->capacity ||
        !strstr(folder->ptr, "PlantsVsZombies") || *(BYTE*)0x5af5a0 != 0x68 ||
        *(DWORD*)0x5af5a1 != (DWORD)folder) return false;
    const_cast<char*>(folder->ptr)[0] = 0;
    folder->size = 0;
    HKEY key, child;
#ifdef LEAFVZ_QA_SUITE
    if (!wcsstr(path,L"\\build\\LeafVZ-live2-ach-suite") ||
        GetFileAttributesW(L"fixture.qa")==INVALID_FILE_ATTRIBUTES) return false;
    const wchar_t* qaKey=L"Software\\LeafVZ-QA-Suite";
#elif defined(LEAFVZ_QA_ACH)
    const wchar_t* qaKey=getenv("LEAFVZ_QA_USER")?
        L"Software\\LeafVZ-QA-Ach-Test":L"Software\\LeafVZ-QA-Ach";
#else
    const wchar_t* qaKey=L"Software\\LeafVZ-QA-Live2";
#endif
    if (RegCreateKeyExW(HKEY_CURRENT_USER, qaKey, 0, nullptr,
            REG_OPTION_VOLATILE, KEY_ALL_ACCESS, nullptr, &key, nullptr) != ERROR_SUCCESS ||
        RegCreateKeyExW(key, kRegPath, 0, nullptr, REG_OPTION_VOLATILE,
                        KEY_ALL_ACCESS, nullptr, &child, nullptr) != ERROR_SUCCESS ||
        RegOverridePredefKey(HKEY_CURRENT_USER, key) != ERROR_SUCCESS) return false;
    RegCloseKey(child);
    if (RegGetDword(L"WindowW", 0) == 0) {
        RegSetDword(L"WindowW", 1920);
        RegSetDword(L"WindowH", 1080);
        RegSetDword(L"Layout", 1);
        RegSetDword(L"ScreenMode", 0);
        RegSetDword(L"LeafVZLanguage", 1);
        RegSetString(L"CurUser", L"2");
    }
#ifdef LEAFVZ_QA_ACH
    if (auto name=_wgetenv(L"LEAFVZ_QA_USER")) RegSetString(L"CurUser",name);
    bool wide=getenv("LEAFVZ_QA_WIDE")!=nullptr;
    // Match the QA viewport to the forced client size even after testing 16:9.
    RegSetDword(L"WindowRatio",wide?0:2);
    RegSetDword(L"WindowW",wide?1280:800);
    RegSetDword(L"WindowH",wide?720:600);
    RegSetDword(L"Layout",wide?atoi(getenv("LEAFVZ_QA_WIDE")):0);
    RegSetDword(L"LeafVZLanguage",getenv("LEAFVZ_QA_EN")?0:1);
    RegSetDword(L"ScreenMode",0);
    return true;
#else
    return RegGetDword(L"WindowW", 0) == 1920;
#endif
}

#ifdef LEAFVZ_QA_SUITE
static void QaAchievements();
#endif
static void QaPresent() {
    if (((SelectorArt::PathString*)0x6a533c)->size) ExitProcess(127);
#ifdef LEAFVZ_QA_SUITE
    if (!g_closing && GetCurrentThreadId()==GetWindowThreadProcessId(g_game,nullptr)) QaAchievements();
#endif
    // Check the stock title module before Click to Start, including the
    // configurations where MenuMusic::Update returns without a stream.
    static bool checkedTitle = false;
    auto app = *(BYTE**)0x6a9ec0;
    auto music = app ? *(BYTE**)(app + 0x83c) : nullptr;
    if (music && *(int*)(app + 0x7fc) == 3) {
        BYTE* board = *(BYTE**)(app + 0x768);
        if (board) {
            static int previous = -1;
            int mode = *(int*)(app + 0x7f8), bg = *(int*)(board + 0x554c);
            int tune = *(int*)(music + 8);
            int key = (mode * 32 + bg) * 64 + tune * 2 + music[0x40];
            if (key != previous) {
                LOG("qa: battle mode=%d bg=%d tune=%d paused=%d", mode, bg, tune, music[0x40]);
                previous = key;
            }
        }
    }
#ifdef LEAFVZ_QA_WAVES
    if (music && *(int*)(app+0x7fc)==3 && *(int*)(app+0x7f8)==15) {
        BYTE* b=*(BYTE**)(app+0x768);
        static int stage=1;
        if (b && !music[0x40]) {
            int& wave=*(int*)(b+0x557c);
            int& huge=*(int*)(b+0x55a4);
            int total=*(int*)(b+0x5564);
            if ((stage==1 || stage==3) && total>=10 && !huge) {
                wave=stage==1?9:total-1;
                *(int*)(b+0x559c)=6;
                ++stage;
            }
            if ((stage==2 || stage==4) && huge>0) {
                auto msg=*(BYTE**)(b+0x140);
                LOG("qa: wave=%d/%d duration=%d style=%d label=%d reanim=%d",wave+1,total,huge,*(int*)(msg+0x8c),msg[4],*(int*)(msg+0x290));
                ++stage;
            }
        }
    }
#endif
    if (!checkedTitle && music && *(int*)(app + 0x7fc) == 0 &&
        *(int*)(music + 8) == 7 && *(int*)(music + 12) == 1 && !music[0x41]) {
        HMODULE bass = GetModuleHandleW(L"bass_original.dll");
        auto config = (DWORD (WINAPI*)(DWORD))GetProcAddress(bass, "BASS_GetConfig");
        auto active = (DWORD (WINAPI*)(DWORD))GetProcAddress(bass, "BASS_ChannelIsActive");
        // 1051 Music::GetBassMusicHandle(ECX=Music*, EAX=MUSIC_FILE_MAIN_MUSIC).
        DWORD handle = 1;
        __asm__ __volatile__("call *%2" : "+a"(handle), "+c"(music)
                             : "r"(0x45ac20) : "edx", "memory", "cc");
        if (config && active && handle && active(handle) == 1) {
            LOG("qa: title ratio=%ld stretch=%ld tune=7 playing=1 module=%lu streamVolume=%lu",
                g_ratio, g_stretch, config(6), config(5));
            checkedTitle = true;
        }
    }
    static DWORD t = GetTickCount(), count;
    DWORD now = GetTickCount();
    ++count;
    if (now-t >= 2000) {
        LOG("qa: lang=%d fps=%.2f frames=%lu dt=%lu", LangIsZh(), count*1000./(now-t), count, now-t);
        count = 0;
        t = now;
    }
}
