#pragma once
#include "arena_defense.h"

/* Sample combat buttons on game frames so a tap between two network sends survives. */
struct guest_pad {
    int jump_down, jump_pending, attack_down, attack_pending;
    int defense_down, defense_pending;
    int rt_down;
};

static inline void guest_sample_buttons(struct guest_pad *pad,int jump,int attack){
    if(jump && !pad->jump_down){
        pad->attack_pending=0;
        pad->jump_pending=1;
    }
    pad->jump_down=jump;
    if(attack && !pad->attack_down) pad->attack_pending=attack;
    pad->attack_down=attack;
}

static inline void guest_sample_defense(struct guest_pad *pad,int action){
    if(action && !pad->defense_down){
        pad->jump_pending=0;
        pad->attack_pending=0;
        pad->defense_pending=action;
    }
    pad->defense_down=action;
}

static inline void guest_sample_shortcut(struct guest_pad *pad,int jump,int attack,int defense){
    /* Releasing L1 must not replay a held shortcut as a combat press. */
    pad->jump_down=jump;
    pad->attack_down=attack;
    pad->defense_down=defense;
}

static inline void guest_suspend_buttons(struct guest_pad *pad){
    /* The first live sample can release buttons but cannot replay held presses. */
    *pad=(struct guest_pad){.jump_down=1,.attack_down=1,.defense_down=1,.rt_down=1};
}

static inline void guest_sample_arena(struct guest_pad *pad,unsigned buttons,unsigned lt,unsigned rt,int blizzard){
    int jump=buttons&0x1000, attack=buttons&0x2000;
    char defense=arena_defense(buttons,rt);
    if(buttons&0x100) guest_sample_shortcut(pad,jump,attack,defense);
    else{
        int action=lt>=128 && !defense?'H':blizzard && rt>=128 && !defense?'M':'F';
        /* Keep Blizzard selected until Circle releases, even if RT registered late. */
        if(blizzard && !defense && action=='F' && pad->attack_down=='M') action='M';
        if(attack && !jump && action=='M' && rt>=128 && !pad->rt_down && pad->attack_down=='F')
            pad->attack_pending='M';
        guest_sample_buttons(pad,jump,attack?action:0);
        guest_sample_defense(pad,defense);
    }
    pad->rt_down=rt>=128;
}

static inline char guest_command(struct guest_pad *pad,int attack,char direction){
    if(pad->defense_pending){
        char action=pad->defense_pending;
        pad->defense_pending=0;
        return action;
    }
    if(pad->jump_pending){
        pad->jump_pending=0;
        return 'J';
    }
    if(pad->attack_pending){
        char action=pad->attack_pending;
        pad->attack_pending=0;
        return action;
    }
    return attack?'F':direction;
}
