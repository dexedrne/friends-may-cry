#pragma once

/* Sample combat buttons on game frames so a tap between two network sends survives. */
struct guest_pad {
    int jump_down, jump_pending, attack_pending;
};

static inline void guest_sample_buttons(struct guest_pad *pad,int jump,int attack){
    if(jump && !pad->jump_down) pad->jump_pending=1;
    pad->jump_down=jump;
    if(attack) pad->attack_pending=1;
}

static inline char guest_command(struct guest_pad *pad,int attack,char direction){
    if(pad->jump_pending){
        pad->jump_pending=0;
        return 'J';
    }
    if(pad->attack_pending || attack){
        pad->attack_pending=0;
        return 'F';
    }
    return direction;
}
