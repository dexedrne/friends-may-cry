#include <assert.h>
#include "tweaks_game.h"
#include "multiplayer.h"

typedef struct { int wButtons,sThumbLX,sThumbLY,bRightTrigger; } XINPUT_GAMEPAD;
static int practice=1,gauntlet_stage,mp_outcome,mp_departure;
FILE *open_packed(const char *name);
#include "practice_roster.inc"

static void face(u64 actor,float yaw){assert(actor && isfinite(yaw));}
static void play(u64 motion,int bank,float start,float blend){
    assert(motion && bank>=1024 && !start && !blend);
}
unsigned char *rmc_site(unsigned id){
    if(id==0x3b6560)return (void *)face;
    assert(id==0x3c8cd0);
    return (void *)play;
}
void rmc_hook(unsigned id,void *fn,void **orig){(void)id;(void)fn;(void)orig;}

int main(void){
    unsigned char player[0x700]={0},opponent[0x700]={0};
    uintptr_t a=(uintptr_t)player,b=(uintptr_t)opponent;
    float delta[3]={0,7,0};
    int square=0;
    XINPUT_GAMEPAD pad={.wButtons=0x4000};
    assert(practice_key(pad,&square)=='G');
    pad.bRightTrigger=255;
    assert(practice_key(pad,&square)=='G');
    pad.wButtons=0;
    assert(practice_key(pad,&square)=='.');
    pad.wButtons=0x4000;
    assert(practice_key(pad,&square)=='V');
    assert(practice_key(pad,&square)=='.');
    roster_picks[0]=15;
    roster_set(a+0x670,-1500);
    roster_set(b+0x670,-300);
    for(unsigned frame=1;frame<=100;frame++){
        float before=roster_float(a+0x670);
        roster_step(0,a,b,'D',frame);
        assert(roster_float(a+0x670)==before);
        assert(practice_horizontal(a,(uintptr_t)delta));
        assert(delta[0]==12 && delta[1]==7 && delta[2]==0);
        roster_set(a+0x670,before+delta[0]);
    }
    assert(roster_float(a+0x670)==roster_float(b+0x670));
    roster_step(0,a,b,'.',101);
    assert(practice_horizontal(a,(uintptr_t)delta) && delta[0]==0);
    roster_set(b+0x670,-250);
    roster_step(0,a,b,'V',102);
    assert(practice_horizontal(a,(uintptr_t)delta));
    assert(fabsf(delta[0])<0.001f && fabsf(delta[2]-9.f)<0.001f);
    roster_set(a+0x678,9);
    assert(practice_horizontal(a,(uintptr_t)delta) && fabsf(delta[2])<0.001f);
    roster_set(b+0x678,200); /* The opponent moves after the side step starts. */
    roster_step(0,a,b,'.',103);
    assert(practice_horizontal(a,(uintptr_t)delta) && fabsf(delta[2]-9.f)<0.001f);
    roster_step(0,a,b,'F',114);
    assert(roster[0].bank==0);
    roster_set(b+0x678,9);
    roster_step(0,a,b,'E',115);
    assert(practice_horizontal(a,(uintptr_t)delta) && delta[0]==-8 && delta[2]==0);
    assert(!practice_horizontal(b,(uintptr_t)delta));
    mp_outcome=2;
    assert(!practice_horizontal(a,(uintptr_t)delta));
    puts("Practice roster crossed Station Plaza, stopped and evaded using KH2 movement deltas.");
}
