#pragma once

/* Kairi's full combo pack, after the loader moves the opener's contact earlier. */
enum { KAIRI_OPENER_FIRST=7, KAIRI_OPENER_LAST=16 };

static inline int kairi_combo_guard_ready(unsigned motion,float phase){
    /* Guard is shorter than Reversal. At midrange, the blade reaches late in the contact window. */
    return motion!=604 || phase>=KAIRI_OPENER_FIRST-2;
}

static inline int kairi_combo_phase(unsigned motion,float phase,int recovery){
    static const struct { unsigned motion; int first,last,second; } attacks[]={
        {604,KAIRI_OPENER_FIRST,KAIRI_OPENER_LAST,0},
        {608,20,32,0},{612,24,57,46},{616,39,65,0},{620,29,39,0},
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
