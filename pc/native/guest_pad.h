#pragma once

/* Sample jump on game frames so a tap between two network sends survives. */
struct guest_pad {
    int jump_down, jump_pending;
};

static inline void guest_sample_jump(struct guest_pad *pad,int down){
    if(down && !pad->jump_down) pad->jump_pending=1;
    pad->jump_down=down;
}

static inline char guest_command(struct guest_pad *pad,int attack,char direction){
    if(pad->jump_pending){
        pad->jump_pending=0;
        return 'J';
    }
    return attack?'F':direction;
}
