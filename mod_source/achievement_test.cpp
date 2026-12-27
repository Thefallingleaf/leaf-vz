// Standalone regression tests. No game, writable profile or package required.
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "achievement_rules.h"
using namespace Ach;

int main() {
    assert(!history(39,0,true,false,99));
    assert(history(39,1,false,false,99)==bit(0));
    assert(history(40,1,true,true,100)==(bit(0)|bit(1)|bit(6)|bit(10)|bit(18)));
    assert(history(1,2,false,false,0)==(bit(0)|bit(10)));
    assert(streak(60,15)==bit(3) && streak(70,10)==bit(2));
    assert(!streak(60,14) && !streak(60,16) && !streak(70,9) && !streak(59,15));
    assert(!survival(10,20) && !survival(11,19) && !survival(16,21));
    assert(survival(11,20)==bit(17) && survival(15,21)==bit(17));
    Round r;
    assert(!r.explosion(4,0) && r.explosion(4,1)==bit(4));
    assert(!r.explosion(5,5) && !r.explosion(5,5) && !r.explosion(5,9));
    assert(r.explosion(5,10)==bit(5));
    assert(!r.explosion(13,1) && !r.explosion(13,0));
    assert(r.explosion(13,1)==bit(13));
    for(int i=0;i<29;++i) assert(!r.coin(1,false));
    assert(!r.coin(2,true) && !r.coin(1,false));
    for(int i=0;i<28;++i) assert(!r.coin(2,false));
    assert(!r.coin(3,true) && !r.coin(3,false) && r.coin(2,false)==bit(11));
    unsigned games=0;
    assert(!r.win(0,21,2,games)); // unknown pre-resume history
    assert(r.win(0,50,5,games)==bit(0));
    for(int i=16;i<35;++i) assert(!r.win(i,0,2,games));
    assert(!r.win(16,0,2,games) && !r.win(36,0,2,games));
    assert(r.win(35,0,2,games)==bit(16) && games==all);
    r.known=true;
    r.plant(35,-1);
    assert(r.win(0,11,1,games)==bit(15));
    assert(r.win(0,21,2,games)==(bit(7)|bit(14)));
    r.plant(48,0);
    assert(!r.win(0,21,2,games));
    assert(r.win(0,41,4,games)==bit(9));
    assert(!r.win(0,45,4,games));
    r.plant(48,44);
    assert(!r.win(0,41,4,games));
    r.plant(48,8);
    assert(!r.win(0,11,1,games));
    r=Round{};
    r.known=true;
    r.plant(8,-1);
    assert(r.win(0,3,0,games)==bit(14));
    r.plant(16,-1);
    assert(!r.win(0,3,0,games));
    for(int level:{5,15,35}) assert(!r.win(0,level,1,games));
    puts("LeafVZ achievement rules OK");
}
