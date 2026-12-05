#include <assert.h>
#include "tweaks_game.h"
#include "multiplayer.h"

#include <windows.h>
#include <xinput.h>
static short keys[256];
#define GetAsyncKeyState(key) keys[(unsigned)(key)]
#include "controller.h"
#include "guest_pad.h"
#undef GetAsyncKeyState
static int practice=1,gauntlet_stage,mp_outcome,mp_departure,network_roster;
static int solo_riku;
static int solo_final(void){return solo_riku && gauntlet_stage==3;}
static unsigned roster_guest_hits;
void coop_roster_guest_hit(void){ ++roster_guest_hits; }
static int network_roster_active(void){return network_roster;}
static unsigned recoil_mask;
static int mp_pc_guard_recoiling(int side){ return (recoil_mask>>side)&1; }
static void mp_note_guard_recoil(int side){ (void)side; }
FILE *open_packed(const char *name){
    if(!strcmp(name,"roster/B_EX400.bin")) return fopen("../larxene-practice/roster/B_EX400.bin","rb");
    return !strcmp(name,"roster/riku-shared.bin")?fopen("../riku-practice/roster/riku-shared.bin","rb"):NULL;
}
static int player_weapon_hit(uintptr_t player,uintptr_t attacker);
int look_axel_motion_owned(uint64_t bank){return bank==0x1234;}
int look_kairi_full_combo_owned(uint64_t bank){return bank==0x4321;}
int look_friends_blade_playing(uint64_t actor){return *(const uint64_t *)(uintptr_t)(actor+0x170)==0x5679;}
int look_xion_combo_bound(uint64_t actor){
    return *(const uint64_t *)(uintptr_t)(actor+0x158)==0x5678;
}
#include "practice_roster.inc"

static int roster_damage(int side,u64 attack){
    int damage=roster_contact_power(side,attack);
    if(damage>0) roster_confirm_contact(&roster[side]);
    return damage;
}

static u64 motion_seen[2];
static float motion_floats[2];
static u64 native_motion(u64 a,u64 b,float c,float d){motion_seen[0]=a;motion_seen[1]=b;motion_floats[0]=c;motion_floats[1]=d;return 77;}
static u64 airborne(u64 a,u64 b,u64 c,u64 d){(void)a;(void)b;(void)c;(void)d;return 0;}
static u64 reset_actors[2];
static int capture_reset_facing;
static float reset_facing[2];
static int launch_calls,jump_motion;
void mp_start_jump(uintptr_t actor,int action,float height){
    assert(actor==reset_actors[1] && action==1 && height==140.f);
    ++launch_calls;
}
static void face(u64 actor,float yaw){
    assert(actor && isfinite(yaw));
    if(capture_reset_facing) reset_facing[actor==reset_actors[1]]=yaw;
}
static unsigned char attacks[5][16];
static unsigned reset_steps[2],mp_refills;
static u64 refill_mp(u64 sheet,u64 b,u64 c,u64 d){
    assert(!b && !c && !d);
    ++mp_refills;
    wr32(sheet+0x180,rd32(sheet+0x184));
    wr64(sheet+0x1bc,0);
    return 0;
}
static uintptr_t weapon_objects[3];
static u32 spells[3][4]={{8,1,0,6},{9,5,0,7},{10,0,0,0}};
static unsigned char spell_vms[3][0x68];
static uintptr_t spell_head=(uintptr_t)&spells[0];
static unsigned spells_cancelled;
static unsigned char items[5][32];
static u64 item_head,item_tail;
static unsigned items_freed;
static u64 free_item(u64 task,u64 b,u64 c,u64 d){
    assert(!b && !c && !d && rd32(task+0x18)==0);
    for(unsigned i=0;i<5;i++) if(task==(u64)items[i]) items_freed|=1u<<i;
    return 0;
}
static u64 cancel_spell(u64 task,u64 release,u64 c,u64 d){
    assert(release==1 && !c && !d);
    if(task==(uintptr_t)&spells[0]) spells_cancelled|=1;
    else {assert(task==(uintptr_t)&spells[2]); spells_cancelled|=2;}
    memset((void *)task,0,sizeof spells[0]);
    return 0;
}
static u64 decode_owner(u64 id,u64 b,u64 c,u64 d){
    assert(!b && !c && !d);
    if(!id)return 0;
    if(id>=11 && id<=15)return (u64)items[id-11];
    if(id>=8 && id<=10)return (uintptr_t)spell_vms[id-8];
    if(id==6 || id==7)return (uintptr_t)&spells[id-5];
    assert(id>=3 && id<=5);
    return (uintptr_t)&weapon_objects[id-3];
}
static int player_weapon_hit(uintptr_t player,uintptr_t attacker){
    if(player==reset_actors[1])return 0;
    assert(player==reset_actors[0]);
    return attacker==(uintptr_t)&weapon_objects[0] || attacker==(uintptr_t)&weapon_objects[1];
}
static int actor_index(u64 actor){
    assert(actor==reset_actors[0] || actor==reset_actors[1]);
    return actor==reset_actors[1];
}
static u64 actor_id(u64 actor,u64 b,u64 c,u64 d){
    (void)b;(void)c;(void)d;
    return actor?1+actor_index(actor):0;
}
static u64 next_attack(u64 hit,u64 b,u64 c,u64 d){
    (void)b;(void)c;(void)d;
    if(!hit)return (uintptr_t)attacks;
    return hit==(uintptr_t)attacks[4]?0:hit+sizeof attacks[0];
}
static u64 clear_script(u64 script,u64 b,u64 c,u64 d){
    assert(!b && !c && !d);
    assert(reset_steps[actor_index(script-0x390)]++==0);
    return 0;
}
static u64 clear_action(u64 actor,u64 b,u64 c,u64 d){
    assert(!b && !c && !d);
    assert(reset_steps[actor_index(actor)]++==1);
    return 0;
}
static u64 sync_position(u64 actor,u64 pos,u64 c,u64 d){
    assert(pos==actor+0x670 && !c && !d);
    assert(reset_steps[actor_index(actor)]++==3);
    return 0;
}
static void play(u64 motion,int bank,float start,float blend){
    assert(motion && !start && !blend);
    if(launch_calls && motion==reset_actors[1]+0x158) jump_motion=bank;
    if(!bank){assert(reset_steps[actor_index(motion-0x158)]++==2);}
    else assert(bank>=1024 || (launch_calls && bank==3));
}
unsigned char *rmc_site(unsigned id){
    if(id==0x3ba9a0)return (void *)airborne;
    if(id==0x2ae75b0)return (void *)&item_head;
    if(id==0x2ae75b8)return (void *)&item_tail;
    if(id==0x152570)return (void *)free_item;
    if(id==0x2a23a70)return (void *)&spell_head;
    if(id==0x3c5030)return (void *)cancel_spell;
    if(id==0x3c20c0)return (void *)refill_mp;
    if(id==0x4ad270)return (void *)decode_owner;
    if(id==0x4ad240)return (void *)actor_id;
    if(id==0x3cfe90)return (void *)next_attack;
    if(id==0x3ca440)return (void *)clear_script;
    if(id==0x3b4da0)return (void *)clear_action;
    if(id==0x3b64d0)return (void *)sync_position;
    if(id==0x3b6560)return (void *)face;
    assert(id==0x3c8cd0);
    return (void *)play;
}
void rmc_hook(unsigned id,void *fn,void **orig){(void)id;(void)fn;(void)orig;}

static void test_guest_keyboard_taps(void){
    const struct {int modifier,key; char command;} taps[]={
        {0,VK_RETURN,'F'}, {VK_LCONTROL,VK_RETURN,'H'},
        {0,VK_RSHIFT,'G'}, {VK_RCONTROL,VK_RSHIFT,'V'}, {0,VK_SPACE,'J'}
    };
    struct guest_pad queue={0};
    for(unsigned i=0;i<sizeof taps/sizeof *taps;i++){
        XINPUT_GAMEPAD input={0};
        if(taps[i].modifier) keys[taps[i].modifier]=-1;
        keys[taps[i].key]=-1;
        arena_keyboard(&input);
        guest_sample_arena(&queue,input.wButtons,input.bLeftTrigger,input.bRightTrigger,0);
        memset(keys,0,sizeof keys);
        guest_sample_arena(&queue,0,0,0,0);
        assert(guest_command(&queue,0,'D')==taps[i].command);
        assert(guest_command(&queue,0,'D')=='D');
    }
}

static void test_guest_resume_buttons(void){
    const struct {unsigned buttons,lt,rt; char command;} presses[]={
        {0x2000,0,0,'F'},{0x2000,255,0,'H'},{0x1000,0,0,'J'},
        {0x4000,0,0,'G'},{0x4000,0,255,'V'}
    };
    for(unsigned i=0;i<sizeof presses/sizeof *presses;i++){
        struct guest_pad queue={0};
        unsigned buttons=presses[i].buttons,lt=presses[i].lt,rt=presses[i].rt;
        guest_sample_arena(&queue,buttons,lt,rt,0);
        guest_suspend_buttons(&queue);
        assert(guest_command(&queue,0,'.')=='.');
        guest_sample_arena(&queue,buttons,lt,rt,0);
        assert(guest_command(&queue,0,'D')=='D');
        guest_sample_arena(&queue,buttons,0,0,0);
        assert(guest_command(&queue,0,'.')=='.');
        guest_sample_arena(&queue,0,0,0,0);
        guest_sample_arena(&queue,buttons,lt,rt,0);
        guest_sample_arena(&queue,0,0,0,0);
        assert(guest_command(&queue,0,'.')==presses[i].command);
        assert(guest_command(&queue,0,'.')=='.');
    }
    struct guest_pad queue={0};
    guest_suspend_buttons(&queue);
    guest_sample_arena(&queue,0x2100,0,0,0);
    guest_sample_arena(&queue,0x2000,0,0,0);
    assert(guest_command(&queue,0,'.')=='.');
    guest_sample_arena(&queue,0x3000,0,0,0);
    assert(guest_command(&queue,0,'.')=='J');
    assert(guest_command(&queue,0,'.')=='.');
}

