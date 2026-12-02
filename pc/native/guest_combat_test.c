#include <assert.h>
#include "coop_guest.c"

static unsigned char host_data[0xa00], guest_data[0xa00], row[96];
static unsigned attacks;
static const char *last_action;
static int guard, reversal, sora;
static unsigned last_motion,jump_action,jumps;
static float jump_height;
static uint16_t room;

int mp_pc_arena(void){ return 1; }
int mp_pc_sora_guest(void){ return sora; }
void mp_update_guest_blade(uintptr_t actor){ assert(actor==(uintptr_t)guest_data); }
int mp_guest_guard(int press){ if(press) guard=1; return guard; }
int mp_guest_reversal(int press){ if(press) reversal=1; return reversal; }
void mp_guest_guard_tick(void){}
int practice_player_windup(u64 actor){ assert(actor==(uintptr_t)host_data); return 0; }

static u64 object_row(u64 id,u64 b,u64 c,u64 d){
    assert(id==1 && !b && !c && !d);
    return (uintptr_t)row;
}

static u64 unused_result(u64 a,u64 b,u64 c,u64 d){
    (void)a; (void)b; (void)c; (void)d;
    return 0;
}

static void face(uintptr_t actor,float yaw){ assert(actor==(uintptr_t)guest_data && isfinite(yaw)); }

static void move(uintptr_t motion,int slot,float start,float blend){
    assert(motion==(uintptr_t)guest_data+0x158 && (sora || slot==2) && !start && !blend);
    last_motion=(unsigned)slot;
    if(sora) wr32((uintptr_t)guest_data+0x184,last_motion);
}

static u64 start_action(u64 script,u64 action,u64 c,u64 d){
    assert(script==(uintptr_t)guest_data+0x390 && !c && !d);
    last_action=(const char *)action;
    ++attacks;
    return 0;
}
static void jump(uintptr_t actor,float height){
    assert(actor==(uintptr_t)guest_data);
    jump_height=height;
    ++jumps;
}
static u64 jump_state(u64 actor,u64 action,u64 c,u64 d){
    assert(actor==(uintptr_t)guest_data && !c && !d);
    jump_action=(unsigned)action;
    return 0;
}
static u64 motion_present(u64 bank,u64 motion,u64 c,u64 d){
    assert(bank==1 && motion==692 && !c && !d);
    return 1;
}

unsigned char *rmc_site(unsigned id){
    switch(id){
    case 0x717008: return (void *)&room;
    case 0x4ad270: return (void *)object_row;
    case 0x3cae60: return (void *)start_action;
    case 0x3b6560: return (void *)face;
    case 0x3c8cd0: return (void *)move;
    case 0x3cbc30: return (void *)jump;
    case 0x3b4da0: return (void *)jump_state;
    case 0x40d7a0: return (void *)motion_present;
    case 0x3bda50: case 0x3bee60: case 0x1b8070: case 0x3ba9a0:
        return (void *)unused_result;
    default: assert(!"unexpected game call"); return NULL;
    }
}

static void input(char key){
    ++host_tick;
    advance_dash();
    duel_input((uintptr_t)host_data,(uintptr_t)guest_data,key,1);
    held=key;
}

static void phase(float value){ memcpy(guest_data+0x19c,&value,sizeof value); }

