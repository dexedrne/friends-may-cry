#pragma once
#include <math.h>

/* Match native Arena's travel, recovery and stand-off distance. */
enum { GUEST_DASH_FRAMES=14, GUEST_DASH_RECOVERY=42 };

/* KH2 can keep the last combo pose after releasing the action. */
static inline int guest_motion_locked(unsigned motion,int active_action){
    return (motion>=10 && motion<=19) || (motion>=201 && motion<=206 && active_action);
}

static inline int guest_dash_step(const float from[3],const float to[3],int starting,float *x,float *z){
    float dx=to[0]-from[0], dz=to[2]-from[2];
    float distance=hypotf(dx,dz);
    if(!isfinite(distance) || !(fabsf(to[1]-from[1])<=110.f) || distance>1200.f ||
       distance<=111.f || (starting && distance<240.f)) return 0;
    float scale=fminf(45.f,distance-110.f)/distance;
    *x=dx*scale;
    *z=dz*scale;
    return 1;
}

/* Native Arena uses 165 units of ground reach and a 110-unit height limit. */
static inline char practice_cpu_input(int level,float x,float y,float z,unsigned since_attack){
    if(!level || !isfinite(x) || !isfinite(y) || !isfinite(z)) return '.';
    if(hypotf(x,z)>165.f)
        return fabsf(x)>fabsf(z)?(x>0?'D':'A'):(z>0?'W':'S');
    unsigned recovery=level==1?120:level==2?72:45;
    return fabsf(y)<=110.f && since_attack>=recovery?'F':'.';
}