static void test_roster_resume_buttons(void){
    const struct { unsigned buttons,lt,rt; int key; } presses[]={
        {0x2000,0,0,'F'}, {0x2000,255,0,'H'}, {0x2000,0,255,'U'},
        {0x1000,0,0,'J'}, {0x4000,0,0,'G'}, {0x4000,0,255,'V'},
        {0x8000,0,0,'T'}, {0x8000,0,255,'L'}
    };
    for(int focus_loss=0;focus_loss<2;focus_loss++){
        for(unsigned i=0;i<sizeof presses/sizeof *presses;i++){
            struct roster_input input={0};
            XINPUT_GAMEPAD pad={.wButtons=presses[i].buttons,.bLeftTrigger=presses[i].lt,.bRightTrigger=presses[i].rt};
            roster[0].queued_attack=1;
            if(focus_loss) assert(roster_input_key(pad,&input,0)=='.');
            else roster_suspend_input(&input);
            assert(!roster[0].queued_attack);
            assert(roster_input_key(pad,&input,1)=='.'); /* First held during the pause. */
            pad.sThumbLX=16000;
            assert(roster_input_key(pad,&input,1)=='D');
            pad.sThumbLX=0;
            assert(roster_input_key((XINPUT_GAMEPAD){0},&input,1)=='.');
            assert(roster_input_key(pad,&input,1)==presses[i].key);
        }
    }
    struct roster_input input={0};
    XINPUT_GAMEPAD pad={.wButtons=0x4000,.sThumbLX=16000};
    assert(roster_input_key(pad,&input,1)=='E');
    roster_suspend_input(&input);
    assert(roster_input_key(pad,&input,1)=='D');
    pad.wButtons=XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_X;
    assert(roster_input_key(pad,&input,1)=='J'); /* Released Cross can jump while Square stays held. */
}

static void test_roster_held_square_followups(void){
    unsigned char actors[2][0x700]={{0}};
    u64 player=(uintptr_t)actors[0],opponent=(uintptr_t)actors[1];
    for(unsigned rt=0;rt<=255;rt+=255){
        assert(roster_load(0,rt?MP_LARXENE:MP_RIKU));
        struct roster_input input={0};
        XINPUT_GAMEPAD pad={.wButtons=0x5000,.bRightTrigger=rt};
        int defense=roster_input_key(pad,&input,1);
        assert(defense==(rt?'V':'G'));
        roster_step(0,player,opponent,defense,100);
        u64 recovery=roster[0].until;
        assert(recovery>100 && roster[0].bank==(rt?R_DODGE:R_GUARD));
        assert(roster_input_key(pad,&input,1)=='.');
        pad.wButtons=0x4000;
        assert(roster_input_key(pad,&input,1)=='.');
        pad.wButtons=0x5000;
        int jump=roster_input_key(pad,&input,1);
        assert(jump=='J');
        roster_step(0,player,opponent,jump,recovery);
        assert(roster[0].bank==R_JUMP && roster[0].jump_end==recovery+40);
        assert(roster_input_key(pad,&input,1)=='.');
        pad.wButtons=0x1000;
        assert(roster_input_key(pad,&input,1)=='.');
        pad.wButtons=0;
        assert(roster_input_key(pad,&input,1)=='.');
        pad.wButtons=0x1000;
        assert(roster_input_key(pad,&input,1)=='J');
    }
    assert(roster_load(0,0));
    struct roster_input input={0};
    XINPUT_GAMEPAD pad={.wButtons=0x4100,.bLeftTrigger=255,.bRightTrigger=255};
    assert(roster_input_key(pad,&input,1)=='.');
    pad.wButtons=0x4000;
    assert(roster_input_key(pad,&input,1)=='.');
    pad.wButtons=0x6000;
    assert(roster_input_key(pad,&input,1)=='F');
    assert(roster_input_key(pad,&input,1)=='.');
    pad.wButtons=0x2000;
    assert(roster_input_key(pad,&input,1)=='.');
}

static void test_guest_combo_resume(void){
    unsigned char actors[2][0x700]={{0}};
    u64 host=(uintptr_t)actors[0],guest=(uintptr_t)actors[1];
    const int fighters[]={MP_RIKU,MP_LARXENE};
    practice=0;
    network_roster=1;
    assert(roster_load(0,0));
    for(unsigned i=0;i<sizeof fighters/sizeof *fighters;i++){
        assert(roster_load(1,fighters[i]));
        roster_set(guest+0x670,0);
        roster_set(host+0x670,150);
        roster_step(1,guest,host,'F',2300);
        u64 recovery=roster[1].until;
        assert(roster[1].bank==0 && roster[1].start==2300 && recovery>2301);
        roster_step(1,guest,host,'F',recovery-1);
        assert(roster[1].queued_attack);

        struct roster_input host_input={0};
        roster_pause_network(&host_input);
        assert(roster[1].bank==0 && roster[1].until==recovery);
        roster_step(1,guest,host,'.',recovery);
        assert(roster[1].bank==R_IDLE); /* The old follow-up was dropped. */
        roster_step(1,guest,host,'F',recovery+1);
        assert(roster[1].bank==0);
        for(const char *key="GV";*key;key++){
            recovery=roster[1].until;
            roster_step(1,guest,host,'F',recovery-2);
            assert(roster[1].queued_attack);
            roster_step(1,guest,host,*key,recovery-1);
            assert(!roster[1].queued_attack);
            roster_step(1,guest,host,'.',recovery);
            assert(roster[1].bank==R_IDLE);
            roster_step(1,guest,host,'F',recovery+1);
            assert(roster[1].bank==0);
        }
    }
    assert(roster_load(1,0));
}

static void test_network_scripted_guard(u64 host,u64 guest){
    const u64 actors[]={host,guest};
    unsigned char attack[48]={0};
    for(int side=0;side<2;side++){
        u64 attacker=actors[side],defender=actors[1-side];
        RFighter *source=&roster[side],*target=&roster[1-side];
        assert(roster_load(side,MP_LARXENE) && roster_load(1-side,MP_RIKU));
        roster_set(attacker+0x670,0); roster_set(defender+0x670,150);
        roster_step(side,attacker,defender,'F',2500);
        roster_step(1-side,defender,attacker,'.',2500);
        roster_step(side,attacker,defender,'.',2509);
        wr16((uintptr_t)attack+2,1847);
        assert(roster_network_hit(1-side,attacker,defender,(uintptr_t)attack,17)==4);
        roster_step(side,attacker,defender,'F',2510);
        roster_step(1-side,defender,attacker,'G',2517);
        assert(source->bank==1 && target->bank==R_GUARD);
        u64 guard_until=target->guard_until;
        wr16((uintptr_t)attack+2,0xffff);
        assert(!roster_network_hit(1-side,attacker,defender,(uintptr_t)attack,17));
        assert(target->guard_until==guard_until && !target->blocked && !source->contact_blocked);

        wr16((uintptr_t)attack+2,1924);
        roster_step(1-side,defender,attacker,'.',2523);
        roster_step(side,attacker,defender,'.',2523);
        assert(!roster_network_hit(1-side,attacker,defender,(uintptr_t)attack,17));
        assert(target->blocked && source->contact_blocked && !source->hit);
        assert(source->contact_frame==2523 && !target->hurt_until);
        roster_step(side,attacker,defender,'F',2524);
        assert(source->bank==1);
        roster_step(1-side,defender,attacker,'.',2545);
        roster_step(side,attacker,defender,'.',2545);
        wr16((uintptr_t)attack+2,1848);
        assert(!roster_network_hit(1-side,attacker,defender,(uintptr_t)attack,17));
        assert(!target->hurt_until && !source->hit);

        u64 recovery=source->until;
        roster_step(side,attacker,defender,'F',recovery);
        assert(source->bank==2 && !source->contact_blocked);
        wr16((uintptr_t)attack+2,1920);
        assert(roster_network_hit(1-side,attacker,defender,(uintptr_t)attack,17)==4);
        assert(source->hit && target->hurt_until);

        assert(roster_load(side,MP_RIKU) && roster_load(1-side,MP_LARXENE));
        roster_step(side,attacker,defender,'F',2600);
        roster_step(1-side,defender,attacker,'G',2608);
        roster_step(side,attacker,defender,'.',2609);
        wr16((uintptr_t)attack+2,128);
        assert(!roster_network_hit(1-side,attacker,defender,(uintptr_t)attack,17));
        assert(source->bank==0 && source->contact_blocked && !source->hit);
        roster_step(side,attacker,defender,'F',2610);
        assert(source->bank==0);
        roster_step(side,attacker,defender,'F',source->until);
        assert(source->bank==1 && !source->contact_blocked);
    }
    puts("Invalid scripted rows kept Guard, blocked swings spent both contacts, and the next attack kept its stage after recovery.");
}

static void test_scripted_guard_recoil(u64 host,u64 guest){
    const u64 actors[]={host,guest};
    for(int side=0;side<2;side++){
        u64 attacker=actors[side],defender=actors[1-side];
        RFighter *source=&roster[side];
        assert(roster_load(side,MP_RIKU));
        recoil_mask=1u<<side;
        roster_set(attacker+0x670,0); roster_set(defender+0x670,150);
        roster_step(side,attacker,defender,'G',2700);
        assert(source->bank<0);
        roster_step(side,attacker,defender,'F',2701);
        roster_step(side,attacker,defender,'.',2711);
        assert(source->bank<0 && source->queued_attack);
        recoil_mask=0;
        roster_step(side,attacker,defender,'.',2712);
        assert(source->bank==0 && !source->queued_attack);

        assert(roster_load(side,MP_RIKU));
        roster_set(attacker+0x674,10.f);
        roster_step(side,attacker,defender,'J',2720);
        roster_step(side,attacker,defender,'F',2722);
        assert(source->bank==R_AIR && source->jump_end==2760);
        roster_step(side,attacker,defender,'.',2750);
        float before=roster_float(attacker+0x674);
        recoil_mask=1u<<side;
        roster_step(side,attacker,defender,'.',2751);
        assert(roster_float(attacker+0x674)>before);
        roster_step(side,attacker,defender,'.',2760);
        assert(roster_float(attacker+0x674)==10.f && !source->jump_end);
        recoil_mask=0;
    }
}

