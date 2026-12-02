#pragma once

/* Stock jump and attack lift, measured from the primary actor’s aerial action. */
enum { SORA_JUMP_HEIGHT=310, SORA_AIR_STRIKE_LIFT=16 };

/* Base Sora's stationary ground chain and stock aerial links. */
typedef struct {unsigned motion,next;float link,end;} SoraGuestStrike;

static inline const SoraGuestStrike *sora_guest_strike(unsigned motion){
    static const SoraGuestStrike strikes[]={
        {604,612,23,48},{612,616,44,72},{616,0,0,80},
        {724,728,22,60},{728,732,20,60},{732,0,0,66}
    };
    for(unsigned i=0;i<sizeof strikes/sizeof *strikes;i++)
        if(motion==strikes[i].motion) return &strikes[i];
    return 0;
}

static inline unsigned sora_guest_next_strike(unsigned motion,float phase,int air){
    const SoraGuestStrike *strike=sora_guest_strike(motion);
    if(strike && (motion>=724)==air && phase<strike->end-1)
        return phase>=strike->link?strike->next:0;
    return air?724:604;
}
