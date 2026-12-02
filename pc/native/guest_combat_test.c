#include <assert.h>
#include "coop_guest.c"

static unsigned char host_data[0xa00], guest_data[0xa00], row[96];
static unsigned attacks;
static const char *last_action;
static int guard, reversal;

int mp_pc_arena(void){ return 1; }
void mp_update_guest_blade(uintptr_t actor){ assert(actor==(uintptr_t)guest_data); }
int mp_guest_guard(int press){ if(press) guard=1; return guard; }
int mp_guest_reversal(int press){ if(press) reversal=1; return reversal; }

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
    assert(motion==(uintptr_t)guest_data+0x158 && slot==2 && !start && !blend);
}

static u64 start_action(u64 script,u64 action,u64 c,u64 d){
    assert(script==(uintptr_t)guest_data+0x390 && !c && !d);
    last_action=(const char *)action;
    ++attacks;
    return 0;
}

unsigned char *rmc_site(unsigned id){
    switch(id){
    case 0x4ad270: return (void *)object_row;
    case 0x3cae60: return (void *)start_action;
    case 0x3b6560: return (void *)face;
    case 0x3c8cd0: return (void *)move;
    case 0x3bda50: case 0x3bee60: case 0x1b8070: case 0x3ba9a0:
        return (void *)unused_result;
    default: assert(!"unexpected game call"); return NULL;
    }
}

static void input(char key){
    ++host_tick;
    advance_dash();
    duel_input((uintptr_t)host_data,(uintptr_t)guest_data,key,1);
}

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

    strcpy((char *)row+8,"MP_KAIRI_RTN");
    for(int i=0;i<45;i++) input('.');
    input('F');
    assert(attacks==5 && !strcmp(last_action,"atk_combo_g"));
    puts("Windows host dispatched queued guest attacks once after recovery or Light Dash. Guard and Reversal canceled them.");
    return 0;
}
