// 1051 keeps pointers to the same DDImage in the selector, button widgets
// and animation tracks. Refresh these images in place on the UI thread.
namespace SelectorArt {
struct PathString {
    DWORD proxy;
    union { char local[16]; const char* ptr; };
    DWORD size, capacity;
    const char* data() const { return capacity < 16 ? local : ptr; }
};
static_assert(sizeof(PathString) == 28);
struct Image {
    void** vt;
    DWORD drawn;
    PathString path;
    int w, h;
};
static_assert(offsetof(Image, w) == 0x24);
struct Decoded {
    void** vt;
    int w, h;
    DWORD* pixels;
    void release() { ((void* (__thiscall*)(Decoded*, int))vt[0])(this, 1); }
};
using SetBits = void (__thiscall*)(Image*, const DWORD*, int, int, int);
using Destroy = void* (__thiscall*)(Image*, int);
using GetBits = DWORD* (__thiscall*)(Image*);
using Decode = Decoded* (__cdecl*)(const PathString*, int);
static constexpr DWORD kDDImage = 0x67238c;
static constexpr DWORD kSetBits = 0x592e10;
static constexpr DWORD kDestroy = 0x56b8f0;
static SRWLOCK lock = SRWLOCK_INIT;
static Image* live[64] = {};
static bool installed = false;

static bool Localized(const PathString& path) {
    if (path.size < 12 || path.size >= MAX_PATH || path.size > path.capacity) return false;
    const char* name = path.data();
    if (!name) return false;
    const char* leaf = name;
    for (DWORD i = 0; i < path.size; ++i)
        if (name[i] == '\\' || name[i] == '/') leaf = name + i + 1;
    if (!_strnicmp(leaf, "SelectorScreen_", 15)) leaf += 15;
    else if (_strnicmp(leaf, "options_menuback", 16)) return false;
    static const char* const art[] = {
        "options_menuback", "Almanac", "AlmanacHighlight", "Help1", "Help2",
        "Options1", "Options2", "Quit1", "Quit2", "Store", "StoreHighlight",
        "ZenGarden", "ZenGardenHighlight", "Adventure_button", "Adventure_highlight",
        "BG_Right", "Challenges_button", "Challenges_highlight",
        "StartAdventure_Button1", "StartAdventure_Highlight",
        "Survival_button", "Survival_highlight", "Vasebreaker_button",
        "Vasebreaker_highlight", "WoodSign1", "WoodSign2", "WoodSign2_press"
    };
    const size_t len = strcspn(leaf, ".");
    for (const char* key : art)
        if (strlen(key) == len && !_strnicmp(leaf, key, len)) return true;
    return false;
}

// The CN V2 sheet adds the wave banner below the original Latin glyphs,
// but its Latin strip has a black matte. Keep English alpha on hot switches.
// ImageLib decodes directly, without re-entering DDImage::SetBits.
static DWORD* BilingualWave(const PathString& path, const DWORD* bits, int w, int h) {
    if (path.size > path.capacity || path.size >= MAX_PATH || !path.data()) return nullptr;
    const char* name = path.data();
    if (_stricmp(name, "data/houseofterror28.png") && _stricmp(name, "data\\houseofterror28.png") &&
        _stricmp(name, "data/houseofterror28") && _stricmp(name, "data\\houseofterror28")) return nullptr;
    readingEnglishWave = true;
    auto* src = ((Decode)0x5d04d0)(&path, 1);
    readingEnglishWave = false;
    DWORD* pixels = nullptr;
    if (src && src->pixels && src->w == w && src->h == 54) {
        pixels = (DWORD*)malloc(w * h * sizeof(DWORD));
        if (pixels) {
            int end = w * src->h;
            memcpy(pixels, src->pixels, end * sizeof(DWORD));
            memcpy(pixels + end, bits + end, (w*h - end) * sizeof(DWORD));
        }
    }
    if (src) src->release();
    LOG("lang: HouseofTerror28 bilingual=%d", pixels != nullptr);
    return pixels;
}

// GetImage assigns mFilePath before calling DDImage::SetBits. Keep weak
// references only and remove them before the original image destructor.
static void __thiscall Loaded(Image* img, const DWORD* bits, int w, int h, int commit) {
    DWORD* adjusted = nullptr;
    if (bits && w == 4295 && h == 200) adjusted = BilingualWave(img->path, bits, w, h);
    if (bits && w == 730 && h == 560 && Localized(img->path) && SelectorStone(img->path.data())) {
        adjusted = (DWORD*)malloc(w * h * 4);
        if (adjusted) {
            memcpy(adjusted, bits, w * h * 4);
            InscribeStone(adjusted, w, h);
        }
    }
    ((SetBits)kSetBits)(img, adjusted ? adjusted : bits, w, h, commit);
    free(adjusted);
    if (!Localized(img->path)) return;
    AcquireSRWLockExclusive(&lock);
    Image** empty = nullptr;
    for (auto& slot : live) {
        if (slot == img) { empty = nullptr; break; }
        if (!slot && !empty) empty = &slot;
    }
    if (empty) {
        *empty = img;
        LOG("selector: registered %s %dx%d", img->path.data(), w, h);
    }
    ReleaseSRWLockExclusive(&lock);
}
static void* __thiscall Destroyed(Image* img, int flags) {
    AcquireSRWLockExclusive(&lock);
    for (auto& slot : live) if (slot == img) { slot = nullptr; break; }
    ReleaseSRWLockExclusive(&lock);
    return ((Destroy)kDestroy)(img, flags);
}
static void Install() {
    if (installed) return;
    void** vt = (void**)kDDImage;
    if (vt[0] != (void*)kDestroy || vt[0x74/4] != (void*)kSetBits ||
        vt[0x7c/4] != (void*)0x5712a0) return;
    DWORD old, tmp;
    if (!VirtualProtect(vt, 0x80, PAGE_READWRITE, &old)) return;
    vt[0] = (void*)Destroyed;
    vt[0x74/4] = (void*)Loaded;
    VirtualProtect(vt, 0x80, old, &tmp);
    installed = true;
}

static bool Refresh() {
    if (!installed) return false;
    struct Pending { Image* img; Decoded* source; };
    Pending batch[64] = {};
    int count = 0;
    bool ok = true;
    const DWORD start = GetTickCount();
    AcquireSRWLockExclusive(&lock);
    // ImageLib::GetImage follows the current PAK language without consulting
    // the shared image cache. Validate the entire set before modifying pixels.
    for (Image* img : live) {
        if (!img) continue;
        if (img->vt != (void**)kDDImage || !Localized(img->path)) { ok = false; break; }
        auto* src = ((Decode)0x5d04d0)(&img->path, 1);
        batch[count++] = {img, src};
        // A palettized or purged image needs GetBits before SetBits can reuse
        // its allocation. BitsChanged then releases the old DirectDraw surface.
        if (!src || !src->pixels || src->w != img->w || src->h != img->h ||
            !((GetBits)img->vt[0x7c/4])(img)) {
            LOG("selector: cannot refresh %s", img->path.data());
            ok = false;
            break;
        }
    }
    if (ok) for (int i = 0; i < count; ++i) {
        const auto& p = batch[i];
        if (SelectorStone(p.img->path.data()))
            InscribeStone(p.source->pixels, p.img->w, p.img->h);
        ((SetBits)kSetBits)(p.img, p.source->pixels, p.img->w, p.img->h, 1);
    }
    ReleaseSRWLockExclusive(&lock);
    for (int i = 0; i < count; ++i) if (batch[i].source) batch[i].source->release();
    LOG("selector: refresh lang=%d images=%d ok=%d ms=%lu", LangIsZh(), count, ok, GetTickCount()-start);
    return ok && count > 0;
}
}
