#pragma once
#include <cstddef>

// 1051 uses 100 logical updates per game second. These values are local to F8.
namespace Eclipse {
constexpr int cost = 100, recharge = 3000, startingSun = 300;
constexpr int nightIncome = 25, nightPeriod = 600;
enum class Affinity { Any, Day, Night };
enum class Reaction { Stable, Awake, Cycle, Sleep, SleepCycle, Health, Perish, Copy };
struct Trait {
    Affinity affinity;
    Reaction reaction;
};
constexpr Trait neutral{Affinity::Any, Reaction::Stable};
constexpr Trait awake{Affinity::Any, Reaction::Awake}; // override native daytime sleep
constexpr Trait copyTarget{Affinity::Any, Reaction::Copy};
constexpr Trait dayOnly{Affinity::Day, Reaction::Stable};
constexpr Trait nightOnly{Affinity::Night, Reaction::Stable};
constexpr Trait solar{Affinity::Day, Reaction::Cycle};
constexpr Trait lunar{Affinity::Night, Reaction::Cycle};
constexpr Trait sunSleep{Affinity::Day, Reaction::SleepCycle};
constexpr Trait moonSleep{Affinity::Night, Reaction::SleepCycle};
constexpr Trait dormant{Affinity::Night, Reaction::Sleep};
constexpr Trait dayHealth{Affinity::Day, Reaction::Health};
constexpr Trait nightHealth{Affinity::Night, Reaction::Health};
constexpr Trait sunFragile{Affinity::Day, Reaction::Perish};
constexpr Trait moonFragile{Affinity::Night, Reaction::Perish};
constexpr Trait duskBloom = neutral;

// Runtime IDs, not display indices. Keep all records explicit, even shared ones.
struct Entry { int id; Trait trait; };
constexpr Entry plants[] = {
    { 0, neutral},     // 豌豆射手
    { 1, neutral},     // 向日葵
    { 2, neutral},     // 樱桃炸弹
    { 3, neutral},     // 坚果墙
    { 4, neutral},     // 土豆雷
    { 5, lunar},       // 寒冰射手
    { 6, dayHealth},   // 大嘴花
    { 7, solar},       // 双发射手
    { 8, awake},       // 小喷菇
    { 9, awake},       // 阳光菇
    {10, moonSleep},   // 大喷菇
    {11, nightOnly},   // 墓碑吞噬者
    {12, dormant},     // 魅惑菇
    {13, moonSleep},   // 胆小菇
    {14, dormant},     // 寒冰菇
    {15, dormant},     // 毁灭菇
    {16, neutral},     // 睡莲
    {17, dayOnly},     // 窝瓜
    {18, solar},       // 三线射手
    {19, nightOnly},   // 缠绕海草
    {20, dayOnly},     // 火爆辣椒
    {21, dayHealth},   // 地刺
    {22, dayHealth},   // 火炬树桩
    {23, dayHealth},   // 高坚果
    {24, moonSleep},   // 海蘑菇
    {25, nightHealth}, // 路灯花
    {26, solar},       // 仙人掌
    {27, dayOnly},     // 三叶草
    {28, lunar},       // 裂荚射手
    {29, lunar},       // 杨桃
    {30, nightHealth}, // 南瓜头
    {31, dormant},     // 磁力菇
    {32, neutral},     // 卷心菜投手
    {33, neutral},     // 花盆
    {34, solar},       // 玉米投手
    {35, dayOnly},     // 咖啡豆
    {36, nightHealth}, // 大蒜
    {37, dayHealth},   // 叶子保护伞
    {38, solar},       // 金盏花
    {39, solar},       // 西瓜投手
    {40, solar},       // 机枪射手
    {41, sunSleep},    // 双子向日葵
    {42, moonSleep},   // 忧郁菇
    {43, lunar},       // 香蒲
    {44, lunar},       // 冰瓜
    {45, nightHealth}, // 吸金磁
    {46, dayHealth},   // 地刺王
    {47, dayHealth},   // 玉米加农炮
    {48, copyTarget},  // 模仿者
    {49, dayOnly},     // 爆炸坚果
    {50, nightOnly},   // 巨型坚果
    {51, neutral},     // 幼苗
    {52, lunar},       // 反向双发射手
};
constexpr Entry zombies[] = {
    { 0, neutral},     // 普通僵尸
    { 1, neutral},     // 摇旗僵尸
    { 2, neutral},     // 路障僵尸
    { 3, sunFragile},  // 撑杆跳僵尸
    { 4, neutral},     // 铁桶僵尸
    { 5, nightHealth}, // 读报僵尸
    { 6, moonFragile}, // 铁栅门僵尸
    { 7, dayHealth},   // 橄榄球僵尸
    { 8, moonFragile}, // 舞王僵尸
    { 9, moonFragile}, // 伴舞僵尸
    {10, neutral},     // 鸭子救生圈僵尸
    {11, nightHealth}, // 潜水僵尸
    {12, nightHealth}, // 雪橇车僵尸
    {13, nightHealth}, // 雪橇僵尸小队
    {14, sunFragile},  // 海豚骑士僵尸
    {15, nightHealth}, // 玩偶匣僵尸
    {16, sunFragile},  // 气球僵尸
    {17, nightHealth}, // 矿工僵尸
    {18, dayHealth},   // 跳跳僵尸
    {19, moonFragile}, // 雪人僵尸
    {20, nightHealth}, // 蹦极僵尸
    {21, dayHealth},   // 扶梯僵尸
    {22, dayHealth},   // 投石车僵尸
    {23, dayHealth},   // 伽刚特尔
    {24, neutral},     // 小鬼僵尸
    {25, nightHealth}, // 僵王博士
    {26, dayHealth},   // 豌豆射手僵尸
    {27, nightHealth}, // 坚果墙僵尸
    {28, sunFragile},  // 火爆辣椒僵尸
    {29, dayHealth},   // 机枪射手僵尸
    {30, moonFragile}, // 窝瓜僵尸
    {31, nightHealth}, // 高坚果僵尸
    {32, nightHealth}, // 暴走伽刚特尔
};
template<std::size_t N> constexpr bool complete(const Entry (&list)[N], int expected) {
    if (int(N)!=expected) return false;
    for (int i=0; i<expected; ++i) if (list[i].id!=i) return false;
    return true;
}
static_assert(complete(plants,53) && complete(zombies,33), "Missing or reordered 1051 unit");
constexpr int hand[] = {0, 1, 8, 9, 3, 5, 10, 7, 2, 23};
constexpr Trait plant(int id, int target=-1) {
    if (id==48 && target>=0 && target<48) id=target;
    return id>=0 && id<53 ? plants[id].trait : neutral;
}
constexpr Trait enemy(int id) {
    return id>=0 && id<33 ? zombies[id].trait : neutral;
}
constexpr bool allowed(Trait t, bool night) {
    return t.affinity == Affinity::Any || (t.affinity == Affinity::Night) == night;
}
constexpr bool managesSleep(Trait t) {
    return t.reaction==Reaction::Awake || t.reaction==Reaction::Sleep || t.reaction==Reaction::SleepCycle;
}
constexpr bool asleep(Trait t, bool night) {
    return managesSleep(t) && !allowed(t,night);
}
constexpr bool dies(Trait t, bool night) {
    return t.reaction == Reaction::Perish && !allowed(t,night);
}
// Preserve legal slots, flags and terminators. Only introduce five-lane land units
// from the existing challenge and the newspaper/screen-door night counterparts.
constexpr int spawn(int original, bool night, int slot=0) {
    if (original<0 || allowed(enemy(original),night)) return original;
    if (night) {
        if (original==3) return 6;
        if (original==7) return slot%2 ? 5 : 15;
    } else {
        if (original==5 || original==6) return 3;
        if (original==15) return 7;
    }
    return 0;
}
constexpr int launchDelta(Trait t, bool night, int tick, int counter) {
    if (counter<=1 || tick%4 || asleep(t,night)) return 0;
    if (t.reaction!=Reaction::Cycle && t.reaction!=Reaction::SleepCycle) return 0;
    return allowed(t,night) ? -1 : 1;
}
constexpr int healthDelta(Trait t, bool night) {
    if (t.reaction!=Reaction::Health && t.reaction!=Reaction::Perish) return 0;
    if (dies(t,night)) return 0;
    return allowed(t,night) ? 5 : -15;
}
constexpr int healthAfter(int hp, int maxHp, int delta) {
    if (hp<=0 || (delta>0 && hp>=maxHp)) return hp;
    if (delta>0 && maxHp-hp<delta) return maxHp;
    return hp+delta<1 ? 1 : hp+delta;
}
struct Clock {
    bool night = false;
    int cooldown = 0, elapsed = 0;
    bool ready(int sun) const { return !cooldown && sun >= cost; }
    bool plantBloom(int& sun, bool valid) {
        if (!valid || !ready(sun)) return false;
        sun -= cost;
        cooldown = recharge;
        night = !night;
        elapsed = 0;
        return true;
    }
    void tick(int& sun) {
        if (cooldown) --cooldown;
        ++elapsed;
        if (night && elapsed % nightPeriod == 0 && sun < 9990) {
            sun += nightIncome;
            if (sun > 9990) sun = 9990;
        }
    }
};
}
