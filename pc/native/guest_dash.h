#pragma once
#include <math.h>

/* Match native Arena's travel, recovery and stand-off distance. */
enum { GUEST_DASH_FRAMES=14, RIKU_DASH_FRAMES=18, GUEST_DASH_STEP=45, RIKU_DASH_STEP=56, GUEST_DASH_RECOVERY=42, GUEST_DASH_MIN=240, GUEST_DASH_MAX=1200 };

/* KH2 can keep the last combo pose after releasing the action. */
static inline int guest_motion_locked(unsigned motion,int active_action){
    return (motion>=10 && motion<=19) || (motion>=201 && motion<=206 && active_action);
}

static inline int guest_dash_step(const float from[3],const float to[3],int starting,float step,float *x,float *z){
    float dx=to[0]-from[0], dz=to[2]-from[2];
    float distance=hypotf(dx,dz);
    if(!isfinite(distance) || !(fabsf(to[1]-from[1])<=110.f) || distance>GUEST_DASH_MAX ||
       distance<=111.f || (starting && distance<GUEST_DASH_MIN)) return 0;
    float scale=fminf(step,distance-110.f)/distance;
    *x=dx*scale;
    *z=dz*scale;
    return 1;
}

enum { PRACTICE_HARD=3, PRACTICE_EXPERT, PRACTICE_MASTER, PRACTICE_COUNTER_WINDOW=60 };
static inline unsigned practice_cpu_recovery(int level){
    switch(level){
    case 1: return 120;
    case 2: case PRACTICE_EXPERT: return 72;
    case PRACTICE_MASTER: return 52;
    default: return 45;
    }
}

static inline char practice_cpu_heading(float x,float z){
    return fabsf(x)>fabsf(z)?(x>0?'D':'A'):(z>0?'W':'S');
}

/* Native Arena uses 165 units of ground reach and a 110-unit height limit. */
static inline char practice_cpu_input(int level,float x,float y,float z,unsigned since_attack,int dash_ready){
    if(!level || !isfinite(x) || !isfinite(y) || !isfinite(z)) return '.';
    float distance=hypotf(x,z);
    if(level>=PRACTICE_HARD && dash_ready && distance>=GUEST_DASH_MIN && distance<=GUEST_DASH_MAX && fabsf(y)<=110.f)
        return 'H';
    if(distance>(level==PRACTICE_MASTER?135.f:165.f))
        return practice_cpu_heading(x,z);
    return fabsf(y)<=110.f && since_attack>=practice_cpu_recovery(level)?'F':'.';
}

/* The companion aerial combo includes its own takeoff. KH2 height decreases upward. */
static inline int practice_cpu_aerial(int level,float x,float y,float z,unsigned since_attack){
    return level>=PRACTICE_HARD && since_attack>=practice_cpu_recovery(level) &&
           y< -90.f && y>= -140.f && hypotf(x,z)<=130.f;
}

static inline int practice_cpu_can_punish(int level,float distance,float height){
    return level==PRACTICE_MASTER && distance<=135.f && height>=-90.f && height<=110.f;
}