static void test_roster_attack_after_defense(void){
    unsigned char actors[2][0x700]={{0}};
    u64 previous_host=reset_actors[0],previous_guest=reset_actors[1];
    reset_actors[0]=(uintptr_t)actors[0];
    reset_actors[1]=(uintptr_t)actors[1];
    const int fighters[]={MP_RIKU,MP_LARXENE};
    enum { RECOVER, BLOCK, HIT, CANCEL };
    const struct { int key,bank,outcome; } defenses[]={
        {'G',R_GUARD,RECOVER},{'G',R_GUARD,BLOCK},{'V',R_DODGE,RECOVER},
        {'G',R_GUARD,HIT},{'V',R_DODGE,CANCEL}
    };
    practice=0;
    network_roster=1;
    assert(roster_load(0,0) && roster_load(1,0));
    u64 start=2620;
    for(int side=0;side<2;side++){
        u64 actor=(uintptr_t)actors[side],opponent=(uintptr_t)actors[!side];
        roster_set(opponent+0x670,150);
        roster_set(actor+0x670,0);
        for(unsigned i=0;i<sizeof fighters/sizeof *fighters;i++){
            for(unsigned j=0;j<sizeof defenses/sizeof *defenses;j++){
                assert(roster_load(side,fighters[i]));
                RFighter *fighter=&roster[side];
                struct roster_input input={0};
                XINPUT_GAMEPAD pad={.wButtons=0x4000,.bRightTrigger=defenses[j].key=='V'?255:0};
                int defense=side?defenses[j].key:roster_input_key(pad,&input,1);
                roster_step(side,actor,opponent,defense,start);
                assert(fighter->bank==defenses[j].bank && fighter->until>start+2);
                assert(fighter->reversing==(defenses[j].key=='V'));
                u64 recovery=fighter->until;
                pad.wButtons|=0x2000;
                pad.bLeftTrigger=255;
                int attack=side?'F':roster_input_key(pad,&input,1);
                assert(attack=='F'); /* Fresh Circle during defense queues Attack, even with L2. */
                roster_step(side,actor,opponent,attack,start+1);
                assert(fighter->queued_attack && fighter->bank==defenses[j].bank);
                if(!side){
                    assert(roster_input_key(pad,&input,1)=='.');
                    pad.wButtons=0x2000;
                    assert(roster_input_key(pad,&input,1)=='.');
                }
                if(defenses[j].outcome==BLOCK){
                    unsigned previous_hits=roster_guest_hits;
                    int damage=roster_network_hit(side,opponent,actor,0,4);
                    assert(roster_guest_hits==previous_hits);
                    recovery=fighter->until;
                    assert(!damage && fighter->blocked && recovery==start+2);
                }else if(defenses[j].outcome==HIT){
                    roster_step(side,actor,opponent,'.',fighter->guard_until);
                    int damage=roster_network_hit(side,opponent,actor,0,4);
                    recovery=fighter->hurt_until;
                    assert(damage==4 && recovery && !fighter->queued_attack);
                }else if(defenses[j].outcome==CANCEL){
                    roster_step(side,actor,opponent,'G',start+2);
                    assert(!fighter->queued_attack);
                }else{
                    roster_step(side,actor,opponent,'.',recovery-1);
                    assert(fighter->bank==defenses[j].bank);
                }
                roster_step(side,actor,opponent,'.',recovery);
                if(defenses[j].outcome==RECOVER || defenses[j].outcome==BLOCK){
                    int counter=fighters[i]==MP_RIKU && defenses[j].outcome==BLOCK;
                    assert(fighter->bank==(counter?5:0) && fighter->start==recovery && !fighter->queued_attack);
                    if(counter){
                        int index=0;
                        while(index<fighter->count && fighter->rows[index].bank!=5) ++index;
                        assert(index<fighter->count);
                        const RContact *row=&fighter->rows[index];
                        u8 contact[16]={0};
                        wr16((u64)contact+2,row->attack);
                        assert(roster_network_hit(1-side,actor,opponent,(u64)contact,1)==row->power+row->power/2);
                        assert(!roster_network_hit(1-side,actor,opponent,(u64)contact,1));
                    }
                    roster_step(side,actor,opponent,'.',fighter->until);
                }
                assert(fighter->bank==R_IDLE);
                start+=200;
            }
        }
        assert(roster_load(side,0));
    }
    reset_actors[0]=previous_host;
    reset_actors[1]=previous_guest;
}

static void test_roster_attack_after_dash(void){
    unsigned char actors[2][0x700]={{0}};
    u64 previous_host=reset_actors[0],previous_guest=reset_actors[1];
    reset_actors[0]=(uintptr_t)actors[0];
    reset_actors[1]=(uintptr_t)actors[1];
    const int fighters[]={MP_RIKU,MP_LARXENE};
    const struct { int reaches_target,key,bank,hit; } finishes[]={
        {0,'.',0,0},{1,'.',0,0},{0,'G',R_GUARD,0},{0,'V',R_DODGE,0},{0,'.',R_IDLE,1}
    };
    practice=0;
    network_roster=1;
    assert(roster_load(0,0) && roster_load(1,0));
    for(int side=0;side<2;side++){
        u64 actor=(uintptr_t)actors[side],opponent=(uintptr_t)actors[!side];
        roster_set(opponent+0x670,330);
        for(unsigned i=0;i<sizeof fighters/sizeof *fighters;i++){
            for(unsigned j=0;j<sizeof finishes/sizeof *finishes;j++){
                assert(roster_load(side,fighters[i]));
                RFighter *fighter=&roster[side];
                roster_set(actor+0x670,0);
                roster_step(side,actor,opponent,'H',3800);
                u64 dash_end=fighter->dash_until;
                assert(fighter->bank==R_RUN && dash_end>3802 && fighter->move_x>0);
                roster_step(side,actor,opponent,'F',3801);
                assert(fighter->queued_attack && fighter->bank==R_RUN &&
                       fighter->dash_until==dash_end && fighter->move_x>0);
                if(finishes[j].reaches_target){
                    roster_set(actor+0x670,220);
                    dash_end=3802;
                }
                int defense=finishes[j].key;
                if(defense!='.') dash_end=3802;
                if(finishes[j].hit){
                    roster_step(side,actor,opponent,'.',3802);
                    assert(fighter->queued_attack && fighter->bank==R_RUN);
                    unsigned previous_hits=roster_guest_hits;
                    int damage=roster_network_hit(side,opponent,actor,0,4);
                    assert(damage==4 && !fighter->queued_attack && !fighter->dash_until);
                    assert(roster_guest_hits==previous_hits+(unsigned)side);
                    dash_end=fighter->hurt_until;
                }
                roster_step(side,actor,opponent,defense,dash_end);
                assert(fighter->bank==finishes[j].bank && fighter->reversing==(defense=='V'));
                assert(fighter->dash_until<=dash_end);
                assert(fighter->start==dash_end && !fighter->queued_attack);
                roster_step(side,actor,opponent,'.',fighter->until);
                assert(fighter->bank==R_IDLE);
            }
        }
        assert(roster_load(side,0));
    }
    reset_actors[0]=previous_host;
    reset_actors[1]=previous_guest;
}

static void test_larxene_sparring(void){
    unsigned char actors[2][0x700]={{0}};
    u64 host=(uintptr_t)actors[0],cpu=(uintptr_t)actors[1];
    u64 previous_host=reset_actors[0],previous_cpu=reset_actors[1];
    reset_actors[0]=host;reset_actors[1]=cpu;
    practice=1;
    network_roster=0;
    assert(roster_load(0,0) && roster_load(1,MP_LARXENE));
    roster_set(host+0x670,150);
    roster_step(1,cpu,host,roster_spar_input(3,cpu,host,2300),2300);
    assert(roster[1].bank==0);
    assert(roster_spar_input(3,cpu,host,2319)=='.'); /* Wait for contact before choosing a follow-up. */
    roster_step(1,cpu,host,roster_spar_input(3,cpu,host,2320),2320);
    wr16((uintptr_t)attacks[0]+2,1561);
    assert(!roster_damage(1,(uintptr_t)attacks[0]));
    wr16((uintptr_t)attacks[0]+2,1847);
    assert(roster_damage(1,(uintptr_t)attacks[0])==4);
    assert(roster_spar_input(1,cpu,host,2321)=='.');
    roster_step(1,cpu,host,roster_spar_input(3,cpu,host,2321),2321);
    assert(roster[1].bank==1 && roster[1].dagger_followup);

    roster_step(1,cpu,host,roster_spar_input(3,cpu,host,2347),2347);
    wr16((uintptr_t)attacks[0]+2,1848);
    assert(roster_damage(1,(uintptr_t)attacks[0])==4);
    roster_step(1,cpu,host,roster_spar_input(3,cpu,host,2348),2348);
    assert(roster[1].bank==2 && roster[1].dagger_followup);
    wr16((uintptr_t)attacks[0]+2,1920);
    assert(roster_damage(1,(uintptr_t)attacks[0])==4);
    assert(!roster_damage(1,(uintptr_t)attacks[0]));

    assert(roster_load(1,MP_LARXENE));
    wr32(host+0x184,604);
    roster_set(host+0x19c,13);
    int input=roster_spar_input(3,cpu,host,2400);
    assert(input=='G');
    roster_step(1,cpu,host,input,2400);
    assert(roster_blocks(&roster[1]));
    roster_set(host+0x670,500);
    assert(roster_spar_input(3,cpu,host,2401)!='F');
    roster_set(host+0x670,150);
    input=roster_spar_input(3,cpu,host,2401);
    assert(input=='F');
    roster_step(1,cpu,host,input,2401);
    assert(roster[1].bank==0);

    assert(roster_load(1,MP_LARXENE));
    wr32(host+0x184,0);
    roster_set(host+0x670,100);
    roster_set(host+0x674,-75);
    assert(roster_spar_input(3,cpu,host,2500)!='J');
    assert(roster_load(1,0));
    reset_actors[0]=previous_host;reset_actors[1]=previous_cpu;
}

