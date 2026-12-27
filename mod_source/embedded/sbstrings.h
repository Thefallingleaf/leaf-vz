/* 5077 Endless Edition localization keys (UI text) and English values. */
struct SbTrEntry { const char* key; const char* val; };
static const SbTrEntry kSbTrTable[] = {
    { "[ELSELECT_TITLE]", "ENDLESS" },
    { "[ELSELECT_LOAD]", "Load" },
    { "[ELSELECT_LOCK]", "Lock" },
    { "[ELSELECT_UNLOCK]", "Unlock" },
    { "[ELSELECT_RENAME]", "Rename" },
    { "[ELSELECT_SETNAME]", "DEFINE NAME" },
    { "[ELSELECT_SETWAVE]", "DEFINE FLAGS" },
    { "[ELSELECT_SETSUN]", "DEFINE SUN" },
    { "[ELSELECT_RENAME_NONAME_BODY]", "You haven't named the save,\r\nso you can't create it." },
    { "[ELSELECT_RENAME_NONAME_TITLE]", "NOT DEFINE NAME" },
    { "[ELSELECT_RENAME_TITLE]", "RENAME SAVE" },
    { "[ELSELECT_RENAME_AGAIN_TITLE]", "NAME CONFLICT" },
    { "[ELSELECT_RENAME_AGAIN_BODY]", "This name conflicts with\r\nohter save names." },
    { "[ELSELECT_RENAME_NONUM_BODY]", "The input content is\r\nnot all numbers." },
    { "[ELSELECT_RENAME_NONUM_TITLE]", "TEXT NOT NUMBER" },
    { "[ELSELECT_DELETE]", "Delete" },
    { "[ELSELECT_B_0]", "Use Mode I" },
    { "[ELSELECT_B_1]", "Use Mode II" },
    { "[ELSELECT_B_2]", "EndlessSet" },
    { "[ELSELECT_B_3]", "Save Name:" },
    { "[ELSELECT_S_0]", "Set Background:" },
    { "[ELSELECT_S_1]", "Day" },
    { "[ELSELECT_S_2]", "Night" },
    { "[ELSELECT_S_3]", "Pool" },
    { "[ELSELECT_S_4]", "Fog" },
    { "[ELSELECT_S_5]", "Roof" },
    { "[ELSELECT_S_6]", "MoonNight" },
    { "[ELSELECT_S_7]", "Mushroom" },
    { "[ELSELECT_S_8]", "Garden" },
    { "[ELSELECT_S_9]", "Aquarium" },
    { "[ELSELECT_GROUND1]", "Wisdom Tree" },
    { "[ELSELECT_GROUND2]", "Day-6Rows" },
    { "[ELSELECT_GROUND3]", "Night-6Rows" },
    { "[ELSELECT_GROUND4]", "Roof-6Rows" },
    { "[ELSELECT_GROUND5]", "Moon-6Rows" },
    { "[ELSELECT_GROUND6]", "Flood" },
    { "[ELSELECT_GROUND7]", "Pool-Reversed" },
    { "[ELSELECT_GROUND8]", "Mush Garden-6Rows" },
    { "[ELSELECT_S_A]", "Init Grave" },
    { "[ELSELECT_S_B]", "Fogable" },
    { "[ELSELECT_S_C]", "SetFlags:" },
    { "[ELSELECT_S_D]", "LawnMowers" },
    { "[ELSELECT_S_E]", "Rake" },
    { "[ELSELECT_S_F]", "Unlimited Sun" },
    { "[ELSELECT_S_10]", "Drop Gold" },
    { "[ELSELECT_S_11]", "Define Sun:" },
    { "[ELSELECT_S_12]", "Zombie List:\r\n(If None is selected,it will be natural)" },
    { "[ELSELECT_S_13]", "Create" },
    { "[ELSELECT_DELETE_BODY]", "Are you sure you want to delete\r\nthis save?You will lose it forever!" },
    { "[ELSELECT_DELETE_TITLE]", "DELETE SAVE" },
    { "[ELSELECT_NEWSAVE]", "Create A New Save..." },
    { "[CLOSE_BUTTON]", "CLOSE" },
};
static const int kSbTrTableCount = (int)(sizeof(kSbTrTable) / sizeof(kSbTrTable[0]));
static const char* const kSbTitle = "[ELSELECT_TITLE]";
static const char* const kSbSetName = "[ELSELECT_B_3]";
static const char* const kSbSetBg = "[ELSELECT_S_0]";
static const char* const kSbSetFlags = "[ELSELECT_S_C]";
static const char* const kSbDefineSun = "[ELSELECT_S_11]";
static const char* const kSbZombieList = "[ELSELECT_S_12]";
static const char* const kSbMode1 = "[ELSELECT_B_0]";
static const char* const kSbMode2 = "[ELSELECT_B_1]";
static const char* const kSbMode3 = "[ELSELECT_B_2]";
static const char* const kSbCreate = "[ELSELECT_S_13]";
static const char* const kSbInitGrave = "[ELSELECT_S_A]";
static const char* const kSbFogable = "[ELSELECT_S_B]";
static const char* const kSbMowers = "[ELSELECT_S_D]";
static const char* const kSbRake = "[ELSELECT_S_E]";
static const char* const kSbUnlim = "[ELSELECT_S_F]";
static const char* const kSbDropGold = "[ELSELECT_S_10]";
static const char* const kSbLoad = "[ELSELECT_LOAD]";
static const char* const kSbLock = "[ELSELECT_LOCK]";
static const char* const kSbUnlock = "[ELSELECT_UNLOCK]";
static const char* const kSbRename = "[ELSELECT_RENAME]";
static const char* const kSbDelete = "[ELSELECT_DELETE]";
static const char* const kSbNewSave = "[ELSELECT_NEWSAVE]";
static const char* const kSbClose = "[CLOSE_BUTTON]";
static const char* const kSbBgKeys[17] = {
    "[ELSELECT_S_1]", "[ELSELECT_S_2]", "[ELSELECT_S_3]", "[ELSELECT_S_4]", "[ELSELECT_S_5]", "[ELSELECT_S_6]",
    "[ELSELECT_S_7]", "[ELSELECT_S_8]", "[ELSELECT_S_9]", "[ELSELECT_GROUND1]", "[ELSELECT_GROUND2]", "[ELSELECT_GROUND3]",
    "[ELSELECT_GROUND4]", "[ELSELECT_GROUND5]", "[ELSELECT_GROUND6]", "[ELSELECT_GROUND7]", "[ELSELECT_GROUND8]"
};
static const char* const kSbZombNames[33] = {
    "Zombie                |", "Flag Zombie           |", "Conehead Zombie       |",
    "Buckethead Zombie     |", "Pole Vaulting Zombie  |", "Newspaper Zombie      |",
    "Screen Door Zombie    |", "Football Zombie       |", "Dancing Zombie        |",
    "Backup Dancer         |", "Ducky Tube Zombie     |", "Snorkel Zombie        |",
    "Zomboni               |", "Zombie Bobsled Team   |", "Dolphin Rider Zombie  |",
    "Jack-in-the-Box Zombie|", "Balloon Zombie        |", "Digger Zombie         |",
    "Pogo Zombie           |", "Zombie Yeti           |", "Bungee Zombie         |",
    "Ladder Zombie         |", "Catapult Zombie       |", "Gargantuar            |",
    "Imp                   |", "Dr. Zomboss           |", "Peashooter Zombie     |",
    "Wall-nut Zombie       |", "Jalapeno Zombie       |", "Gatling Zombie        |",
    "Squash Zombie         |", "Tall-nut Zombie       |", "Giga-gargantuar       |"
};
