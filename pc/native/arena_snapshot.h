#pragma once
#include "tweaks_game.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

enum { HOST_SNAPSHOT_SIZE=65, POSE_SNAPSHOT_SIZE=89 };

/* H2 can arrive before H1, after it, or replace a dropped H1 entirely. */
static inline int snapshot_pose_due(uint32_t incoming,uint32_t position_tick,uint32_t pose_tick){
    return incoming>=position_tick && incoming>pose_tick;
}

static inline int snapshot_headings(uint32_t first,uint32_t second,float yaw[2]){
    memcpy(yaw,&first,sizeof first);
    memcpy(yaw+1,&second,sizeof second);
    return isfinite(yaw[0]) && isfinite(yaw[1]) && fabsf(yaw[0])<=6.283186f && fabsf(yaw[1])<=6.283186f;
}

static inline void snapshot_apply_pose(uintptr_t actor,unsigned model,unsigned motion,float yaw){
    if(rd32(actor+8)!=model) return;
    ((void (*)(uintptr_t,float))rmc_site(0x3b6560))(actor,yaw);
    if(motion>=2048 || motion==rd32(actor+0x184)) return;
    uintptr_t overlay=rd64(actor+0x160),base=rd64(actor+0x158);
    if((overlay && call4(0x40d7a0,overlay,motion,0,0)) ||
       (base && call4(0x40d7a0,base,motion,0,0)))
        ((void (*)(uintptr_t,int,float,float))rmc_site(0x3c8cd0))(actor+0x158,motion,0.f,0.f);
}