static void test_sparring_reversal_recovery(void){
    unsigned char actors[2][0x700]={{0}};
    u64 host=(uintptr_t)actors[0],cpu=(uintptr_t)actors[1];
    const int fighters[]={MP_RIKU,MP_LARXENE};
    practice=1;
    network_roster=0;
    assert(roster_load(0,0));
    wr32(host+0x184,604);
    roster_set(host+0x19c,13);
    for(unsigned i=0;i<sizeof fighters/sizeof *fighters;i++){
        assert(roster_load(1,fighters[i]));
        roster_set(host+0x670,150);
        roster_set(cpu+0x670,0);
        roster_step(1,cpu,host,'V',2600);
        assert(roster[1].reversing && roster[1].bank==R_DODGE);
        assert(roster[1].until==2612 && roster[1].next_reversal==2624 && !roster[1].next_dash);
        assert(roster_spar_input(3,cpu,host,2611)=='.');
        assert(roster_spar_input(3,cpu,host,2612)=='F');
        assert(roster_spar_input(3,cpu,host,2623)=='F');
        roster_set(host+0x670,500);
        int input=roster_spar_input(3,cpu,host,2623);
        assert(input=='D');
        roster_step(1,cpu,host,input,2623);
        assert(roster[1].bank==R_RUN && roster[1].move_x==12.f);
        assert(roster_spar_input(3,cpu,host,2624)=='H');
        roster_set(host+0x670,150);
        assert(roster_spar_input(3,cpu,host,2624)=='G');
    }
    assert(roster_load(1,0));
}

static void test_sparring_whiff_recovery(void){
    unsigned char actors[2][0x700]={{0}};
    u64 host=(uintptr_t)actors[0],cpu=(uintptr_t)actors[1];
    const int fighters[]={MP_RIKU,MP_LARXENE};
    const unsigned last_active[]={18,42};
    const unsigned recovery[]={120,72,45};
    practice=1;
    network_roster=0;
    assert(roster_load(0,0));
    roster_set(host+0x670,100);
    for(unsigned i=0;i<sizeof fighters/sizeof *fighters;i++){
        for(int level=1;level<=3;level++){
            assert(roster_load(1,fighters[i]));
            const u64 start=2800;
            roster_step(1,cpu,host,roster_spar_input(level,cpu,host,start),start);
            RFighter *f=&roster[1];
            assert(f->bank==0 && !f->hit);
            u64 ready=start+last_active[i]+recovery[level-1];
            assert(f->until<ready);
            for(u64 frame=start+1;frame<ready;frame++){
                int key=roster_spar_input(level,cpu,host,frame);
                assert(key=='.');
                roster_step(1,cpu,host,key,frame);
            }
            assert(f->bank==R_IDLE && !f->hit);
            assert(roster_spar_input(level,cpu,host,ready)=='F');
            if(f->shared_riku){
                roster_set(host+0x674,-75);
                assert(roster_spar_input(level,cpu,host,ready-1)=='.');
                assert(roster_spar_input(level,cpu,host,ready)=='J');
                roster_set(host+0x674,0);
            }
            roster_set(host+0x670,500);
            assert(roster_spar_input(level,cpu,host,ready-1)==(level==3?'H':'D'));
            roster_set(host+0x670,100);
            roster_step(1,cpu,host,'F',ready);
            f->hit=1;
            f->contact_frame=ready+10;
            f->actor=0;
            assert(roster_spar_input(level,cpu,host,ready+11)=='.');
            roster_step(1,cpu,host,'.',ready+11);
            assert(roster_spar_input(level,cpu,host,ready+12)=='F');
        }
    }
    assert(roster_load(1,0));
}

static void test_advanced_sparring(void){
    unsigned char actors[2][0x700]={{0}};
    u64 host=(uintptr_t)actors[0],cpu=(uintptr_t)actors[1];
    assert(roster_load(0,2));
    const int fighters[]={MP_RIKU,MP_LARXENE};
    for(unsigned i=0;i<sizeof fighters/sizeof *fighters;i++){
        assert(roster_load(1,fighters[i]));
        roster_set(host+0x670,220);
        wr32(host+0x184,620);
        roster_set(host+0x19c,21);
        assert(roster_spar_input(PRACTICE_HARD,cpu,host,1000)=='D');
        assert(roster_spar_input(PRACTICE_EXPERT,cpu,host,1000)=='G');
        assert(roster_spar_input(PRACTICE_EXPERT,cpu,host,1025)=='D');
        assert(roster_spar_input(PRACTICE_EXPERT,cpu,host,1026)=='V');

        RFighter *f=&roster[1];
        f->contact_frame=1100;
        roster_set(host+0x670,135);
        roster_set(host+0x19c,30);
        assert(!practice_player_recovery(host));
        assert(roster_spar_input(PRACTICE_MASTER,cpu,host,1130)=='.');
        roster_set(host+0x19c,31);
        assert(practice_player_recovery(host));
        assert(roster_spar_input(PRACTICE_EXPERT,cpu,host,1131)=='.');
        assert(roster_spar_input(PRACTICE_MASTER,cpu,host,1131)=='F');
        assert(roster_spar_input(PRACTICE_MASTER,cpu,host,1132)=='.');
        roster_set(host+0x19c,43);
        assert(!practice_player_recovery(host));
    }
    assert(roster_load(1,0));
    const int recovery_cues[][3]={{2,604,50},{MP_KAIRI,612,57},{1,612,47},{MP_SORA,776,124}};
    for(unsigned i=0;i<sizeof recovery_cues/sizeof *recovery_cues;i++){
        assert(roster_load(0,recovery_cues[i][0]));
        wr32(host+0x184,recovery_cues[i][1]);
        wr64(host+0x160,recovery_cues[i][0]==MP_KAIRI?0x4321:0x1234);
        wr64(host+0x158,0x5678);
        int end=recovery_cues[i][2];
        for(int phase=end;phase<=end+13;phase++){
            roster_set(host+0x19c,phase);
            assert(practice_player_recovery(host)==(phase>end && phase<=end+12));
        }
    }
    puts("Expert alternated defenses at native range. Master took the Axel recovery opening.");
}

static void test_missed_defense_punish(void){
    unsigned char actors[2][0x700]={{0}};
    u64 host=(uintptr_t)actors[0],cpu=(uintptr_t)actors[1];
    assert(roster_load(0,0));
    assert(roster_load(1,MP_LARXENE));
    roster[1].contact_frame=3000;
    roster_set(host+0x670,120);
    practice_defense_sample(host,'G',ARENA_GUARD_FRAMES);
    for(unsigned tick=1;tick<ARENA_GUARD_REARM;tick++){
        practice_defense_sample(host,0,tick<ARENA_GUARD_FRAMES);
        assert(practice_player_recovery(host)==(tick>=ARENA_GUARD_FRAMES));
        assert(!practice_player_recovery(cpu));
        if(tick==ARENA_GUARD_FRAMES){
            assert(roster_spar_input(PRACTICE_EXPERT,cpu,host,3000+tick)=='.');
            assert(roster_spar_input(PRACTICE_MASTER,cpu,host,3000+tick)=='F');
        }
    }
    practice_defense_sample(host,0,0);
    assert(!practice_player_recovery(host));
    wr32(host+0x184,604);
    roster_set(host+0x19c,24);
    assert(practice_player_recovery(host));
    practice_defense_sample(host,'V',ARENA_REVERSAL_FRAMES);
    for(unsigned tick=1;tick<ARENA_REVERSAL_FRAMES;tick++){
        practice_defense_sample(host,0,1);
        assert(!practice_player_recovery(host));
    }
    practice_defense_sample(host,0,0);
    assert(practice_player_recovery(host));
    wr32(host+0x184,0);
    practice_defense_sample(host,'G',ARENA_RIKU_GUARD_FRAMES);
    practice_defense_clear();
    for(unsigned tick=1;tick<ARENA_GUARD_REARM;tick++){
        practice_defense_sample(host,0,tick<ARENA_RIKU_GUARD_FRAMES);
        assert(!practice_player_recovery(host));
    }
    practice_defense_sample(host,'V',ARENA_REVERSAL_FRAMES);
    practice_defense_sample(host,0,0);
    assert(!practice_player_recovery(host));
    assert(roster_load(1,0));
    puts("Master punished missing Guard and Reversal only after the active window, and ignored canceled defenses.");
}

