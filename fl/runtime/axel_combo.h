#pragma once

/* Axel's companion bank and Friends overlay share these chakram contacts. */
static inline int arena_chakram_phase(int attack,float phase,int recovery){
    static const struct { int first,last; } contacts[]={{14,50},{2,32},{44,92},{0,36},{3,41},{43,63}};
    int first=contacts[attack].first,last=contacts[attack].last;
    if(!recovery && attack==0 && phase>=27 && phase<32) return 1;
    return recovery ? phase>last && phase<=last+12 : phase>=0 && phase>=first-5 && phase<first;
}
