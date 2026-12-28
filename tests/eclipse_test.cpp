#include "../mod_source/eclipse_rules.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

using namespace Eclipse;
int main() {
    Clock c;
    int sun=99;
    assert(!c.plantBloom(sun,true) && sun==99 && !c.night && !c.cooldown);
    sun=100;
    assert(!c.plantBloom(sun,false) && sun==100 && !c.night && !c.cooldown);
    assert(c.plantBloom(sun,true) && c.night && !sun && c.cooldown==3000);
    for (int t=1; t<3000; ++t) {
        c.tick(sun);
        assert(sun==25*(t/600));
        assert(!c.plantBloom(sun,true) && c.cooldown==3000-t && c.night);
    }
    c.tick(sun);
    assert(c.ready(sun) && sun==125);
    assert(c.plantBloom(sun,true) && sun==25 && !c.night);
    for (int t=0;t<3000;++t) c.tick(sun);
    assert(!c.cooldown && sun==25);
    Clock rich;
    sun=10080;
    assert(rich.plantBloom(sun,true) && sun==9980);
    for (int t=0; t<nightPeriod*2; ++t) rich.tick(sun);
    assert(sun==9990);

    // Check actual runtime IDs against a separate list, including special entities.
    constexpr int basics[] = {0,1,2,3,4,8,9,16,32,33,51};
    constexpr int commonEnemies[] = {0,1,2,4,10,24};
    auto contains=[](const auto& ids, int id) {
        for (int i:ids) if (i==id) return true;
        return false;
    };
    static_assert(complete(plants,53) && complete(zombies,33));
    static_assert(duskBloom.affinity==Affinity::Any);
    static_assert(plant(48).reaction==Reaction::Copy);
    for (const auto& entry:plants) {
        int id=entry.id;
        Trait t=plant(id);
        assert((t.affinity==Affinity::Any)==(contains(basics,id)||id==48));
        if (id<48) {
            assert(plant(48,id).affinity==t.affinity);
            assert(plant(48,id).reaction==t.reaction);
        }
        for (bool night:{false,true}) {
            bool match=allowed(t,night);
            if (contains(basics,id)) {
                assert(match && !asleep(t,night));
                assert(!launchDelta(t,night,4,120) && !healthDelta(t,night));
            } else if (id!=48) {
                assert(match!=allowed(t,!night));
            }
            assert(!dies(t,night));
            if (t.reaction==Reaction::SleepCycle || t.reaction==Reaction::Sleep)
                assert(asleep(t,night)==!match);
            if (t.reaction==Reaction::Health)
                assert(healthDelta(t,night)==(match?5:-15));
            int ticks=0;
            for (int n=1;n<=100;++n) ticks+=1-launchDelta(t,night,n,120);
            int expected=100;
            if (t.reaction==Reaction::Cycle) expected=match?125:75;
            if (t.reaction==Reaction::SleepCycle && match) expected=125;
            assert(ticks==expected);
        }
    }
    assert(managesSleep(plant(8)) && managesSleep(plant(9)));
    assert(asleep(plant(41),true) && !asleep(plant(41),false));
    assert(!asleep(plant(10),true) && asleep(plant(10),false));
    assert(!allowed(plant(48,5),false) && !allowed(plant(48,7),true));
    assert(launchDelta(plant(7),false,4,1)==0);
    assert(launchDelta(plant(5),true,4,0)==0);
    for (int i=0;i<10;++i) {
        auto t=plant(hand[i]);
        assert(allowed(t,false)==(i!=5 && i!=6));
        assert(allowed(t,true)==(i!=7 && i!=9));
    }
    for (const auto& entry:zombies) {
        int id=entry.id;
        Trait t=enemy(id);
        bool shared=contains(commonEnemies,id);
        assert((t.affinity==Affinity::Any)==shared);
        for (bool night:{false,true}) {
            bool match=allowed(t,night);
            assert(shared || match!=allowed(t,!night));
            if (shared) assert(match && !healthDelta(t,night) && !dies(t,night));
            else if (match) assert(!dies(t,night) && healthDelta(t,night)==5);
            else assert(dies(t,night) || healthDelta(t,night)==-15);
            for (int slot=0;slot<50;++slot) {
                int picked=spawn(id,night,slot);
                assert(picked>=0 && picked<33 && allowed(enemy(picked),night));
                if (match) assert(picked==id);
            }
        }
    }
    assert(healthAfter(99,100,5)==100 && healthAfter(2,100,-15)==1);
    assert(healthAfter(0,100,5)==0 && healthAfter(20,100,-15)==5);
    assert(dies(enemy(3),true) && dies(enemy(6),false));
    assert(!dies(enemy(4),true) && !dies(enemy(4),false));
    // The shared cone must never be replaced by a newspaper.
    int wave[]={1,2,3,4,7,15,0,-1};
    int atNight[]={1,2,6,4,15,15,0,-1};
    int byDay[]={1,2,3,4,7,7,0,-1};
    for (int i=0;i<8;i++) {
        assert(spawn(wave[i],true,i)==atNight[i]);
        assert(spawn(wave[i],false,i)==byDay[i]);
    }
    assert(spawn(7,true,1)==5);
    std::puts("Eclipse: 53 plants + Duskbloom, 33 zombies, both phases, wave slots, cooldown and economy passed");
}