static void test_scripted_practice_counters(void){
    unsigned char actors[2][0x700]={{0}};
    u64 host=(uintptr_t)actors[0],cpu=(uintptr_t)actors[1];
    u64 previous_host=reset_actors[0],previous_cpu=reset_actors[1];
    reset_actors[0]=host; reset_actors[1]=cpu;
    assert(roster_load(0,0));
    const int fighters[]={MP_RIKU,MP_LARXENE};
    for(unsigned i=0;i<sizeof fighters/sizeof *fighters;i++){
        assert(roster_load(1,fighters[i]));
        RFighter *f=&roster[1];
        roster_set(host+0x670,150);
        roster_step(1,cpu,host,'V',3000);
        f->step_frame=3004;
        roster_note_spar_counter(f,'V');
        f->step_frame=3006;
        roster_note_spar_counter(f,'V');
        assert(f->spar_counter_until==3004+PRACTICE_COUNTER_WINDOW);
        assert(roster_spar_input(PRACTICE_MASTER,cpu,host,3011)=='.');
        assert(roster_spar_input(PRACTICE_MASTER,cpu,host,3012)=='D');
        roster_set(host+0x670,135);
        assert(roster_spar_input(PRACTICE_MASTER,cpu,host,3013)=='U');
        roster_step(1,cpu,host,'U',3013);
        assert(f->bank==3 && f->start==3013 && !f->spar_counter);

        assert(roster_load(1,fighters[i]));
        roster_step(1,cpu,host,'G',4000);
        f->step_frame=4003;
        assert(roster_blocks(f));
        roster_note_spar_counter(f,'G');
        wr32(host+0x184,604);
        roster_set(host+0x19c,13);
        assert(roster_spar_input(PRACTICE_MASTER,cpu,host,4024)=='G');
        assert(f->spar_counter=='G');
        assert(roster_spar_input(PRACTICE_EXPERT,cpu,host,4025)=='F');
        roster_step(1,cpu,host,'F',4025);
        assert(!f->spar_counter);
        f->spar_counter='G';
        roster_hurt(f);
        assert(!f->spar_counter);
        roster_set(host+0x19c,0);
    }
    assert(roster_load(1,0));
    reset_actors[0]=previous_host; reset_actors[1]=previous_cpu;
    puts("Scripted counters closed distance, waited for Reversal travel, and let Master defend a new windup.");
}

