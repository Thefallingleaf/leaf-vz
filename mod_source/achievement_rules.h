#pragma once
// The mask uses the stable order of the 1073 name table, never UI row numbers.
namespace Ach {
constexpr unsigned bit(int id) { return 1u<<id; }
constexpr unsigned all=bit(20)-1;
struct Round {
    int coins=0,giants=0;
    bool known=false,pea=false,lobber=false,shroom=false,onlyShrooms=true;
    void plant(int type,int imitater) {
        if(type==48) type=imitater;
        if(type==0 || type==5 || type==7 || type==18 || type==28 || type==40) pea=true;
        if(type==32 || type==34 || type==39 || type==44) lobber=true;
        if(type==8 || type==9 || type==10 || (type>=12 && type<=15) ||
           type==31 || type==24 || type==42) shroom=true;
        else if(type!=35) onlyShrooms=false;
    }
    unsigned coin(int type,bool expired) {
        if(type!=1 && type!=2) return 0;
        coins=expired?0:coins+1;
        return coins==30?bit(11):0;
    }
    unsigned explosion(int source,int kills) {
        if(source==13 && kills>0) giants+=kills;
        if(source==4 && kills>=1) return bit(4);
        if(source==5 && kills>=10) return bit(5);
        if(source==13 && giants>=2) return bit(13);
        return 0;
    }
    // 4272da..427547 exempts bowling, Whack-a-Zombie and Vasebreaker.
    unsigned win(int mode,int level,int bg,unsigned& games) const {
        if(mode>=16 && mode<=35) {
            games|=bit(mode-16);
            return games==all?bit(16):0;
        }
        unsigned result=!mode && level==50?bit(0):0;
        if(!known || (mode==0 && (level==5 || level==15 || level==35)) ||
           (mode>15 && (mode<61 || mode>70))) return result;
        if(bg==2 && !pea) result|=bit(7);
        if((bg==4 || bg==5) && !lobber && (mode || (level!=50 && level!=45)))
            result|=bit(9);
        bool night=bg==1 || bg==3 || bg==5 || bg==6 || bg==8;
        if(night && !shroom) result|=bit(15);
        if(!night && onlyShrooms) result|=bit(14);
        return result;
    }
};
inline unsigned streak(int mode,int count) {
    if(mode==60 && count==15) return bit(3);
    if(mode==70 && count==10) return bit(2);
    return 0;
}
inline unsigned survival(int mode,int flags) {
    return mode>=11 && mode<=15 && flags>=20?bit(17):0;
}
inline unsigned history(int level,int finished,bool gold,bool plants,int height) {
    unsigned mask=0;
    if(finished>0) mask|=bit(0);
    if(finished>0 && gold) mask|=bit(1);
    if(plants) mask|=bit(6);
    if(finished>=2 || (finished==1 && level>=40)) mask|=bit(10);
    if(height>=100) mask|=bit(18);
    return mask;
}
} // Ach
