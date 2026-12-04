#pragma once
#include "tweaks_game.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

enum { HOST_SNAPSHOT_SIZE=65, POSE_SNAPSHOT_SIZE=89, MAGIC_SNAPSHOT_FIELDS=33, MAGIC_SNAPSHOT_SIZE=49 };

/* H2 can arrive before H1, after it, or replace a dropped H1 entirely. */
static inline int snapshot_pose_due(uint32_t incoming,uint32_t position_tick,uint32_t pose_tick){
    return incoming>=position_tick && incoming>pose_tick;
}

static inline int snapshot_headings(uint32_t first,uint32_t second,float yaw[2]){
    memcpy(yaw,&first,sizeof first);
    memcpy(yaw+1,&second,sizeof second);
    return isfinite(yaw[0]) && isfinite(yaw[1]) && fabsf(yaw[0])<=6.283186f && fabsf(yaw[1])<=6.283186f;
}

static inline int snapshot_magic_valid(uint32_t words[4]){
    if(!words[1] || words[1]>255 || words[0]>words[1]) return 0;
    float charge,maximum;
    memcpy(&charge,words+2,sizeof charge);
    memcpy(&maximum,words+3,sizeof maximum);
    if(words[0] || !(maximum<=36000.f && charge>0 && charge<=maximum))
        words[2]=words[3]=0;
    return 1;
}

static inline uint32_t snapshot_model(uintptr_t actor){
    uintptr_t row=call4(0x4ad270,rd32(actor+8),0,0,0);
    if(!row || !rd8(row+8)) return 0;
    /* Campaign swaps different models and motion sets into the same object ID. */
    uint32_t hash=2166136261u;
    for(int field=8;field<=40;field+=32){
        for(int i=0;i<32;i++){
            uint8_t ch=rd8(row+field+i);
            hash=(hash^ch)*16777619u;
            if(!ch) break;
        }
    }
    return hash;
}

static inline void snapshot_apply_pose(uintptr_t actor,unsigned model,unsigned motion,float yaw){
    if(!model || snapshot_model(actor)!=model) return;
    ((void (*)(uintptr_t,float))rmc_site(0x3b6560))(actor,yaw);
    if(motion>=2048 || motion==rd32(actor+0x184)) return;
    uintptr_t overlay=rd64(actor+0x160),base=rd64(actor+0x158);
    if((overlay && call4(0x40d7a0,overlay,motion,0,0)) ||
       (base && call4(0x40d7a0,base,motion,0,0)))
        ((void (*)(uintptr_t,int,float,float))rmc_site(0x3c8cd0))(actor+0x158,motion,0.f,0.f);
}
