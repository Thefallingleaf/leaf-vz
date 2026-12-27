// Included inside Ach. 1051 PlayerInfo and its serialization remain untouched.
struct Progress {
    DWORD magic,version,user;
    FILETIME created;
    DWORD earned,shown,games,check;
};
static_assert(sizeof(Progress)==36);
template<class Record> static DWORD checksum(const Record& p) {
    DWORD h=2166136261u;
    for(size_t i=0;i<offsetof(Record,check);++i)
        h=(h^((const BYTE*)&p)[i])*16777619u;
    return h;
}
struct Account {
    Progress value;
    BYTE* player;
    bool dirty,blocked;
    DWORD retry;
    char path[480];
};
static Account account;
static BYTE* app() {return *(BYTE**)0x6a9ec0;}
static BYTE* player() {return app()?at<BYTE*>(app(),0x82c):nullptr;}
static bool ownsProfile() {
    return ready && account.player && player()==account.player &&
        at<DWORD>(account.player,0x20)==account.value.user;
}
// A brand-new profile may only get user<ID>.dat on shutdown. Mark that
// initial generation with the creation time of this installation's roster.
static bool provisional(FILETIME& created) {
    char roster[480];
    snprintf(roster,sizeof roster,"%s\\users.dat",EsDataDir());
    WIN32_FILE_ATTRIBUTE_DATA info;
    if(!GetFileAttributesExA(roster,GetFileExInfoStandard,&info)) return false;
    created=info.ftCreationTime;
    created.dwHighDateTime|=0x80000000u;
    return true;
}
static bool identity(DWORD id,FILETIME& created) {
    char file[480];
    snprintf(file,sizeof file,"%s\\user%lu.dat",EsDataDir(),id);
    WIN32_FILE_ATTRIBUTE_DATA info;
    if(!GetFileAttributesExA(file,GetFileExInfoStandard,&info))
        return GetLastError()==ERROR_FILE_NOT_FOUND && provisional(created);
    created=info.ftCreationTime;
    return true;
}
static bool matches(const FILETIME& expected,const FILETIME& actual) {
    if(!CompareFileTime(&expected,&actual)) return true;
    FILETIME roster;
    return (expected.dwHighDateTime&0x80000000u) && !(actual.dwHighDateTime&0x80000000u) &&
        provisional(roster) && !CompareFileTime(&expected,&roster);
}
template<class Record> static bool readData(const char* path,Record& p) {
    HANDLE f=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(f==INVALID_HANDLE_VALUE) return false;
    DWORD n;
    bool ok=GetFileSize(f,nullptr)==sizeof p && ReadFile(f,&p,sizeof p,&n,nullptr) &&
        n==sizeof p && p.check==checksum(p);
    CloseHandle(f);
    return ok;
}
template<class Record> static bool replaceData(const char* path,Record& record) {
    FILETIME created;
    if(!identity(record.user,created) || !matches(record.created,created)) return false;
    record.created=created;
    char dir[480],tmp[520];
    snprintf(dir,sizeof dir,"%s\\achievements",EsDataDir());
    CreateDirectoryA(dir,nullptr);
    snprintf(tmp,sizeof tmp,"%s.%lu.tmp",path,GetCurrentProcessId());
    HANDLE f=CreateFileA(tmp,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE) return false;
    record.check=checksum(record);
    DWORD n;
    bool ok=WriteFile(f,&record,sizeof record,&n,nullptr) && n==sizeof record && FlushFileBuffers(f);
    CloseHandle(f);
    Record check;
    if(!ok || !readData(tmp,check) || memcmp(&record,&check,sizeof check) ||
       !MoveFileExA(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
        DeleteFileA(tmp);
        return false;
    }
    return true;
}
static bool writeRecord() {
    auto& a=account;
    if(!a.dirty) return true;
    if(a.blocked || !replaceData(a.path,a.value)) return false;
    a.dirty=false;
    LOG("ach: saved user=%lu earned=%05lx shown=%05lx games=%05lx",
        a.value.user,a.value.earned,a.value.shown,a.value.games);
    return true;
}
static void save() {
    account.dirty=true;
    if(!writeRecord()) {
        account.retry=GetTickCount()+5000;
        LOG("ach: write deferred user=%lu",account.value.user);
    }
}
static bool goldTrophy() {
    DWORD out=(DWORD)app();
    __asm__ __volatile__("movl $0x455c50,%%edx\n\tcall *%%edx"
        : "+a"(out) : : "ecx","edx","memory","cc");
    return BYTE(out);
}
static unsigned review() {
    auto p=account.player;
    int finished=at<int>(p,0x2c),level=at<int>(p,0x24);
    bool plants=finished>0 || level>=49;
    for(int i=0;i<9;++i) plants=plants && at<int>(p,0x1c0+4*i)>0;
    return history(level,finished,finished>0 && goldTrophy(),plants,at<int>(p,0xf4));
}
static bool mustache;
static void updateProfile() {
    auto p=player();
    DWORD id=p?at<DWORD>(p,0x20):0;
    if(!ownsProfile()) {
        ui.earned=0;
        if(account.dirty && (LONG(GetTickCount()-account.retry)<0 || !writeRecord())) return;
        account={};
        if(!id) return;
        auto& a=account;
        a.value.magic=0x41465a56;
        a.value.version=1;
        a.value.user=id;
        if(!identity(id,a.value.created)) return;
        a.player=p;
        mustache=at<BYTE>(app(),0x8b8)!=0;
        snprintf(a.path,sizeof a.path,"%s\\achievements\\user%lu.dat",EsDataDir(),id);
        Progress disk;
        if(GetFileAttributesA(a.path)!=INVALID_FILE_ATTRIBUTES) {
            if(readData(a.path,disk) && disk.magic==a.value.magic && disk.version==1 &&
               !(disk.shown&~disk.earned) && !((disk.earned|disk.games)&~all) && disk.user==id &&
               matches(disk.created,a.value.created)) {
                bool promote=CompareFileTime(&disk.created,&a.value.created)!=0;
                a.value=disk;
                if(promote) save();
            }
            else {
                a.blocked=true;
                LOG("ach: preserved mismatched record user=%lu, session only",id);
            }
        } else if(GetLastError()!=ERROR_FILE_NOT_FOUND && GetLastError()!=ERROR_PATH_NOT_FOUND) {
            a.blocked=true;
        }
        LOG("ach: loaded user=%lu earned=%05lx shown=%05lx",id,a.value.earned,a.value.shown);
    }
    auto& state=account.value;
    unsigned extra=review()&~state.earned;
    if(extra) {
        state.earned|=extra;
        state.shown|=extra;
        if(!account.blocked) save();
        LOG("ach: profile review=%05x",extra);
    }
    ui.earned=state.earned;
}
static unsigned pending() {
    return ownsProfile()?account.value.earned&~account.value.shown:0;
}
static void acknowledge(unsigned mask) {
    if(!ownsProfile()) return;
    account.value.shown|=mask&account.value.earned;
    if(!account.blocked) save();
}
