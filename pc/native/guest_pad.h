#pragma once

/* Sample combat buttons on game frames so a tap between two network sends survives. */
struct guest_pad {
    int jump_down, jump_pending, attack_down, attack_pending;
    int defense_down, defense_pending;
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