int main(void){
    uintptr_t guest=(uintptr_t)guest_data;
    strcpy((char *)row+8,"N_PO010_RTN");
    wr32(guest+8,1);
    wr64(guest+0x4a0,1);
    input('F');
    assert(attacks==1 && !strcmp(last_action,"atk_combo_g"));

    wr32(guest+0x184,201);
    wr64(guest+0x4b0,1);
    input('F');
    for(int i=0;i<60;i++) input('.');
    assert(attacks==1 && queued_attack);
    wr64(guest+0x4b0,0);
    wr32(guest+0x18c,0x40);
    input('.');
    assert(attacks==2 && !strcmp(last_action,"atk_combo_a") && !queued_attack);
    wr32(guest+0x18c,0);
    for(int i=0;i<60;i++) input('.');
    assert(attacks==2);

    for(const char *defense="GV";*defense;defense++){
        wr64(guest+0x4b0,1);
        input('F');
        assert(queued_attack);
        wr64(guest+0x4b0,0);
        input(*defense);
        assert(!queued_attack && (guard || reversal));
        guard=reversal=0;
        for(int i=0;i<60;i++) input('.');
        assert(attacks==2);
    }

    float start_distance=330.f, stop_distance=110.f;
    memcpy(guest_data+0x670,&start_distance,sizeof start_distance);
    input('H');
    assert(dash_frames==GUEST_DASH_FRAMES && !queued_attack);
    input('F');
    assert(queued_attack && attacks==2);
    memcpy(guest_data+0x670,&stop_distance,sizeof stop_distance);
    for(int i=0;i<GUEST_DASH_FRAMES-2;i++) input('.');
    assert(attacks==2 && queued_attack);
    input('.');
    assert(attacks==3 && !strcmp(last_action,"atk_combo_g") && !queued_attack);

    for(int i=0;i<60;i++) input('.');
    memcpy(guest_data+0x670,&start_distance,sizeof start_distance);
    input('F');
    assert(dash_frames==GUEST_DASH_FRAMES && !queued_attack);
    memcpy(guest_data+0x670,&stop_distance,sizeof stop_distance);
    for(int i=0;i<60;i++) input('.');
    assert(attacks==3);
    input('F');
    assert(attacks==4 && !strcmp(last_action,"atk_combo_g"));

    for(int i=0;i<60;i++) input('.');
    memcpy(guest_data+0x670,&start_distance,sizeof start_distance);
    memcpy(guest_data+0x674,(float[]){-80.f},sizeof(float));
    wr32(guest+0x18c,0x40);
    input('F');
    assert(!dash_frames && attacks==5 && !strcmp(last_action,"atk_combo_a"));
    input('H');
    assert(dash_frames==GUEST_DASH_FRAMES && attacks==5 && !queued_attack);
    wr32(guest+0x18c,0);
    memcpy(guest_data+0x674,(float[]){0.f},sizeof(float));
    memcpy(guest_data+0x670,&stop_distance,sizeof stop_distance);

    strcpy((char *)row+8,"MP_KAIRI_RTN");
    for(int i=0;i<45;i++) input('.');
    input('F');
    assert(attacks==6 && !strcmp(last_action,"atk_combo_g"));
    sora=1;
    strcpy((char *)row+8,"AR_SORA");
    wr64(guest+0x4a0,0);
    wr32(guest+0x184,0);
    input('.');
    input('F');
    assert(last_motion==604 && !queued_attack);
    phase(23);
    input('F');
    assert(last_motion==604 && !queued_attack);
    input('.');
    phase(22);
    input('F');
    assert(last_motion==604 && queued_attack);
    phase(23);
    input('.');
    assert(last_motion==612 && !queued_attack);
    phase(44);
    input('F');
    assert(last_motion==616 && !queued_attack && !jumps);
    phase(79);
    input('.');
    assert(last_motion==0);
    wr64(guest+0x158,1);
    input('G');
    assert(last_motion==692 && guard);
    guard=0;
    input('.');
    assert(last_motion==0);
    input('V');
    assert(last_motion==814 && reversal);
    reversal=0;
    input('.');
    assert(last_motion==0);
    input('J');
    assert(jump_action==1 && jump_height==310.f && jumps==1 && last_motion==0);
    wr32(guest+0x18c,0x40);
    input('F');
    assert(last_motion==724 && jump_action==1 && jump_height==16.f && jumps==2 && attacks==6);
    phase(22);
    input('.');
    input('F');
    assert(last_motion==728 && jump_action==1 && jump_height==16.f && jumps==3);
    phase(20);
    input('.');
    input('F');
    assert(last_motion==724 && jump_action==1 && jump_height==16.f && jumps==4);
    phase(21);
    input('.');
    input('F');
    assert(last_motion==724 && queued_attack && jumps==4);
    phase(22);
    input('.');
    assert(last_motion==776 && !queued_attack && jumps==5);
    wr32(guest+0x184,728);
    phase(20);
    input('F');
    assert(last_motion==724 && sora_guest_repeated_opener);
    wr32(guest+0x18c,0);
    wr32(guest+0x184,0);
    duel_input((uintptr_t)host_data,guest,'.',0);
    assert(rd32(guest+0x184)==0 && !queued_attack && !sora_guest_repeated_opener);
    duel_input((uintptr_t)host_data,guest,'F',0);
    assert(last_motion==604 && !queued_attack);
    phase(23);
    duel_input((uintptr_t)host_data,guest,'F',0);
    assert(last_motion==612 && !queued_attack);

    uintptr_t host=(uintptr_t)host_data;
    last_attack=host_tick-120;
    wr32(guest+0x184,0);
    guard=1;
    practice_companion(host,guest,2,1);
    assert(held=='F' && rd32(guest+0x184)==0);
    guard=0;
    memcpy(guest_data+0x670,&start_distance,sizeof start_distance);
    practice_companion(host,guest,2,0);
    assert(held=='A' && rd32(guest+0x184)==0);
    memcpy(guest_data+0x670,&stop_distance,sizeof stop_distance);
    practice_companion(host,guest,2,0);
    assert(held=='F' && rd32(guest+0x184)==604);
    phase(22);
    practice_companion(host,guest,2,0);
    assert(held=='.' && rd32(guest+0x184)==604);
    phase(23);
    memcpy(guest_data+0x670,(float[]){111.f},sizeof(float));
    practice_companion(host,guest,2,0);
    assert(held=='.' && rd32(guest+0x184)==604);
    memcpy(guest_data+0x670,&stop_distance,sizeof stop_distance);
    practice_companion(host,guest,2,0);
    assert(held=='F' && rd32(guest+0x184)==612);

    sora=0;
    strcpy((char *)row+8,"N_PO010_RTN");
    wr64(guest+0x4a0,1);
    wr32(guest+0x184,0);
    memcpy(host_data+0x674,(float[]){-120.f},sizeof(float));
    last_attack=host_tick-120;
    practice_companion(host,guest,3,1);
    assert(held=='J' && attacks==7 && !strcmp(last_action,"atk_combo_a") && !dash_frames);
    puts("Windows host dispatched queued guest attacks once after recovery or Light Dash. Guard and Reversal canceled them.");
    puts("Guest aerial Attack, explicit Light Dash, and the Hard Practice aerial response passed.");
    return 0;
}
