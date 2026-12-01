#pragma once
/* XInput X is the left face button (Square on PlayStation). */
static inline char arena_defense(unsigned buttons,unsigned right_trigger){
    return buttons&0x4000 ? (right_trigger>=128?'V':'G') : 0;
}