int main(void){
    test_guest_keyboard_taps();
    test_guest_resume_buttons();
    test_roster_resume_buttons();
    test_roster_held_square_followups();
    unsigned char player[0x700]={0},opponent[0x700]={0};
    uintptr_t a=(uintptr_t)player,b=(uintptr_t)opponent;
    float delta[3]={0,7,0};
    int square=0,face_held=0;
    XINPUT_GAMEPAD keyboard={.sThumbLX=16000};
    arena_keyboard(&keyboard);
    assert(practice_key(keyboard,&square,&face_held)=='D');
    keys['W']=-1;
    arena_keyboard(&keyboard);
    assert(practice_key(keyboard,&square,&face_held)=='W');
    keys[VK_RETURN]=keys[VK_LCONTROL]=-1;
    arena_keyboard(&keyboard);
    assert(practice_key(keyboard,&square,&face_held)=='H');
    assert(practice_key(keyboard,&square,&face_held)=='W');
    memset(keys,0,sizeof keys);
    keyboard=(XINPUT_GAMEPAD){0};
    keys[VK_RSHIFT]=keys[VK_RCONTROL]=-1;
    arena_keyboard(&keyboard);
    assert(practice_key(keyboard,&square,&face_held)=='V');
    const int basic_keys[]={VK_RETURN,VK_SPACE,VK_RSHIFT,'Q'};
    for(unsigned i=0;i<sizeof basic_keys/sizeof *basic_keys;i++){
        memset(keys,0,sizeof keys);
        keys[basic_keys[i]]=-1;
        keyboard=(XINPUT_GAMEPAD){0};
        square=face_held=0;
        arena_keyboard(&keyboard);
        assert(practice_key(keyboard,&square,&face_held)=="FJGT"[i]);
    }
    keys['R']=keys[VK_RCONTROL]=-1;
    arena_keyboard(&keyboard);
    assert((keyboard.wButtons&0x80) && practice_key(keyboard,&square,&face_held)=='L');
    square=0;
    XINPUT_GAMEPAD pad={.wButtons=0x4000};
    assert(practice_key(pad,&square,&face_held)=='G');
    pad.bRightTrigger=255;
    assert(practice_key(pad,&square,&face_held)=='.');
    pad.wButtons=0;
    assert(practice_key(pad,&square,&face_held)=='.');
    pad.wButtons=0x4000;
    assert(practice_key(pad,&square,&face_held)=='V');
    assert(practice_key(pad,&square,&face_held)=='.');
    pad.wButtons=0x2000;
    pad.bRightTrigger=0;
    assert(practice_key(pad,&square,&face_held)=='F');
    pad.wButtons|=0x4000;
    assert(practice_key(pad,&square,&face_held)=='G');
    pad.wButtons=0x2000;
    pad.bRightTrigger=255;
    assert(practice_key(pad,&square,&face_held)=='.');
    pad.wButtons|=0x4000;
    assert(practice_key(pad,&square,&face_held)=='V');
    pad.wButtons=0x2000;
    assert(practice_key(pad,&square,&face_held)=='.');
    pad.wButtons=0;
    assert(practice_key(pad,&square,&face_held)=='.');
    pad.wButtons=0x2000;
    assert(practice_key(pad,&square,&face_held)=='U');
    assert(practice_key(pad,&square,&face_held)=='.');
    pad.wButtons=0;
    practice_key(pad,&square,&face_held);
    pad.wButtons=0x6000;
    pad.bRightTrigger=0;
    assert(practice_key(pad,&square,&face_held)=='G'); /* A simultaneous defense wins. */
    pad.wButtons=0x4000;
    assert(practice_key(pad,&square,&face_held)=='.');
    pad.wButtons=0x6100;
    assert(practice_key(pad,&square,&face_held)=='.'); /* L1 still owns shortcuts. */
    pad.wButtons=0x6000;
    assert(practice_key(pad,&square,&face_held)=='.');
    pad.wButtons=0x2000;
    assert(practice_key(pad,&square,&face_held)=='.');
    pad.wButtons=0;
    practice_key(pad,&square,&face_held);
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
    roster_step(0,a,b,'G',136);
    assert(roster[0].bank==R_GUARD);
    delta[0]=12; delta[2]=8;
    roster_step(0,a,b,'D',137);
    assert(practice_horizontal(a,(uintptr_t)delta));
    assert(delta[0]==0 && delta[1]==7 && delta[2]==0);
    roster_step(0,a,b,'.',143);
    assert(roster_blocks(&roster[0]) && roster_blocks(&roster[0]));
    roster_step(0,a,b,'.',144);
    assert(!roster_blocks(&roster[0]));
    roster_step(0,a,b,'G',151);
    assert(roster[0].bank==R_IDLE);
    roster_step(0,a,b,'D',152);
    assert(practice_horizontal(a,(uintptr_t)delta) && delta[0]==12);
    roster_step(0,a,b,'G',160);
    assert(roster_blocks(&roster[0]));
    roster_step(0,a,b,'.',161);
    assert(!roster_blocks(&roster[0]));
    for(int gap=150;gap<=520;gap+=370){
        roster_set(a+0x670,0);
        roster_set(b+0x670,gap);
        unsigned frame=200+gap;
        pad=(XINPUT_GAMEPAD){.wButtons=0x2000,.bLeftTrigger=255};
        int action=practice_key(pad,&square,&face_held);
        assert(action=='H');
        for(int tick=0;tick<=14;tick++){
            roster_step(0,a,b,action,frame+tick);
            assert(practice_horizontal(a,(uintptr_t)delta));
            assert(delta[0]>=0 && delta[0]<=45.00001f && delta[1]==7 && delta[2]==0);
            roster_set(a+0x670,roster_float(a+0x670)+delta[0]);
            action=practice_key(pad,&square,&face_held);
            assert(action=='.');
        }
        assert(roster_float(b+0x670)-roster_float(a+0x670)==110);
        pad.wButtons=0;
        practice_key(pad,&square,&face_held);
    }
    /* First three durations in Riku's shipped N_EX940_BTL profile. */
    roster[0].duration[0]=112;
    roster[0].duration[1]=64;
    roster[0].duration[2]=36;
    roster[0].combo=0;
    pad=(XINPUT_GAMEPAD){0};
    for(unsigned frame=800;frame<=1012;frame++){
        pad.wButtons=(frame==800 || frame==804 || (frame>=915 && frame<=990))?0x2000:0;
        roster_step(0,a,b,practice_key(pad,&square,&face_held),frame);
        assert(roster[0].bank==(frame<912?0:frame<976?1:frame<1012?2:R_IDLE));
    }
    roster_step(0,a,b,'F',1013);
    roster_step(0,a,b,'F',1014);
    roster_step(0,a,b,'G',1015);
    roster_step(0,a,b,'.',1125);
    assert(roster[0].bank==R_IDLE);
    reset_actors[0]=a;reset_actors[1]=b;
    assert(roster_load(0,15) && roster[0].shared_riku);
    roster_set(b+0x670,roster_float(a+0x670)+150);
    for(unsigned frame=1200;frame<=1270;frame++){
        int key=(frame==1200 || frame==1209 || frame==1222)?'F':'.';
        roster_step(0,a,b,key,frame);
        assert(roster[0].bank==(frame<1211?0:frame<1226?1:frame<1270?2:R_IDLE));
        if(frame==1200){
            assert(practice_horizontal(a,(uintptr_t)delta));
            assert(delta[0]==9 && delta[2]==0);
        }
        if(frame==1208){
            assert(practice_horizontal(a,(uintptr_t)delta) && delta[0]==0 && delta[2]==0);
        }
        if(frame==1210 || frame==1225){
            wr16((uintptr_t)attacks[0]+2,128);
            assert(roster_damage(0,(uintptr_t)attacks[0])==(frame==1210?4:5));
        }
    }
    roster_set(b+0x670,roster_float(a+0x670)+520);
    roster_step(0,a,b,'F',1280);
    assert(practice_horizontal(a,(uintptr_t)delta) && delta[0]==0 && delta[2]==0);
    roster_step(0,a,b,'F',1288);
    roster_step(0,a,b,'.',1310);
    assert(roster[0].bank==0 && roster[0].start==1310);
    float floor=roster_float(a+0x674);
    roster_step(0,a,b,'J',1400);
    roster_step(0,a,b,'F',1408);
    assert(roster[0].bank==R_AIR && roster[0].until==1440 && roster_float(a+0x674)<floor);
    wr16((uintptr_t)attacks[0]+2,1561);
    assert(roster_damage(0,(uintptr_t)attacks[0])==6);
    assert(roster_damage(0,(uintptr_t)attacks[0])==0);
    for(unsigned frame=1409;frame<=1440;frame++) roster_step(0,a,b,'.',frame);
    assert(roster[0].bank==R_IDLE && roster_float(a+0x674)==floor);
    roster_step(0,a,b,'F',1441);
    assert(roster[0].bank==0);
    assert(roster_load(1,15) && roster[1].shared_riku);
    roster_set(b+0x670,roster_float(a+0x670)+100);
    for(unsigned tick=0;tick<43;tick++){
        unsigned frame=1450+tick;
        roster_step(1,b,a,roster_spar_input(2,b,a,frame),frame);
        if(tick==10 || tick==25){
            wr16((uintptr_t)attacks[0]+2,128);
            assert(roster_damage(1,(uintptr_t)attacks[0])==(tick==10?4:5));
        }
        if(tick==42){
            wr16((uintptr_t)attacks[0]+2,1563);
            assert(roster_damage(1,(uintptr_t)attacks[0])==7);
        }
        assert(roster[1].bank==(tick<=10?0:tick<=25?1:2));
    }
    assert(roster_load(1,15));
    roster_set(a+0x674,roster_float(b+0x674)-75);
    for(unsigned frame=1493;frame<1495;frame++)
        roster_step(1,b,a,roster_spar_input(2,b,a,frame),frame);
    assert(roster[1].bank==R_AIR);
    wr16((uintptr_t)attacks[0]+2,1561);
    assert(roster_damage(1,(uintptr_t)attacks[0])==6 && !roster_damage(1,(uintptr_t)attacks[0]));
    roster_set(a+0x674,floor);
    roster_set(b+0x674,roster[1].floor);
    assert(roster_load(1,15));
    roster_picks[0]=0;
    wr32(a+0x184,604);roster_set(a+0x19c,13);
    assert(roster_spar_input(3,b,a,1500)=='G');
    roster_step(1,b,a,'G',1500);
    assert(roster_spar_input(3,b,a,1516)=='V');
    roster_set(b+0x670,roster_float(a+0x670)+500);
    assert(roster_spar_input(3,b,a,1516)=='H');
    roster_set(b+0x670,roster_float(a+0x670)+100);
    for(int side=0;side<2;side++){
        u64 actor=side?b:a, target=side?a:b;
        assert(roster_load(side,15));
        roster_step(side,actor,target,'G',1520);
        roster_step(side,actor,target,'.',1532);
        assert(!roster_blocks(&roster[side]));
        roster_step(side,actor,target,'G',1544);
        roster_step(side,actor,target,'.',1555);
        assert(roster_blocks(&roster[side]) && roster_blocks(&roster[side]));
        if(side){
            roster_set(b+0x670,roster_float(a+0x670)+500);
            assert(roster_spar_input(3,b,a,1556)!='F');
            roster_set(b+0x670,roster_float(a+0x670)+100);
        }
        if(side){
            assert(roster_load(0,0));
            wr32(a+0x184,604);roster_set(a+0x19c,13);
            assert(practice_player_windup(a));
        }
        int key=side?roster_spar_input(3,b,a,1556):'F';
        roster_step(side,actor,target,key,1556);
        assert(roster[side].bank==0 && !roster_blocks(&roster[side]));
    }
    assert(roster_load(1,0));
    for(int side=0;side<2;side++){
        u64 actor=side?b:a, target=side?a:b;
        assert(roster_load(side,15) && roster[side].shared_riku);
        roster_set(actor+0x670,0);roster_set(target+0x670,1200);
        for(unsigned frame=0;frame<=18;frame++){
            roster_step(side,actor,target,frame?'.':'H',1600+frame);
            assert(practice_horizontal(actor,(uintptr_t)delta));
            assert(fabsf(delta[0]-(frame<18?56.f:0.f))<0.0001f);
            roster_set(actor+0x670,roster_float(actor+0x670)+delta[0]);
        }
        assert(roster_float(target+0x670)-roster_float(actor+0x670)==192);
        roster_step(side,actor,target,'H',1641);
        assert(practice_horizontal(actor,(uintptr_t)delta) && delta[0]==0);
        roster_set(target+0x670,roster_float(actor+0x670)+150);
        roster_step(side,actor,target,'H',1642);
        assert(practice_horizontal(actor,(uintptr_t)delta) && fabsf(delta[0]-40.f)<0.0001f);
        roster_set(actor+0x670,roster_float(actor+0x670)+delta[0]);
        roster_step(side,actor,target,'.',1643);
        assert(practice_horizontal(actor,(uintptr_t)delta) && delta[0]==0);
        assert(roster_load(side,0));
    }
    practice=0;
    network_roster=1;
    for(int side=0;side<2;side++){
        u64 actor=side?b:a, target=side?a:b;
        assert(roster_load(side,MP_RIKU));
        roster_set(actor+0x670,0);roster_set(target+0x670,150);
        roster_step(side,actor,target,'F',1700);
        assert(practice_horizontal(actor,(uintptr_t)delta) && delta[0]==9);
        network_roster=0;
        assert(!practice_horizontal(actor,(uintptr_t)delta));
        network_roster=1;
        wr16((uintptr_t)attacks[0]+2,128);
        assert(roster_network_hit(1-side,target,target,(uintptr_t)attacks[0],30)==0);
        assert(roster_network_hit(1-side,actor,target,(uintptr_t)attacks[0],30)==4);
        assert(roster_network_hit(1-side,actor,target,(uintptr_t)attacks[0],30)==0);
        roster_step(side,actor,target,'.',1701);
        assert(roster[side].bank==0 && roster[side].hit);
        roster_step(side,actor,target,'G',1750);
        assert(roster_network_hit(side,target,actor,(uintptr_t)attacks[0],30)==0);
        roster_step(side,actor,target,'.',1766);
        assert(roster_network_hit(side,target,actor,(uintptr_t)attacks[0],30)==30);
        assert(roster[side].bank==-1 && roster[side].hurt_until==1782);
        assert(roster_load(side,0));
    }
    network_roster=0;
    practice=1;
    for(int side=0;side<2;side++){
        u64 actor=side?b:a, target=side?a:b;
        practice=0; network_roster=1;
        assert(roster_load(side,MP_LARXENE) && roster_load(1-side,0));
        roster_set(actor+0x670,0);roster_set(target+0x670,150);
        roster_step(side,actor,target,'F',2000);
        roster_step(side,actor,target,'F',2012);
        roster_step(side,actor,target,'.',2020);
        wr16((uintptr_t)attacks[0]+2,1847);
        assert(roster_network_hit(1-side,actor,target,(uintptr_t)attacks[0],30)==4);
        roster_step(side,actor,target,'.',2021);
        assert(roster[side].bank==1 && practice_horizontal(actor,(uintptr_t)delta) && delta[0]==16);
        roster_step(side,actor,target,'F',2047);
        wr16((uintptr_t)attacks[0]+2,1848);
        assert(roster_network_hit(1-side,actor,target,(uintptr_t)attacks[0],30)==4);
        roster_step(side,actor,target,'.',2048);
        assert(roster[side].bank==2 && roster[side].dagger_followup);
        wr16((uintptr_t)attacks[0]+2,1920);
        assert(roster_network_hit(1-side,actor,target,(uintptr_t)attacks[0],30)==4);
        assert(!roster_network_hit(1-side,actor,target,(uintptr_t)attacks[0],30));
        roster_step(side,actor,target,'G',2060);
        assert(roster[side].bank==R_GUARD && !roster_network_hit(side,target,actor,(uintptr_t)attacks[0],30));
        roster_step(side,actor,target,'F',2061);
        assert(roster[side].bank==0);
        roster_step(side,actor,target,'.',2121);
        assert(roster[side].bank==R_IDLE && !roster[side].dagger_followup);
    }
    test_guest_combo_resume();
    test_network_scripted_guard(a,b);
    test_scripted_guard_recoil(a,b);
    const int scripted_defenders[]={MP_RIKU,MP_LARXENE};
    for(int side=0;side<2;side++){
        u64 target=side?b:a, source=side?a:b;
        unsigned char spell[48]={0};
        assert(roster_load(1-side,0));
        for(size_t i=0;i<sizeof scripted_defenders/sizeof *scripted_defenders;i++){
            assert(roster_load(side,scripted_defenders[i]));
            roster_set(target+0x670,0);roster_set(source+0x670,300);
            roster_step(side,target,source,'G',2300);
            spell[4]=1;
            spell[5]=1;
            assert(roster_network_hit(side,source,target,(uintptr_t)spell,9)==0);
            assert(roster[side].blocked && roster[side].guard_until==2301);
            spell[4]=5;
            assert(roster_network_hit(side,source,target,(uintptr_t)spell,4)==4);
            assert(roster[side].hurt_until>2300 && !shadow_status(&roster[side].shadow,2300));
            roster_step(side,target,source,'G',2350);
            roster_set(source+0x670,240);
            assert(roster_network_hit(side,source,target,(uintptr_t)spell,4)==0);
            roster_step(side,target,source,'.',2400);
            roster_set(source+0x670,300);
            roster_step(side,target,source,'V',2401);
            assert(roster_network_hit(side,source,target,(uintptr_t)spell,4)==0);
            if(scripted_defenders[i]==MP_RIKU){
                assert(roster[side].shadow.last_reversal==2401);
                assert(shadow_status(&roster[side].shadow,2490)==SHADOW_READY);
                assert(!shadow_status(&roster[side].shadow,2491));
            }else assert(!shadow_status(&roster[side].shadow,2401));
        }
    }
    puts("Riku and Larxene Guard matched the standard spell and 240-unit contact rules in both seats.");
    test_roster_attack_after_defense();
    test_roster_attack_after_dash();
    test_larxene_sparring();
    test_sparring_whiff_recovery();
    test_sparring_reversal_recovery();
    test_advanced_sparring();
    test_missed_defense_punish();
    test_scripted_practice_counters();
    network_roster=0;
    practice=1;
    assert(roster_load(0,2));
    wr32(a+0x184,604);
    wr64(a+0x160,0x1234);
    for(int phase=8;phase<=33;phase++){
        roster_set(a+0x19c,phase);
        assert(practice_player_windup(a)==((phase>=9 && phase<14) || (phase>=27 && phase<32)));
    }
    roster_set(a+0x19c,28);
    wr32(a+0x184,612);
    assert(!practice_player_windup(a));
    assert(roster_load(0,1));
    wr32(a+0x184,604);
    assert(!practice_player_windup(a));
    assert(roster_load(0,2));
    wr64(a+0x160,0);
    assert(!practice_player_windup(a));
    roster_set(a+0x19c,9);
    assert(!practice_player_windup(a));
    roster_set(a+0x19c,13);
    assert(practice_player_windup(a));
    assert(roster_load(0,MP_KAIRI));
    wr64(a+0x160,0x4321);
    wr32(a+0x184,604);
    roster_set(a+0x19c,2);
    assert(practice_player_windup(a)); /* Reversal can still read the full windup. */
    assert(!practice_player_guard_ready(a));
    RFighter saved_cpu=roster[1];
    unsigned char saved_position[12];
    memcpy(saved_position,(const void *)(b+0x670),sizeof saved_position);
    roster[1]=(RFighter){.actor=b,.bank=-1};
    roster_set(b+0x670,roster_float(a+0x670)+115);
    roster_set(b+0x674,roster_float(a+0x674));
    roster_set(b+0x678,roster_float(a+0x678));
    assert(roster_spar_input(PRACTICE_HARD,b,a,1700)=='.');
    assert(roster_spar_input(PRACTICE_MASTER,b,a,1700)=='.');
    assert(!roster[1].spar_reactions && !roster[1].next_spar_defense);
    roster_set(a+0x19c,4);
    assert(!practice_player_guard_ready(a));
    roster_set(a+0x19c,5);
    assert(practice_player_guard_ready(a));
    assert(roster_spar_input(PRACTICE_MASTER,b,a,1703)=='G');
    roster[1].next_spar_defense=0;
    roster_set(a+0x19c,2);
    assert(roster_spar_input(PRACTICE_MASTER,b,a,1728)=='V');
    roster[1]=saved_cpu;
    memcpy((void *)(b+0x670),saved_position,sizeof saved_position);
    roster_set(a+0x19c,7);
    assert(!practice_player_windup(a));
    wr32(a+0x184,612);
    roster_set(a+0x19c,41);
    assert(practice_player_windup(a)); /* The second contact starts on frame 46. */
    roster_set(a+0x19c,46);
    assert(!practice_player_windup(a));
    const int combo_contacts[][2]={
        {608,20},{612,24},{616,39},{620,29},
        {724,12},{728,8},{732,12},{736,12}
    };
    for(unsigned i=0;i<sizeof combo_contacts/sizeof *combo_contacts;i++){
        wr32(a+0x184,combo_contacts[i][0]);
        int first=combo_contacts[i][1];
        for(int phase=first-6;phase<=first;phase++){
            roster_set(a+0x19c,phase);
            assert(practice_player_windup(a)==(phase>=first-5 && phase<first));
        }
    }
    /* Kairi and Xion both play these equipped attacks from the Friends weapon bank. */
    wr64(a+0x170,0x5679);
    for(int pick=0;pick<2;pick++){
        assert(roster_load(0,pick?1:MP_KAIRI));
        for(int slot=768;slot<=776;slot+=8){
            wr32(a+0x184,slot);
            for(int tick=0;tick<=102;tick++){
                float t=(float)tick+0.5f;
                roster_set(a+0x19c,t);
                int cue=slot==768 ? t>=9 && t<14 :
                    (t>=13 && t<18) || (t>=45 && t<50) || (t>=76 && t<81);
                int last=slot==768?55:89;
                assert(practice_player_windup(a)==cue);
                assert(practice_player_recovery(a)==(t>last && t<=last+12));
            }
        }
    }
    wr64(a+0x170,0);
    roster_set(a+0x19c,13);
    assert(!practice_player_windup(a));
    wr64(a+0x160,0);
    assert(roster_load(0,1));
    u64 saved_bank=rd64(a+0x158);
    wr64(a+0x158,0x5678);
    const int xion_windups[][3]={
        {604,10,15},{608,15,20},{612,15,20},{612,33,38},{616,18,23},{620,5,10},
        {724,7,12},{728,3,8},{732,7,12},{736,7,12}
    };
    for(unsigned i=0;i<sizeof xion_windups/sizeof *xion_windups;i++){
        wr32(a+0x184,xion_windups[i][0]);
        int begin=xion_windups[i][1],end=xion_windups[i][2];
        for(int phase=begin-1;phase<=end;phase++){
            roster_set(a+0x19c,phase);
            assert(practice_player_windup(a)==(phase>=begin && phase<end));
        }
    }
    wr64(a+0x158,saved_bank);
    const int windups[][4]={
        {MP_KAIRI,612,20,26},{MP_KAIRI,620,25,31},{1,612,13,19},{1,620,6,10},{0,620,21,27},{2,620,21,27},
        {MP_SORA,620,18,23},{MP_SORA,724,9,14},{MP_SORA,728,7,12},{MP_SORA,732,11,16},{MP_SORA,736,11,16},
        {MP_SORA,776,5,10},{MP_SORA,776,23,28},{MP_SORA,776,47,52},{MP_SORA,776,75,80}
    };
    for(size_t i=0;i<sizeof windups/sizeof *windups;i++){
        assert(roster_load(0,windups[i][0]));
        wr32(a+0x184,windups[i][1]);
        for(int phase=windups[i][2]-1;phase<=windups[i][3];phase++){
            roster_set(a+0x19c,phase);
            assert(practice_player_windup(a)==(phase>=windups[i][2] && phase<windups[i][3]));
        }
    }
    assert(roster_load(0,MP_SORA));
    wr32(a+0x184,776);
    roster_set(a+0x19c,105.5f);
    assert(!practice_player_windup(a));
    assert(roster_load(0,MP_LARXENE));
    roster_set(b+0x670,roster_float(a+0x670)+150);
    roster_step(0,a,b,'F',1500);
    wr32(a+0x184,1024);
    roster_set(a+0x19c,14);
    assert(!practice_player_windup(a));
    roster_set(a+0x19c,15);
    assert(practice_player_windup(a));
    roster_set(a+0x19c,20);
    assert(!practice_player_windup(a));
    RFighter saved_larxene=roster[0];
    roster[0].count=2;
    roster[0].rows[0]=(RContact){.begin=36,.end=44};
    roster[0].rows[1]=(RContact){.begin=22,.end=34};
    roster_set(a+0x19c,34);
    assert(!practice_player_windup(a));
    roster_set(a+0x19c,35);
    assert(practice_player_windup(a));
    roster[0]=saved_larxene;
    roster_step(0,a,b,'F',1512);
    roster_step(0,a,b,'.',1519);
    assert(roster[0].bank==0 && !practice_horizontal(a,(uintptr_t)delta));
    wr16((uintptr_t)attacks[0]+2,1847);
    assert(roster_damage(0,(uintptr_t)attacks[0])==4);
    roster_step(0,a,b,'.',1520);
    assert(roster[0].bank==1 && practice_horizontal(a,(uintptr_t)delta));
    assert(delta[0]==16 && delta[2]==0);
    roster_set(b+0x670,roster_float(a+0x670));
    roster_set(b+0x678,roster_float(a+0x678)+150);
    roster_step(0,a,b,'F',1548);
    assert(practice_horizontal(a,(uintptr_t)delta) && delta[0]==0 && delta[2]==16);
    wr16((uintptr_t)attacks[0]+2,1848);
    assert(roster_damage(0,(uintptr_t)attacks[0])==4);
    roster_step(0,a,b,'.',1549);
    assert(roster[0].bank==2 && roster[0].dagger_followup);
    wr16((uintptr_t)attacks[0]+2,1920);
    assert(roster_damage(0,(uintptr_t)attacks[0])==4 && !roster_damage(0,(uintptr_t)attacks[0]));
    roster_step(0,a,b,'G',1559);
    assert(roster[0].bank==R_GUARD && !roster[0].dagger_followup);
    roster_step(0,a,b,'G',1594);
    roster_step(0,a,b,'.',1599);
    assert(roster_blocks(&roster[0]) && roster_blocks(&roster[0]));
    roster_step(0,a,b,'F',1600);
    assert(roster[0].bank==0 && !roster_blocks(&roster[0]));
    roster_step(0,a,b,'F',1608);
    roster_step(0,a,b,'.',1659);
    assert(roster[0].bank==0);
    roster_step(0,a,b,'.',1660);
    assert(roster[0].bank==1 && !practice_horizontal(a,(uintptr_t)delta));

    roster_step(0,a,b,'F',1661);
    assert(roster[0].queued_attack);
    wr32((uintptr_t)attacks[0]+0xc,1);
    roster_hurt(&roster[0]);
    assert((rd32((uintptr_t)attacks[0]+8)&0x40) && !roster[0].queued_attack);
    assert(!practice_horizontal(a,(uintptr_t)delta) && !roster_damage(0,(uintptr_t)attacks[0]));
    original_motion=native_motion;
    assert(practice_motion(a+0x158,0,0,0)==77);
    /* the stock call passes two floats (xmm2, xmm3); the wrapper must hand them on */
    assert(practice_motion(a+0x158,6,1.5f,-2.25f)==77 && motion_seen[0]==a+0x158 && motion_seen[1]==6 &&
           motion_floats[0]==1.5f && motion_floats[1]==-2.25f);
    roster_step(0,a,b,'F',1676);
    assert(roster[0].bank==-1);
    wr32(a+0x184,10);
    roster_step(0,a,b,'F',1677);
    assert(roster[0].bank==-1);
    wr32(a+0x184,0);
    wr32(a+0x18c,0x40);
    roster_step(0,a,b,'F',1678);
    assert(roster[0].bank==-1);
    wr32(a+0x18c,0);
    roster_step(0,a,b,'.',1679);
    assert(roster[0].bank==R_IDLE && practice_motion(a+0x158,0,0,0)==1);
    gauntlet_stage=1;
    assert(practice_motion(a+0x158,0,0,0)==77 && !practice_horizontal(a,(uintptr_t)delta));
    solo_riku=1;
    assert(practice_motion(a+0x158,0,0,0)==1 && practice_horizontal(a,(uintptr_t)delta));
    RFighter before_counter=roster[0];
    assert(shadow_arm(&roster[0].shadow,1680,1679));
    roster_step(0,a,b,'F',1680);
    assert(roster[0].bank==5 && !roster[0].combo);
    roster[0].actor=0;
    roster_step(0,a,b,'F',1681);
    assert(roster[0].bank==0 && !shadow_status(&roster[0].shadow,1681));
    roster[0]=before_counter;
    int previous_pick=roster_picks[1],shared=roster[1].shared_riku;
    roster_picks[1]=19; roster[1].shared_riku=0;
    assert(!roster_profile_controlled(1));
    gauntlet_stage=3;
    assert(roster_profile_controlled(1));
    roster_picks[1]=previous_pick; roster[1].shared_riku=shared;
    solo_riku=gauntlet_stage=0;
    roster_step(0,a,b,'F',1680);
    assert(roster[0].bank==0);
    roster_step(0,a,b,'.',1740);
    assert(roster[0].bank==R_IDLE);
    roster_step(0,a,b,'F',1741);
    assert(roster[0].bank==0);
    roster_step(0,a,b,'G',1801);
    assert(roster[0].bank==R_GUARD);
    roster_step(0,a,b,'F',1816);
    assert(roster[0].bank==0);
    roster_step(0,a,b,'V',1900);
    assert(roster[0].reversing && roster[0].bank==R_DODGE);
    roster_step(0,a,b,'G',1912);
    assert(!roster_blocks(&roster[0]));
    roster_step(0,a,b,'G',1923);
    assert(!roster_blocks(&roster[0]));
    roster_step(0,a,b,'G',1924);
    assert(roster_blocks(&roster[0]));
    roster_set(a+0x670,0);
    roster_set(b+0x670,330);
    roster_set(a+0x674,0);
    roster_set(b+0x674,0);
    roster_set(a+0x678,0);
    roster_set(b+0x678,0);
    roster_step(0,a,b,'V',2000);
    assert(roster[0].reversing);
    roster_step(0,a,b,'H',2012);
    assert(!roster[0].dash_until);
    roster_step(0,a,b,'H',2023);
    assert(!roster[0].dash_until);
    roster_step(0,a,b,'H',2024);
    assert(roster[0].dash_until>2024);
    for(unsigned i=0;i<5;i++){
        wr32((uintptr_t)attacks[i]+0xc,i+1);
        wr32((uintptr_t)attacks[i]+8,0x100);
    }
    unsigned char sheets[2][0x278]={0};
    for(int i=0;i<2;i++){
        uintptr_t sheet=(uintptr_t)sheets[i];
        wr64(reset_actors[i]+0x5c0,sheet);
        wr32(sheet+0x184,80+20*i);
        wr64(sheet+0x1bc,0x123456789abcdefULL);
    }
    wr64((uintptr_t)spell_vms[0]+0x60,a);
    wr64((uintptr_t)spell_vms[1]+0x60,(uintptr_t)&weapon_objects[2]);
    wr64((uintptr_t)spell_vms[2]+0x60,b);
    item_head=(u64)items[0];
    item_tail=(u64)items[4];
    for(unsigned i=0;i<5;i++){
        wr32((u64)items[i]+4,i==3?0:1);
        wr64((u64)items[i]+8,i==1?(u64)&weapon_objects[2]:i==2?b:a);
        wr32((u64)items[i]+0x18,i==4?0:12+i);
    }
    roster_set(a+0x674,12);
    roster_set(b+0x678,-75);
    roster_set(a+0x68c,0.5f);
    roster_set(b+0x68c,-0.75f);
    practice_toggle_reset_mark(a,b);
    assert(practice_reset_mark.saved);
    assert(practice_reset_mark.positions[0][0]==0 && practice_reset_mark.positions[1][0]==330);
    assert(practice_reset_mark.yaw[0]==0.5f && practice_reset_mark.yaw[1]==-0.75f);
    roster_set(a+0x670,180);
    roster_set(a+0x674,0);
    roster_set(b+0x670,490);
    roster_set(b+0x678,100);
    practice_place_attempt(a,b,1);
    assert(roster_float(a+0x670)==0 && roster_float(b+0x670)==330 && practice_dummy_anchor[0]==330);
    assert(roster_float(a+0x674)==12 && roster_float(b+0x678)==-75 && practice_dummy_anchor[1]==-75);
    capture_reset_facing=1;
    reset_combo_dummy(a,b);
    capture_reset_facing=0;
    assert(reset_facing[0]==0.5f && reset_facing[1]==-0.75f);
    assert(items_freed==0x15 && item_head==(u64)items[1] && item_tail==(u64)items[3]);
    assert(rd32(item_head+0x18)==14 && rd32(item_tail+0x18)==0);
    assert(mp_refills==2);
    for(int i=0;i<2;i++){
        assert(rd32((uintptr_t)sheets[i]+0x180)==(unsigned)(80+20*i));
        assert(!rd64((uintptr_t)sheets[i]+0x1bc));
    }
    practice_refill_mp((uintptr_t)sheets[0]);
    assert(mp_refills==2);
    wr32((uintptr_t)sheets[0]+0x1c0,1);
    practice_refill_mp((uintptr_t)sheets[0]);
    assert(mp_refills==3 && !rd64((uintptr_t)sheets[0]+0x1bc));
    assert(spells_cancelled==3 && spells[1][1]==5);
    assert(reset_steps[0]==4 && reset_steps[1]==4);
    assert(rd32((uintptr_t)attacks[0]+8)==0x140 && rd32((uintptr_t)attacks[1]+8)==0x140);
    assert(rd32((uintptr_t)attacks[2]+8)==0x140 && rd32((uintptr_t)attacks[3]+8)==0x140);
    assert(rd32((uintptr_t)attacks[4]+8)==0x100);
    practice_toggle_reset_mark(a,b);
    assert(!practice_reset_mark.saved && practice_dummy_anchor[0]==330 && roster_float(b+0x670)==330);
    arena_positions[1][0]=110;
    practice_place_attempt(a,b,0);
    assert(roster_float(b+0x670)==110 && practice_dummy_anchor[0]==110);
    arena_positions[0][1]=20;
    practice_place_attempt(a,b,1);
    assert(roster_float(b+0x670)==92 && practice_dummy_anchor[0]==92);
    assert(roster_float(b+0x674)==20 && arena_positions[1][1]==0);
    assert(arena_positions[1][0]==110);
    assert(practice_air_reset_fighter(0) && practice_air_reset_fighter(1) && practice_air_reset_fighter(2));
    assert(practice_air_reset_fighter(MP_LARXENE));
    assert(practice_air_reset_fighter(MP_RIKU) && practice_air_reset_fighter(MP_SORA) && practice_air_reset_fighter(MP_KAIRI));
    assert(!practice_air_reset_fighter(3) && !practice_air_reset_fighter(-1));
    roster[1].shared_riku=0;
    practice_launch_dummy(b,100);
    assert(launch_calls==1 && jump_motion==3);
    roster[1].shared_riku=1;
    practice_launch_dummy(b,101);
    assert(launch_calls==2 && jump_motion==1024+R_JUMP);
    assert(roster[1].actor==b && roster[1].bank==R_JUMP && roster[1].start==101);
    mp.level=0;
    roster_picks[0]=MP_RIKU;
    roster_picks[1]=MP_RIKU;
    roster[0].actor=0;
    roster[1].actor=0;
    practice_reset_mark.saved=1;
    capture_reset_facing=1;
    roster_step(0,a,b,'.',150);
    roster_step(1,b,a,'.',150);
    assert(roster[0].bank==R_IDLE && reset_facing[0]==0.5f);
    assert(roster[1].bank==R_IDLE && reset_facing[1]==-0.75f);
    roster_step(0,a,b,'W',151);
    assert(roster[0].bank==R_RUN && reset_facing[0]==0.f);
    roster_step(0,a,b,'.',152);
    assert(roster[0].bank==R_IDLE && reset_facing[0]>1.f);
    practice_reset_mark.saved=0;
    roster[0].actor=0;
    reset_facing[0]=0.5f;
    roster_step(0,a,b,'.',153);
    assert(reset_facing[0]>1.f);
    capture_reset_facing=0;
    wr32(b+0x18c,0x40);
    practice_toggle_reset_mark(a,b);
    assert(!practice_reset_mark.saved);
    mp_outcome=2;
    assert(!practice_horizontal(a,(uintptr_t)delta));
    puts("Practice roster crossed Station Plaza, stopped and evaded using KH2 movement deltas.");
}
