#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
enum { ARENA_GUARD_FRAMES=8, ARENA_RIKU_GUARD_FRAMES=12, ARENA_GUARD_REARM=24, ARENA_GUARD_RECOIL=12 };
enum { ARENA_REVERSAL_FRAMES=12, ARENA_REVERSAL_REARM=24 };

/* XInput X is the left face button (Square on PlayStation). */
static inline char arena_defense(unsigned buttons,unsigned right_trigger){
    return buttons&0x4000 ? (right_trigger>=128?'V':'G') : 0;
}

static inline int arena_standard_spell(uintptr_t attack){
    const unsigned char *row=(const void *)attack;
    return row && row[5]==1 && row[4]<5;
}

static inline int arena_guard_reaches(uintptr_t attacker,uintptr_t defender,int standard_spell){
    if(standard_spell) return 1;
    float from[3],to[3];
    memcpy(from,(const void *)(attacker+0x670),sizeof from);
    memcpy(to,(const void *)(defender+0x670),sizeof to);
    float dx=from[0]-to[0],dz=from[2]-to[2];
    return dx*dx+dz*dz<=240.f*240.f;
}

static inline float arena_reversal_heading(float dx,float dz,float yaw){
    return dx || dz?atan2f(dz,-dx):yaw+1.5707963f;
}

struct arena_reversal_path { float x,z,dx,dz; };

static inline struct arena_reversal_path arena_reversal_path(float x,float z,float yaw){
    return (struct arena_reversal_path){x,z,sinf(yaw),cosf(yaw)};
}

static inline void arena_reversal_delta(struct arena_reversal_path path,float x,float z,
                                        unsigned elapsed,float *dx,float *dz){
    float progress=(x-path.x)*path.dx+(z-path.z)*path.dz;
    float step=fminf(9.f,fmaxf(0.f,elapsed*9.f-progress));
    *dx=path.dx*step;
    *dz=path.dz*step;
}
