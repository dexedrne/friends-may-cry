#pragma once

/* The Friends weapon bank after the loader retimes Xion's ground finisher. */
enum { XION_FINISHER_FIRST=10, XION_FINISHER_LAST=20 };

static inline int xion_combo_phase(unsigned motion,float phase,int recovery){
    static const struct { unsigned motion; int first,last,second; } attacks[]={
        {604,15,23,0},{608,20,32,0},{612,20,47,38},{616,23,38,0},
        {620,XION_FINISHER_FIRST,XION_FINISHER_LAST,0},
        {724,12,23,0},{728,8,22,0},{732,12,23,0},{736,12,26,0}
    };
    for(unsigned i=0;i<sizeof attacks/sizeof *attacks;i++){
        if(attacks[i].motion!=motion) continue;
        int first=attacks[i].first,last=attacks[i].last,second=attacks[i].second;
        if(recovery) return phase>last && phase<=last+12;
        return (phase>=first-5 && phase<first) || (second && phase>=second-5 && phase<second);
    }
    return -1;
}
