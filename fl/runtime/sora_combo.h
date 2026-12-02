#pragma once

/* Stock jump and attack lift, measured from the primary actor’s aerial action. */
enum { SORA_JUMP_HEIGHT=310, SORA_AIR_STRIKE_LIFT=16 };

/* Base Sora's stationary ground chain and stock aerial links. */
typedef struct {unsigned motion,next;float link,end,first_contact,last_contact;} SoraGuestStrike;

static inline const SoraGuestStrike *sora_guest_strike(unsigned motion){
    static const SoraGuestStrike strikes[]={
        {604,612,23,48,16,26},{612,616,44,72,20,39},{616,0,0,80,23,32},
        {724,728,22,60,14,22},{728,732,20,60,12,20},{732,0,0,66,16,32}
    };
    for(unsigned i=0;i<sizeof strikes/sizeof *strikes;i++)
        if(motion==strikes[i].motion) return &strikes[i];
    return 0;
}

/* The native player can select alternate poses with identical weapon contacts. */
static inline int sora_strike_phase(unsigned motion,float phase,int recovery){
    if(motion==776){
        /* AerF's final two contacts run together with no defensive opening. */
        static const struct { int first,last; } contacts[]={{10,18},{28,34},{52,62},{80,124}};
        unsigned count=sizeof contacts/sizeof *contacts;
        int last=contacts[count-1].last;
        if(recovery) return phase>last && phase<=last+12;
        int windup=0;
        for(unsigned i=0;i<count;i++){
            if(phase>=contacts[i].first && phase<=contacts[i].last) return 0;
            if(phase>=contacts[i].first-5 && phase<contacts[i].first) windup=1;
        }
        return windup;
    }
    if(motion==620) motion=616;
    if(motion==736) motion=732;
    const SoraGuestStrike *strike=sora_guest_strike(motion);
    if(!strike) return -1;
    return recovery ? phase>strike->last_contact && phase<=strike->last_contact+12 :
        phase>=strike->first_contact-5 && phase<strike->first_contact;
}

static inline unsigned sora_guest_next_strike(unsigned motion,float phase,int air){
    const SoraGuestStrike *strike=sora_guest_strike(motion);
    if(strike && (motion>=724)==air && phase<strike->end-1)
        return phase>=strike->link?strike->next:0;
    return air?724:604;
}
