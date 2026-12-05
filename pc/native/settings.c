#include "tweaks_game.h"
#include "campaign.h"
#include "settings.h"
#include "guide.h"
#include "multiplayer.h"
#include "guest_dash.h"
#include "../../fl/runtime/arena_damage.h"
#include "../../fl/runtime/sora_combo.h"
#include <stdatomic.h>
#ifdef _WIN32
#include <stdlib.h>
#include <windows.h>
#include <bcrypt.h>
#include "controller.h"
#endif
static int pc_session;
int mp_pc_active(void){return pc_session;}
static int mp_direct,mp_departure,pc_arena,mp_joined,mp_local,mp_partner=-1,mp_room;
static int mp_outcome,mp_round,mp_life[2],mp_wins[2],mp_notice,mp_seen_field;
static unsigned long long mp_until;
static unsigned long long combat_tick,once_more_tick[2];
static unsigned long long guard_recoil_until[2];
static int guest_round_hp,guest_score_changed,host_next_round;
static unsigned guard_window,guard_rearm,reversal_window,reversal_rearm;
static struct {
    uintptr_t actor,dash_target;
    unsigned guard, guard_rearm, reversal, reversal_rearm, motion;
    unsigned dash_frames,dash_rearm;
    unsigned long long attack_buffer_until,attack_pulse_until;
    int circle_held,dash_circle,dash_pending;
    int square_held,square_mask;
    struct arena_reversal_path path;
} host_defense;

static void mp_reset_host_defense(void){
    memset(&host_defense,0,sizeof host_defense);
}

static inline char mp_host_defense_sample(unsigned buttons,unsigned trigger,int locked,int focused){
    if(host_defense.guard) --host_defense.guard;
    if(host_defense.guard_rearm) --host_defense.guard_rearm;
    if(host_defense.reversal) --host_defense.reversal;
    if(host_defense.reversal_rearm) --host_defense.reversal_rearm;
    int pressed=focused && (buttons&0x4000) && !host_defense.square_held;
    host_defense.square_held=!focused || (buttons&0x4000)!=0;
    if(!pressed || (buttons&0x100) || locked || host_defense.guard || host_defense.reversal) return 0;
    char action=arena_defense(buttons,trigger);
    if(action=='V'){
        if(host_defense.reversal_rearm) return 0;
        host_defense.reversal=ARENA_REVERSAL_FRAMES;
        host_defense.reversal_rearm=ARENA_REVERSAL_REARM;
    }else{
        if(host_defense.guard_rearm || host_defense.reversal_rearm) return 0;
        host_defense.guard=ARENA_GUARD_FRAMES;
        host_defense.guard_rearm=ARENA_GUARD_REARM;
    }
    return action;
}

int mp_guest_reversal(int press){
    if(press && !reversal_rearm && !guard_window){
        reversal_window=ARENA_REVERSAL_FRAMES;
        reversal_rearm=ARENA_REVERSAL_REARM;
    }
    return reversal_window;
}
int mp_guest_reversal_ready(void){return !reversal_rearm;}
void mp_guest_guard_tick(void){
    if(guard_window) --guard_window;
    if(guard_rearm) --guard_rearm;
    if(reversal_window) --reversal_window;
    if(reversal_rearm) --reversal_rearm;
}
int mp_guest_guard(int press){
    if(press && !guard_rearm && !reversal_rearm){
        guard_window=ARENA_GUARD_FRAMES;
        guard_rearm=ARENA_GUARD_REARM;
    }
    return guard_window!=0;
}
static unsigned long long round_paused_at;
static int practice,practice_reset,practice_dummy_pinned;
static struct {
    unsigned long long last_hit,last_air,until;
    uintptr_t actor;
    struct arena_reversal_path path;
    unsigned motion;
    int armed,reversing;
} dummy_defense;
static enum dummy_response dummy_mixed_next;
int mp_pc_guard_recoiling(int side){
    return pc_arena && !rmc_legacy_practice_damage() && !mp_joined && !mp_departure && mp_until && !mp_outcome &&
           combat_tick<guard_recoil_until[side];
}
static void mp_note_guard_recoil(int side){guard_recoil_until[side]=combat_tick+ARENA_GUARD_RECOIL;}
int rmc_practice_active(void){return practice;}
int rmc_legacy_practice_damage(void){return practice && mp.level<PRACTICE_EXPERT;}
int practice_dummy_released(void){return practice && !mp.level && !practice_dummy_pinned;}
static uintptr_t mp_slot,practice_player,practice_cpu;
static const float station_plaza_starts[2][3]={{-1500,-12,100},{-300,-12,100}};
enum { GAUNTLET_MAX_HP=20, SOLO_RIKU_HP=40, SOLO_ROXAS=19, GAUNTLET_HEAL=5, GAUNTLET_STAGES=3, GAUNTLET_PARTNER_HP=28 };
static const struct { int cpu,arena,hp; } gauntlet_fights[]={{3,0,24},{12,3,36},{13,0,36}};
static int gauntlet_stage,gauntlet_next,gauntlet_carry,gauntlet_partner_hp;
static uintptr_t gauntlet_partner_slot,gauntlet_partner;
static int gauntlet_warned,solo_riku;
static int solo_final(void){return solo_riku && gauntlet_stage==GAUNTLET_STAGES;}
static int gauntlet_max_hp(void){return solo_riku?SOLO_RIKU_HP:GAUNTLET_MAX_HP;}
static int gauntlet_enemy_hp(void){return solo_final()?40:gauntlet_fights[gauntlet_stage-1].hp;}
static int mp_stock_defense_active(uintptr_t actor){
    return actor && actor==host_defense.actor && pc_arena && !mp_joined && !mp_departure &&
           !mp_outcome && !round_paused_at && mp_until;
}
static uintptr_t mp_stock_defense_target(void){
    if(!practice) return rd64(data_at(0x2a239b0));
    return gauntlet_stage && !practice_cpu?gauntlet_partner:practice_cpu;
}

void mp_pc_sora_host_facing(uintptr_t actor,int attack_input);

/* Steam's XInput decoder records physical controls before applying its pad mapping. */
static u64 mp_stock_pad_filter(u64 buttons,int active){
    enum { RAW_LT=0x100, RAW_LB=0x400, RAW_CIRCLE=0x2000, RAW_SQUARE=0x8000 };
    if(!(buttons&RAW_SQUARE)) host_defense.square_mask=0;
    if(!active){
        host_defense.dash_frames=host_defense.dash_pending=0;
        host_defense.attack_buffer_until=host_defense.attack_pulse_until=0;
        host_defense.circle_held=(buttons&RAW_CIRCLE)!=0;
        if(!host_defense.circle_held) host_defense.dash_circle=0;
        return buttons;
    }
    if((buttons&RAW_SQUARE) && !(buttons&RAW_LB)) host_defense.square_mask=1;
    u64 filtered=host_defense.square_mask?buttons&~(u64)RAW_SQUARE:buttons;
    if(buttons&RAW_LB) host_defense.attack_buffer_until=host_defense.attack_pulse_until=0;
    if(mp_pc_guard_recoiling(0) && !(buttons&RAW_LB)){
        host_defense.attack_pulse_until=0;
        int attack=(buttons&RAW_CIRCLE)!=0;
        if(!attack) host_defense.dash_circle=0;
        else if(!host_defense.circle_held){
            host_defense.dash_circle=(buttons&(RAW_LT|RAW_SQUARE))==RAW_LT;
            if(!host_defense.dash_circle) host_defense.attack_buffer_until=combat_tick+60;
        }
        host_defense.circle_held=attack;
        host_defense.dash_pending=0;
        return filtered&~(u64)RAW_CIRCLE;
    }
    if(host_defense.attack_buffer_until && combat_tick>=host_defense.attack_buffer_until)
        host_defense.attack_buffer_until=0;
    if(host_defense.attack_buffer_until){
        uintptr_t actor=host_defense.actor;
        unsigned motion=actor?rd32(actor+0x184):0;
        int strike=(motion>=600 && motion<688) || motion==724 || motion==728 || motion==732 || motion==736;
        int hurt=actor && (((motion>=10 && motion<=19) || motion==42) && !(rd32(actor+0x18c)&4));
        if(!strike && !hurt && !host_defense.guard && !host_defense.reversal && !host_defense.dash_frames &&
           !(buttons&RAW_LT)){
            host_defense.attack_buffer_until=0;
            host_defense.attack_pulse_until=combat_tick+2;
        }
    }
    if(combat_tick<host_defense.attack_pulse_until) filtered|=RAW_CIRCLE;
    else host_defense.attack_pulse_until=0;
    if(!(buttons&RAW_CIRCLE)){
        host_defense.circle_held=host_defense.dash_circle=0;
        return filtered;
    }
    if(!host_defense.circle_held){
        host_defense.dash_circle=(buttons&(RAW_LT|RAW_LB|RAW_SQUARE))==RAW_LT;
        if(host_defense.dash_circle) host_defense.dash_pending=1;
        else{
            host_defense.dash_pending=0;
            if(!(buttons&RAW_LB)){
                host_defense.dash_frames=0;
                mp_pc_sora_host_facing(host_defense.actor,1);
            }
        }
        host_defense.circle_held=1;
    }
    return host_defense.dash_circle?filtered&~(u64)(RAW_CIRCLE|RAW_LT):filtered;
}

static Fn4 orig_stock_pad_decode;
static u64 stock_pad_decode(u64 source,u64 output,u64 mapping,u64 d){
    /* Keep other pads, other backends and menu reads on the original decoder path. */
    if((uintptr_t)__builtin_return_address(0)!=data_at(0x134faf) || source!=data_at(0x8bb2c0))
        return orig_stock_pad_decode(source,output,mapping,d);
    int active=mp_stock_defense_active(rd64(data_at(0x2a11100))) &&
        !rd8(data_at(0x9006b0)) && !rd32(data_at(0xb1d5ec)) && rd16(data_at(0x717008))==mp_places[mp.arena];
    u64 buttons=rd64(source);
#ifdef _WIN32
    int recoil_input=active && (host_defense.attack_buffer_until || host_defense.attack_pulse_until || mp_pc_guard_recoiling(0));
    if(recoil_input && !game_window_focused()){
        host_defense.attack_buffer_until=host_defense.attack_pulse_until=0;
        return orig_stock_pad_decode(source,output,mapping,d);
    }
#endif
    u64 filtered=mp_stock_pad_filter(buttons,active);
    if(filtered==buttons) return orig_stock_pad_decode(source,output,mapping,d);
    wr64(source,filtered);
    u64 result=orig_stock_pad_decode(source,output,mapping,d);
    wr64(source,buttons);
    return result;
}

static int mp_stock_dash_step(uintptr_t actor,uintptr_t target,float *x,float *z){
    float from[3],to[3];
    memcpy(from,(void *)(actor+0x670),sizeof from);
    memcpy(to,(void *)(target+0x670),sizeof to);
    return guest_dash_step(from,to,0,GUEST_DASH_STEP,x,z);
}

static inline int mp_stock_dash_begin(uintptr_t actor,uintptr_t target,int locked){
    int requested=host_defense.dash_pending;
    host_defense.dash_pending=0;
    if(!requested || !target || locked || host_defense.guard || host_defense.reversal_rearm || host_defense.dash_rearm) return 0;
    float x,z;
    if(!mp_stock_dash_step(actor,target,&x,&z)) return 0;
    host_defense.dash_frames=GUEST_DASH_FRAMES;
    host_defense.dash_rearm=GUEST_DASH_RECOVERY;
    host_defense.dash_target=target;
    return 1;
}

int mp_pc_defense_delta(uintptr_t actor,uintptr_t delta){
    if(!delta) return 0;
    if(practice && !mp.level && mp.dummy_response && mp_until && !mp_outcome && !mp_departure && actor && actor==practice_cpu &&
       actor==dummy_defense.actor && dummy_defense.reversing && combat_tick<dummy_defense.until){
        float position[3],x,z;
        memcpy(position,(void *)(actor+0x670),sizeof position);
        arena_reversal_delta(dummy_defense.path,position[0],position[2],
                            ARENA_REVERSAL_FRAMES+1-(unsigned)(dummy_defense.until-combat_tick),&x,&z);
        memcpy((void *)delta,&x,sizeof x);
        memcpy((void *)(delta+8),&z,sizeof z);
        return 1;
    }
    if(!mp_stock_defense_active(actor) || actor!=rd64(data_at(0x2a11100)) ||
       (!host_defense.guard && !host_defense.reversal && !host_defense.dash_frames)) return 0;
    float x=0,z=0;
    if(host_defense.reversal){
        float position[3];
        memcpy(position,(void *)(actor+0x670),sizeof position);
        arena_reversal_delta(host_defense.path,position[0],position[2],ARENA_REVERSAL_FRAMES+1-host_defense.reversal,&x,&z);
    }else if(host_defense.dash_frames){
        uintptr_t target=mp_stock_defense_target();
        if(!target || target!=host_defense.dash_target || !mp_stock_dash_step(actor,target,&x,&z)){
            host_defense.dash_frames=0;
            return 0;
        }
    }
    memcpy((void *)delta,&x,sizeof x);
    memcpy((void *)(delta+8),&z,sizeof z);
    return 1;
}
int rmc_player_weapon_allowed(void){return !pc_arena || (practice && !gauntlet_stage);}
int rmc_versus_axel_chakrams(void){return pc_arena && !practice && mp.fighter==2 && mp.axel_host_chakrams;}
static struct mp_settings pre_gauntlet;
static void gauntlet_start(int stage,int hp){
    mp_until=round_paused_at=0;
    mp_seen_field=mp_outcome=mp_notice=mp_round=0;
    gauntlet_stage=stage; gauntlet_carry=hp; gauntlet_warned=0;
    solo_riku=mp.screen==MP_SOLO;
    mp.fighter=solo_riku?MP_RIKU:mp.gauntlet_fighter;
    if(solo_riku) mp.riku_look[0]=mp.solo_look;
    gauntlet_partner_hp=!solo_riku && stage==GAUNTLET_STAGES?GAUNTLET_PARTNER_HP:0;
    practice=pc_session=pc_arena=mp_departure=1;
    mp.coop=mp_joined=mp.unlimited=mp.practice_time=0;
    mp.level=solo_final()?PRACTICE_EXPERT:2; mp.arena=gauntlet_fights[stage-1].arena;
    mp_partner=mp.cpu=solo_final()?SOLO_ROXAS:gauntlet_fights[stage-1].cpu;
}
static void gauntlet_seed(uintptr_t save){
    wr8(save+0x24ff,1);
    wr32(save+0x36e0,0);
    if(gauntlet_partner_hp) wr16(save+0x32a,0x7e);
}
static char practice_names[64];
#ifdef _WIN32
#include <math.h>
FILE *open_packed(const char *);
static int player_weapon_hit(uintptr_t player,uintptr_t attacker);
static int network_roster_active(void){
    return pc_arena && !practice && !mp_joined && !mp_departure && mp_until && !round_paused_at && !mp_outcome;
}
static unsigned practice_dummy_jump_frame,practice_reset_held;
#include "practice_roster.inc"
static struct roster_input network_host_input,practice_input;
#endif
static unsigned char mp_old_row[96],mp_old_blade_names[64];
static uintptr_t mp_blade_row;

static void mp_axel_guest_banks(uintptr_t actor_row,uintptr_t blade_row){
    memcpy(mp_old_blade_names,(void *)(blade_row+8),sizeof mp_old_blade_names);
    mp_blade_row=blade_row;
    snprintf((char *)(actor_row+40),32,"MP_AXEL_RTN.mset");
    snprintf((char *)(blade_row+8),32,"MP_AXEL_DISC");
    snprintf((char *)(blade_row+40),32,"MP_AXEL_DISC.mset");
}
static void mp_restore_blade_names(void){
    if(mp_blade_row && mp_blade_row==call4(0x3e0f10,0x872,0,0,0))
        memcpy((void *)(mp_blade_row+8),mp_old_blade_names,sizeof mp_old_blade_names);
    mp_blade_row=0;
}
static void mp_cleanup(void);
static int mp_load_network_fighter(int side,int fighter,int appearance){
    if(fighter==MP_RIKU && !mp_riku_look_ready(appearance)) return 0;
    if(fighter==MP_LARXENE && !mp_larxene_versus_ready()) return 0;
    if(fighter==MP_SORA && !mp_sora_versus_ready()) return 0;
#ifdef _WIN32
    return roster_load(side,fighter) && (fighter!=MP_RIKU || roster[side].shared_riku);
#else
    (void)side;
    return 1;
#endif
}
int mp_pc_arena(void){return pc_arena;}
int mp_pc_pick(void){
    if(mp_local==MP_RIKU) return RIKU_PICK+mp.riku_look[1];
    if(mp_local==MP_LARXENE) return LARXENE_PICK;
    if(mp_local==MP_SORA) return SORA_PICK;
    return mp_local==MP_KAIRI?KAIRI_PICK:'0'+mp_local;
}
int mp_pc_lobby_state(void){
    if(mp_partner<0) return 0;
    return mp_partner==MP_RIKU?RIKU_READY+mp.riku_look[1]:16+mp_partner;
}
int mp_pc_result(void){return mp_outcome;}
int mp_pc_room(void){return mp_room;}
void mp_pc_lobby(int pick){
    if(mp_partner>=0) return;
    if(pick>='0' && pick<='2') mp_partner=pick-'0';
    else if(pick==KAIRI_PICK && mp_kairi_versus_ready()) mp_partner=MP_KAIRI;
    else if(pick==LARXENE_PICK && mp_load_network_fighter(1,MP_LARXENE,0)) mp_partner=MP_LARXENE;
    else if(pick==SORA_PICK && mp_load_network_fighter(1,MP_SORA,0)) mp_partner=MP_SORA;
    else if(pick>=RIKU_PICK && pick<RIKU_PICK+RIKU_LOOKS && !mp.coop &&
            mp_load_network_fighter(1,MP_RIKU,pick-RIKU_PICK)){
        mp_partner=MP_RIKU;
        mp.riku_look[1]=pick-RIKU_PICK;
    }
}
static void mp_kairi_guest_bank(uintptr_t actor_row){
    snprintf((char *)(actor_row+8),32,"MP_KAIRI_RTN");
    snprintf((char *)(actor_row+40),32,"MP_KAIRI_RTN.mset");
}
static void mp_riku_bank(uintptr_t row,int side){
    snprintf((char *)(row+8),32,"%s",riku_looks[mp.riku_look[side]].body[side]);
    snprintf((char *)(row+40),32,"AR_RIKU_KIT.mset");
}
static void mp_boss_bank(uintptr_t row,int fighter,int side){
    snprintf((char *)(row+8),32,"%s_%s",side?"AG":"AR",mp_objects[fighter]);
    snprintf((char *)(row+40),32,"AR_%s.mset",mp_objects[fighter]);
}
static void mp_player_bank(uintptr_t row,int fighter,int shared){
    if(fighter==MP_SORA){
        snprintf((char *)(row+8),32,"AR_SORA");
        snprintf((char *)(row+40),32,"AR_SORA.mset");
    }else if(shared) mp_riku_bank(row,0);
    else mp_boss_bank(row,fighter,0);
}
static void mp_sora_guest_bank(uintptr_t row,uintptr_t player){
    wr8(row+7,rd8(player+7));
    mp_player_bank(row,MP_SORA,0);
}
int mp_pc_partner(void){return mp_partner;}
int mp_pc_sora_guest(void){return pc_arena && (mp_joined?mp_local:mp_partner)==MP_SORA;}
int mp_pc_kairi_guest(void){return pc_arena && !practice && (mp_joined?mp_local:mp_partner)==MP_KAIRI;}
int mp_pc_custom_guest(void){return pc_arena && (mp_partner==MP_RIKU || mp_partner==MP_LARXENE);}
static void mp_next_round(void){
    if(practice)practice_reset=1;
    else{
        host_next_round=1;
        uintptr_t host=rd64(data_at(0x2a11100)),guest=rd64(data_at(0x2a239b0));
        uintptr_t host_sheet=host?rd64(host+0x5c0):0;
        uintptr_t guest_sheet=guest && mp_pc_kairi_guest()?rd64(guest+0x5c0):0;
        if(host_sheet) call4(0x3c20c0,host_sheet,0,0,0);
        if(guest_sheet) call4(0x3c20c0,guest_sheet,0,0,0);
    }
#ifdef _WIN32
    if(!practice) for(int i=0;i<2;i++) roster[i].actor=roster[i].next_limit=roster[i].combo=0;
#endif
    if(practice || mp_round>=mp.rounds+1){mp_round=0;mp_wins[0]=mp_wins[1]=0;}
    mp_reset_host_defense();
    guard_window=guard_rearm=reversal_window=reversal_rearm=0;
    guest_round_hp=0;
    mp_outcome=mp_notice=0;mp_until=round_paused_at=0;
}
void mp_pc_round(unsigned long long now){
    if(!pc_arena || mp_joined || mp_outcome) return;
    mp_seen_field=1;
    if(!mp_until){
        host_next_round=0;
        mp_reset_host_defense();
#ifdef _WIN32
        network_host_input=(struct roster_input){0};
#endif
        guard_window=guard_rearm=reversal_window=reversal_rearm=0;
        memset(&dummy_defense,0,sizeof dummy_defense);
        dummy_mixed_next=DUMMY_PASSIVE;
        combat_tick=1;
        guard_recoil_until[0]=guard_recoil_until[1]=0;
        once_more_tick[0]=once_more_tick[1]=0;
        ++mp_round;
        if(gauntlet_stage){
            mp_until=now+1000ULL*GAUNTLET_SECONDS;
            mp_life[0]=gauntlet_carry;
            mp_life[1]=gauntlet_enemy_hp();
        }else if(practice){
            mp_until=mp.level && mp.practice_time ? now+1000ULL*mp_seconds[mp.practice_time-1] : ~0ULL;
            mp_life[0]=mp_life[1]=PRACTICE_HP;
            practice_dummy_pinned=!mp.level;
        }else{
            if(mp.arena==STATION_PLAZA){
                uintptr_t host=rd64(data_at(0x2a11100)),guest=rd64(data_at(0x2a239b0));
                if(host && guest && host!=guest){
                    memcpy((void *)(host+0x670),station_plaza_starts[0],sizeof station_plaza_starts[0]);
                    memcpy((void *)(guest+0x670),station_plaza_starts[1],sizeof station_plaza_starts[1]);
#ifdef _WIN32
                    roster_face(host,guest);
                    roster_face(guest,host);
#endif
                }
            }
            mp_until=now+1000ULL*mp_seconds[mp.time];
            mp_life[0]=mp_life[1]=mp_max_hp();
        }
    }
    if(gauntlet_stage){
        if(mp_life[0]<=0) mp_outcome=3;
        else if(!mp_life[1] && !gauntlet_partner_hp) mp_outcome=2;
        else if(now>=mp_until) mp_outcome=3;
        else if(!gauntlet_warned && mp_until-now<=10000){
            static u8 warning[32];
            menu_encode(warning,"10 seconds left!");
            gauntlet_warned=1;
            call4(0x17b710,(uintptr_t)warning,0,0,0);
        }
        return;
    }
    if(practice && !mp.level){
        if(mp_life[1]<=0) mp_life[1]=PRACTICE_HP;
        return;
    }
    if(mp_life[0]<=0 || mp_life[1]<=0 || now>=mp_until){
        mp_outcome=mp_life[0]==mp_life[1]?4:mp_life[0]>mp_life[1]?2:3;
        if(mp_outcome<4) ++mp_wins[mp_outcome-2];
    }
}
static int mp_once_more_active(int side,uintptr_t actor){
    unsigned long long last=once_more_tick[side];
    if(!last || last==combat_tick || !actor) return last!=0;
    unsigned motion=rd32(actor+0x184),flags=rd32(actor+0x18c);
    int airborne=(flags&0x40)!=0;
#ifdef _WIN32
    if(!airborne) airborne=(u8)call4(0x3ba9a0,actor,0,0,0)!=0;
#endif
    int hit_motion=side && ((motion>=10 && motion<=19) || (motion==180 && !reversal_window));
    int ready=((flags&4) && !hit_motion) || (!airborne && motion==214);
#ifdef _WIN32
    if(roster_profile_controlled(side) && roster[side].actor==actor){
        const RFighter *fighter=&roster[side];
        if(fighter->step_frame<fighter->hurt_until) return 1;
        ready=!airborne && !fighter->hurt_until &&
            (fighter->bank<0 || fighter->bank==R_IDLE || fighter->bank==R_RUN);
    }
#endif
    /* Airborne recovery keeps protection alive until landing or the fighter regains control. */
    if(ready || (!airborne && combat_tick-last>=150)){
        once_more_tick[side]=0;
        return 0;
    }
    if(airborne) once_more_tick[side]=combat_tick;
    return 1;
}
void mp_pc_combat_tick(uintptr_t host,uintptr_t guest){
    if(!pc_arena || rmc_legacy_practice_damage() || mp_joined || !mp_until || mp_outcome || round_paused_at) return;
    ++combat_tick;
    if(practice || !mp.critical) return;
    mp_once_more_active(0,host);
    mp_once_more_active(1,guest);
}
/* Keep a KO actor alive until the results menu releases the field. */
static void arena_gauge(uintptr_t sheet,int hp,int max_hp){
    wr32(sheet+4,max_hp);
    wr32(sheet,hp>0?hp:1);
}
void mp_pc_host_gauges(uintptr_t host_sheet,uintptr_t guest_sheet){
    if(pc_arena && !mp_joined && mp_until){
        arena_gauge(host_sheet,mp_life[0],mp_max_hp());
        arena_gauge(guest_sheet,mp_life[1],mp_max_hp());
    }
}
/* Short invites predate host-owned gauges. Tag them with the agreed maximum
   so a new guest can still play with an older host. Long invites already carry HP. */
static unsigned mp_hp_tag(void){return mp.hp==LONG_DUEL_HP_INDEX && !mp.critical?0:(unsigned)mp_max_hp()<<16;}
unsigned mp_pc_wire_hp(int side){
    if(!pc_arena || mp_joined) return UINT32_MAX;
    /* Let the guest close its result screen before its field input starts the next clock. */
    if(!mp_until) return host_next_round?(mp_hp_tag() | (unsigned)mp_max_hp()):UINT32_MAX;
    return mp_hp_tag() | (unsigned)mp_life[side];
}
/* Result H1 packets have no movement. Both tag words also pass older guests' coordinate checks. */
static const char score_tag[]="ARENAWIN";
void mp_pc_write_score(unsigned char field[12]){
    if(practice || !mp.rounds || !mp_outcome) return;
    memcpy(field,score_tag,8);
    field[8]=0;
    field[9]=mp_round;
    field[10]=mp_wins[0];
    field[11]=mp_wins[1];
}
void mp_pc_read_score(const unsigned char field[12]){
    if(!pc_arena || !mp_joined || !mp.rounds) return;
    int round=field[9],host=field[10],guest=field[11];
    if(!guest_round_hp || !mp_outcome || memcmp(field,score_tag,8) || field[8] ||
       !round || round>mp.rounds+1 || host+guest>round ||
       (mp_outcome==2 && !host) || (mp_outcome==3 && !guest) ||
       (mp_outcome==4 && host+guest==round))
        round=host=guest=0;
    if(mp_notice && (round!=mp_round || host!=mp_wins[0] || guest!=mp_wins[1]))
        guest_score_changed=1;
    mp_round=round;
    mp_wins[0]=host;
    mp_wins[1]=guest;
}
int mp_pc_snapshot(unsigned state,unsigned room,unsigned host,unsigned guest){
    if(!pc_session || !mp_joined) return 1;
    if(!pc_arena){
        if(state==1 && (room&255)>=2 && (room&255)<=18 && (room>>8)<64) mp_room=room;
        return 1;
    }
    unsigned ready=mp_local==MP_RIKU?RIKU_READY+mp.riku_look[1]:16+mp_local;
    if(state==ready) mp_room=mp_places[mp.arena];
    if(!mp_room || room!=(unsigned)mp_room || state<1 || state>4) return 0;
    unsigned limit=mp_max_hp(),tag=mp_hp_tag();
    if(!mp.critical && mp.hp<LONG_DUEL_HP_INDEX && !guest_round_hp && host<=0xffff && guest<=0xffff){
        /* Older short-invite hosts send untagged sheets and own the result. */
        mp_outcome=state==1?0:(int)state;
        return 1;
    }
    if((host&0xffff0000u)!=tag || (guest&0xffff0000u)!=tag) return 0;
    host&=0xffff; guest&=0xffff;
    if(host>limit || guest>limit) return 0;
    unsigned winner=host==guest?4:host>guest?2:3;
    if(state!=1 && (!guest_round_hp || state!=winner)) return 0;
    mp_life[0]=host; mp_life[1]=guest;
    guest_round_hp=1;
    mp_outcome=state==1?0:(int)state;
    return 1;
}
void mp_pc_guest_gauges(uintptr_t host_sheet,uintptr_t guest_sheet){
    if(pc_arena && mp_joined && guest_round_hp){
        arena_gauge(host_sheet,mp_life[0],mp_max_hp());
        arena_gauge(guest_sheet,mp_life[1],mp_max_hp());
    }
}
void mp_round_clock(unsigned long long now,int ready){
    if(!pc_arena || mp_joined || mp_outcome) return;
    if(!ready){
        host_defense.guard=host_defense.reversal=0;
        host_defense.dash_frames=host_defense.dash_pending=0;
        host_defense.attack_buffer_until=host_defense.attack_pulse_until=0;
        host_defense.square_held=1;
#ifdef _WIN32
        if(mp_until){
            if(!practice) roster_pause_network(&network_host_input);
            else if(!gauntlet_stage || solo_riku){
                practice_defense_clear();
                practice_reset_held=1;
                if(mp_is_boss(mp.fighter)) roster_suspend_input(&practice_input);
            }
        }
#endif
        guard_window=reversal_window=0;
        if(mp_until && mp_until!=~0ULL && !round_paused_at) round_paused_at=now;
        return;
    }
    if(round_paused_at){
        mp_until+=now-round_paused_at;
        round_paused_at=0;
    }
    mp_pc_round(now);
}
static uintptr_t guest_blade,blade_owner;
static u32 blade_old_team;

static int arena_memory(uintptr_t p,size_t size,int writable){
    if(!p || p>UINTPTR_MAX-size) return 0;
#ifdef _WIN32
    MEMORY_BASIC_INFORMATION m;
    if(!VirtualQuery((void *)p,&m,sizeof m) || m.State!=MEM_COMMIT ||
       (m.Protect&(PAGE_GUARD|PAGE_NOACCESS)) || p+size>(uintptr_t)m.BaseAddress+m.RegionSize) return 0;
    if(m.Protect!=PAGE_READWRITE && m.Protect!=PAGE_WRITECOPY &&
       (writable || m.Protect!=PAGE_READONLY)) return 0;
#else
    (void)writable;
#endif
    return 1;
}
void mp_pc_sora_host_facing(uintptr_t actor,int attack_input){
    if(mp.fighter!=MP_SORA || practice || !mp_stock_defense_active(actor) ||
       host_defense.guard || host_defense.reversal || host_defense.dash_frames ||
       actor!=rd64(data_at(0x2a11100)) || rd8(data_at(0x9006b0)) ||
       rd32(data_at(0xb1d5ec)) || rd16(data_at(0x717008))!=mp_places[mp.arena]) return;
    unsigned motion=rd32(actor+0x184);
    const SoraGuestStrike *strike=sora_guest_strike(motion);
    if(motion<724 || (motion!=736 && !strike)) return;
    float phase;
    memcpy(&phase,(void *)(actor+0x19c),sizeof phase);
    if(attack_input){
        if(motion!=724 || !(phase>strike->last_contact)) return;
    }else if(!(phase>=0 && phase<=1)) return;

    if(!arena_memory(actor,0xdd0,0)) return;
    uintptr_t lock=rd64(actor+0xdc8),target=rd64(data_at(0x2a239b0));
    if(!target || target==actor || !arena_memory(lock,8,0) || rd32(lock)!=2) return;
    u32 id=rd32(lock+4);
    /* Steam resolves the actor's object lock through the engine's object table. */
    if(!(id&0x80000000u) || call4(0x4ad270,id,0,0,0)!=target || !arena_memory(target,0x690,0)) return;

    float from[3],to[3],yaw;
    memcpy(from,(void *)(actor+0x670),sizeof from);
    memcpy(to,(void *)(target+0x670),sizeof to);
    memcpy(&yaw,(void *)(actor+0x68c),sizeof yaw);
    float dx=to[0]-from[0],dz=to[2]-from[2];
    if(dx*sinf(yaw)+dz*cosf(yaw)<0)
        ((void (*)(uintptr_t,float))rmc_site(0x3b6560))(actor,atan2f(dx,dz));
}
static int guest_blade_owned(uintptr_t blade,uintptr_t owner){
    if(!owner || !arena_memory(blade,0x920,1)) return 0;
    uintptr_t row=rd64(blade+0x918);
    return arena_memory(row,4,0) && rd32(row)==0x872 &&
           call4(0x4ad270,rd32(blade+0x6a0),0,0,0)==owner;
}
uintptr_t mp_pc_axel_air_link_row(uintptr_t source,uintptr_t row){
    if(!pc_arena || practice || mp_joined || mp_departure || mp_outcome || !mp_until ||
       mp_partner!=2 || !source || source!=guest_blade) return row;
    uintptr_t owner=rd64(data_at(0x2a239b0));
    if(owner!=blade_owner || !arena_memory(owner,0x188,0) || rd32(owner+0x184)!=205 ||
       !guest_blade_owned(source,owner)) return row;

    uintptr_t table=rd64(data_at(0x2ae57b0));
    if(!arena_memory(table,8,0) || !arena_memory(row,96,0)) return row;
    uintptr_t offset=row-(table+8);
    if(offset%48 || offset/48+1>=rd32(table+4) || rd16(row+2)!=431 ||
       rd16(row+6) || rd8(row+37)!=1) return row;

    /* The guest disc reaches the opponent on the zero-power half of Axel's alternating contact. */
    uintptr_t alternate=row+48;
    if(rd16(alternate)==rd16(row) && rd16(alternate+2)==431 &&
       rd8(alternate+37)==2 && (s16)rd16(alternate+6)>0) return alternate;
    return row;
}
void mp_release_guest_blade(void){
    if(guest_blade_owned(guest_blade,blade_owner) && rd32(guest_blade+0x4dc)==2)
        wr32(guest_blade+0x4dc,blade_old_team);
    guest_blade=blade_owner=0;
}
void mp_update_guest_blade(uintptr_t owner){
    if(!guest_blade || blade_owner!=owner || !guest_blade_owned(guest_blade,owner)){
        mp_release_guest_blade();
        uintptr_t node=rd64(owner+0x8b8);
        for(int i=0;i<16 && node>=0x7b0 && arena_memory(node,0x108,0);i++){
            uintptr_t child=node-0x7b0;
            if(guest_blade_owned(child,owner)){
                guest_blade=child; blade_owner=owner;
                blade_old_team=rd32(child+0x4dc);
                break;
            }
            node=call4(0x4ad270,rd32(node+0x104),0,0,0);
        }
    }
    if(guest_blade) wr32(guest_blade+0x4dc,2);
}
static void practice_dummy_recovery(uintptr_t actor){
    if(!dummy_defense.last_hit || combat_tick==dummy_defense.last_hit) return;
    unsigned motion=rd32(actor+0x184),flags=rd32(actor+0x18c);
#ifdef _WIN32
    int airborne=practice_airborne(actor);
#else
    int airborne=(flags&0x40)!=0;
#endif
    if(airborne){
        dummy_defense.last_air=combat_tick;
        return;
    }
    int ready=((flags&4) && !(motion>=10 && motion<=19)) || motion==214;
#ifdef _WIN32
    if(mp_is_boss(mp.cpu)) ready=!motion || motion==1024+R_IDLE;
#endif
    unsigned long long ground_since=dummy_defense.last_air>dummy_defense.last_hit?dummy_defense.last_air:dummy_defense.last_hit;
    if(!ready && combat_tick-ground_since<150) return;
    dummy_defense.last_hit=0;
    if(mp.dummy_response==DUMMY_RECOVERY_GUARD){
        if(ready) dummy_defense.until=combat_tick+(mp.cpu==MP_RIKU?ARENA_RIKU_GUARD_FRAMES:ARENA_GUARD_FRAMES);
    }else dummy_defense.armed=1;
    mp_life[1]=PRACTICE_HP;
}
static int practice_dummy_reversal(uintptr_t attacker,uintptr_t actor){
    float from[3],to[3],yaw;
    memcpy(from,(const void *)(actor+0x670),sizeof from);
    memcpy(to,(const void *)(attacker+0x670),sizeof to);
    memcpy(&yaw,(const void *)(actor+0x68c),sizeof yaw);
    float heading=arena_reversal_heading(from[0]-to[0],from[2]-to[2],yaw);
    if(!isfinite(from[0]) || !isfinite(from[2]) || !isfinite(to[0]) ||
       !isfinite(to[2]) || !isfinite(heading)) return 0;
    dummy_defense.actor=actor;
    dummy_defense.path=arena_reversal_path(from[0],from[2],heading);
    dummy_defense.reversing=1;
#ifdef _WIN32
    ((void (*)(uintptr_t,float))rmc_site(0x3b6560))(actor,heading);
    unsigned slot=mp_is_boss(mp.cpu)?1024+R_DODGE:mp.cpu==MP_SORA?814:2;
    uintptr_t bank=rd64(actor+0x158);
    if(bank && call4(0x40d7a0,bank,slot,0,0)){
        ((void (*)(uintptr_t,int,float,float))rmc_site(0x3c8cd0))(actor+0x158,slot,0.f,0.f);
        dummy_defense.motion=slot;
    }
#endif
    return 1;
}
static int practice_dummy_blocks(uintptr_t attacker,uintptr_t actor,uintptr_t attack){
    practice_dummy_recovery(actor);
    if(mp.dummy_response==DUMMY_RECOVERY_GUARD){
        if(combat_tick>=dummy_defense.until ||
           !arena_guard_reaches(attacker,actor,!mp_is_boss(mp.fighter) && arena_standard_spell(attack))) return 0;
        dummy_defense.until=combat_tick+1; /* Cover subsequent contacts in the same frame. */
        return 1;
    }
    if(dummy_defense.armed){
        dummy_defense.armed=0;
        enum dummy_response response=mp.dummy_response;
        if(response==DUMMY_MIXED){
            if(dummy_mixed_next){
                response=dummy_mixed_next;
                dummy_mixed_next=DUMMY_PASSIVE;
            }else{
#ifdef _WIN32
                response=(GetTickCount64()>>1)&1?DUMMY_REVERSAL:DUMMY_GUARD;
#else
                response=combat_tick&1?DUMMY_REVERSAL:DUMMY_GUARD;
#endif
                dummy_mixed_next=response==DUMMY_REVERSAL?DUMMY_GUARD:DUMMY_REVERSAL;
            }
        }
        if(response==DUMMY_REVERSAL){
            if(!practice_dummy_reversal(attacker,actor)) return 0;
            dummy_defense.until=combat_tick+ARENA_REVERSAL_FRAMES;
        }else dummy_defense.until=combat_tick+(mp.cpu==MP_RIKU?ARENA_RIKU_GUARD_FRAMES:ARENA_GUARD_FRAMES);
    }
    return combat_tick<dummy_defense.until;
}
static int player_weapon_hit(uintptr_t player,uintptr_t attacker){
    if(!attacker || !arena_memory(player,0xd70,0)) return 0;
    if(attacker!=rd64(player+0xd60) && attacker!=rd64(player+0xd68)) return 0;
    if(!arena_memory(attacker,0x6a4,0)) return 0;
    u32 parent=rd32(attacker+0x6a0);
    return (parent&0x80000000u) && call4(0x4ad270,parent,0,0,0)==player;
}
static int mp_blocks_contact(uintptr_t attacker,uintptr_t defender,uintptr_t attack,unsigned *guard,unsigned reversal){
    if(reversal) return 1;
    if(!guard || !*guard) return 0;
    if(arena_guard_reaches(attacker,defender,arena_standard_spell(attack))){
        *guard=1; /* Cover all contacts in the frame of the block. */
        return 1;
    }
    return 0;
}
static int mp_restore_health(int side,int amount){
    if(amount<=0 || mp_outcome || round_paused_at || mp_life[side]<=0) return 0;
    int maximum=gauntlet_stage?gauntlet_max_hp():practice?PRACTICE_HP:mp_max_hp();
    int missing=maximum-mp_life[side];
    if(missing<=0) return 0;
    int restored=amount<missing?amount:missing;
    mp_life[side]+=restored;
    return restored;
}
void mp_pc_item_heal(uintptr_t sheet,int amount){
    if(!pc_arena || mp_joined || mp_departure || !mp_until || !sheet) return;
    uintptr_t host=rd64(data_at(0x2a11100));
    if(host && sheet==rd64(host+0x5c0)){
        mp_restore_health(0,amount);
        return;
    }
    if(gauntlet_stage) return;
    uintptr_t opponent=practice?practice_cpu:rd64(data_at(0x2a239b0));
    if(opponent && sheet==rd64(opponent+0x5c0)) mp_restore_health(1,amount);
}
static int gauntlet_hit(uintptr_t attacker,uintptr_t victim,uintptr_t attack,int damage,uintptr_t host){
    if(!host || !victim || damage<=0) return damage;
    uintptr_t hero=rd64(host+0x5c0);
    int cure=attack && rd8(attack+5)==1 && rd8(attack+4)==6;
    if(mp_outcome || round_paused_at) return 0;
    if(cure && attacker==host && victim==hero) return mp_restore_health(0,damage);
    if(cure) return 0;
    int *life=NULL;
    if(attacker==host){
        if(practice_cpu && victim==rd64(practice_cpu+0x5c0)) life=&mp_life[1];
        if(gauntlet_partner && victim==rd64(gauntlet_partner+0x5c0)) life=&gauntlet_partner_hp;
    }else if(victim==hero && arena_memory(attacker,0x920,0)){
        uintptr_t entry=rd64(attacker+0x918);
        if((mp_life[1] && (attacker==practice_cpu || (entry && entry==mp_slot))) ||
           (gauntlet_partner_hp && (attacker==gauntlet_partner || (entry && entry==gauntlet_partner_slot)))){
            if(mp_stock_defense_active(host) &&
               mp_blocks_contact(attacker,host,attack,&host_defense.guard,host_defense.reversal)) return 0;
            life=&mp_life[0];
            damage=arena_gauntlet_damage(gauntlet_stage,damage);
        }
    }
    if(!life || !*life) return 0;
    *life=damage>=*life?0:*life-damage;
    int sheet_hp=(int)rd32(victim);
    if(!*life && victim!=hero) return sheet_hp;
    return damage<sheet_hp?damage:sheet_hp>1?sheet_hp-1:0;
}
#ifdef _WIN32
static void solo_shadow_notice(const char *text){
    static u8 message[48];
    menu_encode(message,text);
    call4(0x17b710,(uintptr_t)message,0,0,0);
}
#endif
int mp_pc_hit(uintptr_t attacker,uintptr_t victim,uintptr_t attack,int damage,int lane){
    /* Only the first stat record is the HP tracked by the round. */
    if(lane!=0) return damage;
    if(gauntlet_stage && !mp_departure && !mp_until && damage>0) return 0;
    int duel_damage=!rmc_legacy_practice_damage();
    if(!pc_arena || mp_departure || (!mp_joined && !mp_until) ||
       (duel_damage && (damage<0 || (mp_joined && !damage)))) return damage;
    uintptr_t actors[]={rd64(data_at(0x2a11100)),rd64(data_at(0x2a239b0))};
    if(!mp_joined && actors[0] && attacker!=actors[0] && victim!=rd64(actors[0]+0x5c0) &&
       player_weapon_hit(actors[0],attacker)) attacker=actors[0];
    if(solo_riku && (round_paused_at || mp_outcome || !mp_life[0] || !mp_life[1])) return 0;
    if(gauntlet_stage && !solo_riku) return gauntlet_hit(attacker,victim,attack,damage,actors[0]);
    if(mp_joined){
        for(int side=0;side<2;side++){
            if(!actors[side] || !victim || victim!=rd64(actors[side]+0x5c0)) continue;
            if(guest_round_hp || mp.critical || mp.hp>=LONG_DUEL_HP_INDEX) return 0; /* Both gauges come from the host. */
            if(attack && rd8(attack+5)==1 && rd8(attack+4)==6) return damage;
            int hp=(int)rd32(victim);
            return hp>damage?damage:hp>1?hp-1:0;
        }
        return damage;
    }
    if(practice){
        actors[1]=practice_cpu;
        if(mp.level && !solo_final() && mp_is_boss(mp.cpu) && mp_slot && practice_cpu && actors[0] &&
           attacker!=actors[0] && attacker!=practice_cpu && victim==rd64(actors[0]+0x5c0) &&
           arena_memory(attacker,0x920,0) && rd64(attacker+0x918)==mp_slot)
            attacker=practice_cpu;
    }
    if(attacker && attacker==guest_blade && guest_blade_owned(attacker,actors[1]))
        attacker=actors[1];
    /* CalcDamage reports Cure as a positive amount before KH2 applies it. */
    if(attack && rd8(attack+5)==1 && rd8(attack+4)==6){
        for(int side=0;side<2;side++){
            if(!actors[side] || actors[side]!=attacker) continue;
            if(actors[1-side] && victim==rd64(actors[1-side]+0x5c0)) return 0;
            if(!victim || victim!=rd64(attacker+0x5c0)) return damage;
            return mp_restore_health(side,damage);
        }
    }
    int i=attacker==actors[0]?1:attacker==actors[1]?0:-1;
    if(i<0 || !actors[i] || victim!=rd64(actors[i]+0x5c0)){
        /* An unscored contact must not KO a duelist through the stock gauge. */
        if(victim && ((actors[0] && victim==rd64(actors[0]+0x5c0)) ||
                      (actors[1] && victim==rd64(actors[1]+0x5c0)))) return 0;
        return damage;
    }
    if(mp_outcome || (!practice && round_paused_at)) return 0;
    if(mp_pc_guard_recoiling(1-i)) return 0;
    int companion_defends=!practice || (mp.level>=PRACTICE_HARD && !mp_is_boss(mp.cpu));
    unsigned *guard=NULL;
    unsigned reversal=0;
    if(i==1 && companion_defends){
        guard=&guard_window;
        reversal=reversal_window;
    }else if(i==0 && mp_stock_defense_active(actors[0])){
        guard=&host_defense.guard;
        reversal=host_defense.reversal;
    }
    uintptr_t guard_attack=attack;
#ifdef _WIN32
    int profiled_cpu=practice && mp.level && roster_profile_controlled(1);
    int custom_player=practice && mp_is_boss(mp.fighter);
    int roster_contact=practice && (i?custom_player:profiled_cpu);
    int scripted_versus=!practice && roster_profile_controlled(1-i);
    if(scripted_versus){
        if(!damage || (!reversal && guard && *guard)){
            int points=roster_network_contact_power(1-i,attacker,attack);
            if(!points) return 0;
            if(!damage) damage=points;
        }
        guard_attack=0;
    }
    if(roster_contact){
        damage=roster_contact_power(1-i,attack);
        if(damage<=0)return 0;
    }
#endif
    if(!practice && !damage) return 0;
    int blocked=damage>0 && mp_blocks_contact(attacker,actors[i],guard_attack,guard,reversal);
    if(!blocked && damage>0 && practice && !mp.level && i==1 && mp.dummy_response)
        blocked=practice_dummy_blocks(attacker,actors[i],attack);
    int scripted_evade=0;
#ifdef _WIN32
    int scripted_defender=i?profiled_cpu:custom_player;
    scripted_evade=scripted_defender && roster[i].bank==R_DODGE;
    if(!blocked && damage>0 && scripted_defender){
        blocked=scripted_evade ||
                (arena_guard_reaches(attacker,actors[i],!roster_contact && arena_standard_spell(attack)) &&
                 roster_blocks(&roster[i]));
        if(blocked && solo_riku && !i && roster_arm_shadow(&roster[0]))
            solo_shadow_notice("Shadow Counter ready");
    }
    /* Duel Reversal avoids the contact without spending the scripted attack. */
    if(blocked && ((roster_contact && (!duel_damage || (!reversal && !scripted_evade))) ||
                   (scripted_versus && !reversal)))
        roster_block_contact(&roster[1-i]);
    if(blocked && practice && i==1 && mp.level>=PRACTICE_EXPERT){
        if(profiled_cpu){
            if(!scripted_evade || roster[1].reversing)
                roster_note_spar_counter(&roster[1],scripted_evade?'V':'G');
        }else if(!mp_is_boss(mp.cpu)){
            void practice_note_companion_counter(void);
            practice_note_companion_counter();
        }
    }
    if(blocked && practice && i==0 && mp.level==PRACTICE_MASTER) practice_defense_clear();
#endif
    if(blocked && duel_damage && !reversal && !scripted_evade && arena_guard_reaches(attacker,actors[i],0))
        mp_note_guard_recoil(1-i);
    if(blocked)return 0;
    int fighter=i?mp.fighter:practice?mp.cpu:mp_partner;
    if(damage>0){
        int melee=attack && rd8(attack+5)==0;
        int standard_spell=arena_standard_spell(attack);
        int stock_duelist=duel_damage && ((unsigned)fighter<3 || fighter==MP_KAIRI || fighter==MP_SORA);
        int power=melee || standard_spell?(s16)rd16(attack+6):0;
        int defender=i?(practice?mp.cpu:mp_partner):mp.fighter;
        if(stock_duelist && power<=0 && (defender==MP_RIKU || defender==MP_LARXENE)) damage=4;
        if((stock_duelist && (melee || standard_spell)) || (practice && fighter==MP_SORA && melee))
            damage=arena_contact_damage(power,damage,duel_damage && melee);
    }
    int once_more=!practice && mp.critical && (mp_life[i]>1 || mp_once_more_active(i,actors[i]));
#ifdef _WIN32
    if(practice){
        if(!i && !mp.level)return 0;
        if(damage<=0)return 0;
        if(roster_contact) roster_confirm_contact(&roster[1-i]);
        /* Confirm the CPU's combo even when the player's gauge is pinned. */
        if(!i && (mp.unlimited&1))return 0;
        if(!i && mp.level==PRACTICE_MASTER) practice_defense_clear();
        if(i && profiled_cpu) roster_hurt(&roster[1]);
        else if(i && mp.level>=PRACTICE_EXPERT && !mp_is_boss(mp.cpu)){
            void practice_clear_companion_counter(void);
            practice_clear_companion_counter();
        }
        if(!i && custom_player) roster_hurt(&roster[0]);
        if(i && solo_riku){
            int bonus=roster_shadow_bonus(&roster[0],actors[i],damage);
            if(bonus) solo_shadow_notice("Shadow Counter landed");
            damage+=bonus;
        }
        if(!i && mp.level==1)damage=(damage+1)/2;
        if(!i && mp.level==3)damage+=damage/2+1;
    }else if(network_roster_active()){
        damage=roster_network_hit(i,attacker,actors[i],attack,damage);
        if(damage<=0) return 0;
    }
#endif
    if(practice && !mp.level && i==1 && damage>0){
        /* KH2 discards the damage at 1 HP if we clamp it to zero. */
        if(rd32(victim)==1) wr32(victim,PRACTICE_HP);
        practice_dummy_pinned=0;
        if(mp.dummy_response){
            dummy_defense.last_hit=combat_tick;
            dummy_defense.until=0;
        }
#ifdef _WIN32
        roster[1].actor=0;
        practice_dummy_jump_frame=0;
#endif
    }
    if(!i && solo_riku && gauntlet_stage==1 && damage>12) damage=12;
    if(!(practice && !i && (mp.unlimited&1))) mp_life[i]=arena_hp_after_hit(mp_life[i],damage,once_more);
    if(once_more && mp_life[i]>0) once_more_tick[i]=combat_tick;
    /* Another contact can arrive before practice_frame refreshes the gauge. */
    if(practice && !mp.level && i==1 && !mp_life[1]) mp_life[1]=PRACTICE_HP;
    int hp=(int)rd32(victim);
    if(solo_riku && !solo_final() && i && !mp_life[i]) return hp;
    return hp>damage?damage:hp>1?hp-1:0;
}
static unsigned char arena_start[0x10fc0];
FILE *open_packed(const char *);
#ifdef _WIN32
int coop_menu_start(const char *,int,int);
#endif
#include "look.h"
int practice_live(uintptr_t);   /* coop_guest.c */

int rmc_player_blocks_drive(void){
    if(!pc_arena) return campaign_friends() && look_current()==LOOK_KAIRI;
    int fighter=mp_joined?mp_local:mp.fighter;
    return fighter==MP_KAIRI || fighter==MP_RIKU;
}

/* Roxas's aerial finishers 199 and 201 share one attack row each. In the story, Donald's AI
 * rewrites that row to reaction 3, knockback 50 while Roxas's target is on the ground; the
 * Arena never loads Donald, so the host's own Roxas gets private copies instead, picked by
 * the opponent's state at each contact. The shared rows are never written. */
enum { ROXAS_AERIAL_SIZE=2*2*48 };   /* [199, 201][grounded, airborne] rows */
/* A hit keeps its row as a handle (4ad240) into the game's 64-slot table of 32 MiB segments. The
 * copies live on the heap like friends.inc's private rows (the Kairi opener copy, the Friends and
 * Axel packs), not in this DLL's image. As friends_load does, a block whose handle does not decode
 * back (a full table falls back to slot 0) is refused, and 199 and 201 keep the shared rows. */
static _Atomic uintptr_t roxas_aerial_block;
static int roxas_aerial_refused;
static uintptr_t roxas_aerial_offset[2];
static int roxas_aerial_handle(uintptr_t p){
    return call4(0x4ad270,call4(0x4ad240,p,0,0,0),0,0,0)==p;
}
static uintptr_t roxas_aerial_rows(void){
    uintptr_t block=atomic_load(&roxas_aerial_block);
    if(block || roxas_aerial_refused) return block;
    u8 *rows=calloc(1,ROXAS_AERIAL_SIZE);
    if(!rows) return 0;
    if(!roxas_aerial_handle((uintptr_t)rows) || !roxas_aerial_handle((uintptr_t)rows+ROXAS_AERIAL_SIZE-1)){
        free(rows);
        roxas_aerial_refused=1;
        fprintf(stderr,"Arena Roxas: the game's handle table refused the private aerial rows; attacks 199 and 201 keep the shared rows\n");
        return 0;
    }
    if(atomic_compare_exchange_strong(&roxas_aerial_block,&block,(uintptr_t)rows)) return (uintptr_t)rows;
    free(rows);
    return block;
}
static uintptr_t roxas_aerial_copy(uintptr_t block,int slot,int air){return block+48*(2*slot+air);}
static int roxas_aerial_active(void){
    /* Fighter 0 is Roxas on the player rig, in his own look or the HD one (4); the other fighters,
     * looks and the joined guest keep the shared rows. */
    int look=look_current();
    return pc_arena && !mp_joined && !mp_departure && !mp_outcome && mp_until &&
           mp.fighter==0 && (look==0 || look==4);
}
/* Every attack built in a Roxas round reaches this check, so it reads only the game's own table. */
static int roxas_aerial_slot(uintptr_t row){
    uintptr_t table=rd64(data_at(0x2ae57b0));
    if(!table) return -1;
    uintptr_t offset=row-(table+8),count=rd32(table+4);
    if(offset%48 || offset/48>=count) return -1;
    unsigned id=rd16(row+2);
    int slot=id==199?0:id==201?1:-1;
    /* A following variant would need the game's own walk. */
    if(slot<0 || (offset/48+1<count && rd16(row+48+2)==id && rd8(row+48+1)==rd8(row+1))) return -1;
    return slot;
}
/* The opponent's state picks the copy. Native reads the real victim from the hit tracker
 * (victim+0xc98), which 3cf600 keeps only in RBX at its 3eb230 call. The DLL's 3eb230 hook is
 * an ordinary C function and does not receive RBX; a new C hook on 3cf600 could read the
 * tracker, but the DLL does not add one, so it asks the opponent instead. Versus and Practice
 * have one opponent. In the Gauntlet finale both bosses stand, and until the first one falls a
 * contact on the second is picked by the first boss's state (BUILD.md). */
static int roxas_aerial_airborne(void){
    uintptr_t target=mp_stock_defense_target();
    /* practice_cpu and the Gauntlet partner keep their last actor when that fighter stops being
     * live, so 3ba9a0 reads only a live one. No opponent counts as grounded, as the story's AI
     * does with no target. */
    if(!practice_live(target)) return 0;
    return (rd32(target+0x18c)&0x40) || (u8)call4(0x3ba9a0,target,0,0,0);
}
uintptr_t mp_pc_roxas_aerial_row(uintptr_t source,uintptr_t row){
    if(!source || !roxas_aerial_active()) return row;
    int slot=roxas_aerial_slot(row);
    if(slot<0) return row;
    uintptr_t player=rd64(data_at(0x2a11100));
    if(!arena_memory(player,0xd70,0) ||
       (source!=player && source!=rd64(player+0xd60) && source!=rd64(player+0xd68))) return row;
    /* Drive forms take their rows from the form half of the table (form_combat.inc). */
    uintptr_t entry=rd64(player+0x918);
    if(!entry || rd32(entry)-0xa10u<14) return row;
    uintptr_t block=roxas_aerial_rows();
    if(!block) return row;
    roxas_aerial_offset[slot]=row-(rd64(data_at(0x2ae57b0))+8);
    for(int air=0;air<2;air++){
        u8 copy[48];
        memcpy(copy,(void *)row,sizeof copy);
        copy[10]=air?4:3;   /* reaction */
        copy[11]=1;         /* effect */
        u16 knockback=air?10:50;
        memcpy(copy+12,&knockback,sizeof knockback);
        void *private_row=(void *)roxas_aerial_copy(block,slot,air);
        if(memcmp(private_row,copy,sizeof copy))
            memcpy(private_row,copy,sizeof copy);
    }
    return roxas_aerial_copy(block,slot,roxas_aerial_airborne());
}
/* 1 when the row is one of the private copies. mp_pc_roxas_aerial_row hands one out only while
 * its gate holds, so an attack the constructor built on a copy passed that gate. 3cf600 gives a
 * contact no reaction or knockback while the victim's tracker holds another attack group and its
 * 30-frame timer runs (Arena fighters and the Combo Dummy start it; story enemies and Gauntlet
 * bosses do not). Group 0xff is never held back. The constructor sets the group once, from the
 * looked-up row's byte +0x2c when it is non-zero (0 for 199 and 201), else from its seventh argument
 * or a fresh group, so party_ctor (look.c) gives an attack built on a copy group 0xff
 * after the constructor returns, the same group a row byte of 0xff would give it. */
int mp_pc_roxas_aerial_copy(uintptr_t row){
    uintptr_t block=atomic_load(&roxas_aerial_block);
    return block && row-block<ROXAS_AERIAL_SIZE && (row-block)%48==0;
}
/* 0 for any other row. A private copy never goes back to 3eb230, which walks to the end of the table. */
uintptr_t mp_pc_roxas_aerial_contact(uintptr_t row){
    if(!mp_pc_roxas_aerial_copy(row)) return 0;
    uintptr_t block=atomic_load(&roxas_aerial_block);
    int slot=(int)((row-block)/96);
    if(roxas_aerial_active()) return roxas_aerial_copy(block,slot,roxas_aerial_airborne());
    /* Outside the round: the shared row, which has no variants to walk. */
    uintptr_t shared=rd64(data_at(0x2ae57b0))+8+roxas_aerial_offset[slot];
    return roxas_aerial_slot(shared)==slot?shared:row;
}

#ifdef _WIN32
static int mp_is_bar(const char *path){
    FILE *pack=open_packed(path);
    if(!pack) return 0;
    char magic[4];
    int ok=fread(magic,1,sizeof magic,pack)==sizeof magic && !memcmp(magic,"BAR\1",4);
    fclose(pack);
    return ok;
}
#endif
static void mp_refresh_fighters(void){
    mp_kairi_ready=look_available(5);
    mp_kairi_companion_ready=0;
#ifdef _WIN32
    if(mp.screen==MP_VERSUS || mp.screen==MP_PRACTICE || mp.screen==MP_OPTIONS || mp.screen==MP_SETUP ||
       mp.screen==MP_HOST || mp.screen==MP_JOIN)
        mp_sora_ready=mp_is_bar("obj/AR_SORA.mdlx") && mp_is_bar("obj/AR_SORA.mset") && mp_is_bar("obj/AR_SORA.a.us");
    mp_kairi_companion_ready=mp_kairi_ready && mp_is_bar("obj/MP_KAIRI_RTN.mdlx") &&
        mp_is_bar("obj/MP_KAIRI_RTN.mset") && mp_is_bar("obj/MP_KAIRI_RTN.a.us");
    int network_picker=mp.screen==MP_VERSUS || mp.screen==MP_SETUP || mp.screen==MP_NETWORK_APPEARANCE ||
        mp.screen==MP_HOST || mp.screen==MP_JOIN;
    if(network_picker){
        mp_larxene_ready=mp_is_bar("obj/AR_B_EX400.mdlx") && mp_is_bar("obj/AR_B_EX400.a.us") &&
            mp_is_bar("obj/AG_B_EX400.mdlx") && mp_is_bar("obj/AG_B_EX400.a.us") &&
            mp_is_bar("obj/AR_B_EX400.mset");
        if(mp_larxene_ready){
            FILE *profile=open_packed("roster/B_EX400.bin");
            mp_larxene_ready=profile!=NULL;
            if(profile) fclose(profile);
        }
    }else if(mp.screen!=MP_PRACTICE && mp.screen!=MP_APPEARANCE && mp.screen!=MP_OPTIONS &&
             mp.screen!=MP_CHALLENGES && mp.screen!=MP_SOLO) return;
    mp_riku_ready=mp_riku_practice_ready[0]=mp_riku_practice_ready[1]=0;
    FILE *profile=open_packed("roster/riku-shared.bin");
    mp_riku_shared_profile=profile!=NULL;
    if(!profile) return;
    fclose(profile);
    if(!mp_is_bar("obj/AR_RIKU_KIT.mset")) return;
    for(int side=0;side<2;side++)
        for(int i=0;i<RIKU_LOOKS;i++){
            char model[64];
            snprintf(model,sizeof model,"obj/%s.mdlx",riku_looks[i].body[side]);
            if(mp_is_bar(model)) mp_riku_practice_ready[side]|=1u<<i;
        }
    mp_riku_ready=mp_riku_practice_ready[0]&mp_riku_practice_ready[1];
#endif
}

unsigned menu_buttons(void);
void menu_pad_text(char *text, size_t cap, int row);
int menu_key(int title);

void menu_encode(unsigned char *dst, const char *src) {
    while (*src) {
        char c = *src++;
        if (c >= 'A' && c <= 'Z')
            *dst++ = 0x2e + c - 'A';
        else if (c >= 'a' && c <= 'z')
            *dst++ = 0x9a + c - 'a';
        else if (c >= '0' && c <= '9')
            *dst++ = 0x21 + c - '0';
        else
            switch (c) {
            case ' ':
                *dst++ = 1;
                break;
            case ',': *dst++ = 0x4d; break;
            case '%': *dst++ = 0x4a; break;
            case '+': *dst++ = 0x2b; break;
            case '&': *dst++ = 0x86; break;
            case '!': *dst++ = 0x48; break;
            case '?': *dst++ = 0x49; break;
            case ':':
                *dst++ = 0x52;
                break;
            case '\'':
                *dst++ = 0x57;   /* as the port's encode_system_text: "Axel Won't Cry" */
                break;
            case '(':
                *dst++ = 0x5a;
                break;
            case ')':
                *dst++ = 0x5b;
                break;
            case '/':
                *dst++ = 0x4b;
                break;
            case '-':
                *dst++ = 0x2c;
                break;
            case '.':
                *dst++ = 0x4f;
                break;
            default:
                rmc_fail("Unsupported menu glyph");
            }
    }
    *dst = 0;
}
enum page { STOCK, HOME, MORE, CHARACTER, CHEATS, DISPLAY, GAMEPLAY, CONTROLLER, ABOUT, MULTIPLIERS, ROXAS_COSTUME, NETWORK, GUIDE, MULTIPLAYER };
int friends_network_mode=1;
enum { EXTRA_ID = 30100, HELP_ID };
static enum page page;
static int direct_cheats, direct_guide, extras;
static struct guide_view reader;
static enum page guide_parent;
static int guide_return_row, guide_held;
static int standalone, opening, from_title, stock_rows;
static u64 active_list, saved[4];
static unsigned char rows[4][70], help[128], extra[40];
static const char *feedback;
static const char *const characters[] = {"Roxas", "Xion", "Xion (hooded)", "Axel"};
static const char *const screens[] = {"Roxas May Cry", "Xion Always Cries", "Axel Won't Cry", "Friends May Cry"};
struct option {
    const char *label, *section, *key;
};
static const struct option cheats[] = {{"Infinite HP", "cheats", "cheat_infinite_hp"},
                                       {"Infinite MP", "cheats", "cheat_infinite_mp"},
                                       {"Infinite Drive", "cheats", "cheat_infinite_drive"}};
static const struct option multipliers[] = {{"EXP", "cheats", "cheat_exp_mult"},
                                       {"Drop rate", "cheats", "cheat_drop_mult"}};
static const struct option gameplay[] = {{"Tutorial HP", "gameplay", "tutorial_fight"},
                                         {"Names", "gameplay", "names_in_text"},
                                         {"Save labels", "gameplay", "save_difficulty"},
                                         {"Friends mode", "character", "friends_mode"}};
static Fn4 orig_message, orig_build, orig_input, orig_help, orig_open, orig_title, orig_tick, orig_tutorial;

static u64 message(u64 id, u64 b, u64 c, u64 d) {
    unsigned key = (unsigned)id & 0x7fff;
    if (key == EXTRA_ID)
        return (u64)extra;
    if (key == HELP_ID)
        return (u64)help;
    const unsigned char *text = campaign_message((int)id);
    if (text)
        return (u64)text;
    return (u64)names_display((int)id, (void *)orig_message(id, b, c, d));
}
static u64 widget(u64 menu, int row) { return rd64(rd64(menu + 0x28) + 8 * row); }
static void label(int row, const char *s) {
    rows[row][0] = 0x0b;
    rows[row][1] = 76;
    menu_encode(rows[row] + 2, s);
    wr64(widget(active_list, row) + 0x1f8, (u64)rows[row]);
}
static void versus_result_label(char *text,size_t size){
    int series=mp.rounds && !practice;
    int final=series && mp_round==mp.rounds+1;
    if(final){
        const char *label=mp_wins[0]==mp_wins[1]?"Match draw":
                          mp_wins[0]>mp_wins[1]?"Host wins match":"Guest wins match";
        snprintf(text,size,"%s  %d - %d",label,mp_wins[0],mp_wins[1]);
        return;
    }
    const char *label;
    if(series) label=mp_outcome==4?"Round draw":mp_outcome==2?"Host wins round":"Guest wins round";
    else if(practice) label=mp_outcome==4?"Draw":mp_outcome==2?"Player wins":"CPU wins";
    else label=mp_outcome==4?"Draw":mp_outcome==2?"Host wins":"Guest wins";
    snprintf(text,size,"%s",label);
    if(!practice && (!series || !mp_round) && (!mp_joined || guest_round_hp)){
        size_t used=strlen(text);
        snprintf(text+used,size-used,"  %d - %d",mp_life[0],mp_life[1]);
    }
}
static void draw_page(void) {
    static const char *const fixed[][4] = {
        [HOME] = {"Character", "Cheats", "Controller", "More"},
        [NETWORK] = {"Off", "Co-op", "PvP (Sandlot)", "Back"},
        [MORE] = {"Display", "Gameplay", "About", "Back"},
        [ROXAS_COSTUME] = {"Roxas (KH2)", "Roxas (HD)", "Back", ""},
        [CHARACTER] = {"Roxas", "Xion", "Xion (hooded)", "Settings"},
        [GAMEPLAY] = {"", "", "", "Back"},
        [DISPLAY] = {"Roxas May Cry", "Xion Always Cries", "Axel Won't Cry", "Back"},
        [CONTROLLER] = {"", "", "", "Back"},
        [CHEATS] = {"", "", "", "Multipliers / Guide"},
        [MULTIPLIERS] = {"", "", "Back", "Guide"},
        [ABOUT] = {"Roxas May Cry", "Steam KH2FM", "Native build 88", "Back"}};
    char text[64];
    for (int i = 0; i < 4; i++) {
        const char *s = "";
        if(page==MULTIPLAYER){
            if(mp_outcome && gauntlet_stage){
                if(!i){
                    const char *result=gauntlet_stage==GAUNTLET_STAGES?(solo_riku?"Solo Riku clear":"Gauntlet clear"):"Fight won";
                    if(mp_outcome==3) result=mp_life[0]>0?"Time up":"Defeated";
                    snprintf(text,sizeof text,"%s",result);
                }
                else if(i==1) snprintf(text,sizeof text,"%s",mp_outcome==3?(solo_riku?"Retry fight":"Retry gauntlet"):gauntlet_stage==GAUNTLET_STAGES?"Return to title":"Next fight");
                else text[0]=0;
            }else if(mp_outcome){
                if(!i) versus_result_label(text,sizeof text);
                else if(i==1) snprintf(text,sizeof text,"%s",mp_joined?"Waiting for host":
                                        (practice || mp_round>=mp.rounds+1)?"Rematch":"Next round");
                else text[0]=0;
            }else if(i<mp_count()) mp_label(i,text,sizeof text); else text[0]=0;
            s=text;
        }else if (page == GUIDE) {
            int start = reader.pos[reader.depth], count = guide_count(&reader);
            if (i < 2 && start + i < count) {
                s = guide_label(&reader, start + i);
                if (strlen(s) > 24) {
                    snprintf(text, sizeof text, "%.21s...", s);
                    s = text;
                }
            }
            if (i == 2) s = start ? "Previous" : "Back";
            if (i == 3) s = start + 2 < count ? "Next" : "Back";
        } else if ((page == CHEATS && i < 3) || (page == MULTIPLIERS && i < 2) || page == GAMEPLAY) {
            const struct option *o = (page == CHEATS ? cheats : page == MULTIPLIERS ? multipliers : gameplay) + i;
            int value = rmc_int(o->section, o->key);
            if (page == MULTIPLIERS)
                snprintf(text, sizeof text, "%s x%d", o->label, value);
            else
                snprintf(text, sizeof text, "%s: %s", o->label,
                         page == GAMEPLAY && i == 1 ? (value ? "All" : "Menus") : (value ? "On" : "Off"));
            s = text;
        } else {
            s = page==HOME && extras ? (i<2 ? fixed[HOME][i+2] : "") : page == HOME && from_title ? (i < 3 ? fixed[HOME][i+1] : "") : fixed[page][i];
            /* The fourth row is Axel while his pack is installed; without it the row is "Settings", as before. */
            if (page == CHARACTER && (i < 3 || look_available(3))) {
                /* Axel with the chakram set: the row also names his weapon; confirming it while he is current switches it. */
                if (i == 3 && look_weapon_ready())
                    snprintf(text, sizeof text, "Axel: %s%s", look_weapon() ? "Chakrams" : "Keyblade",
                             look_current() == 3 ? " (current)" : "");
                else {
                    int current = look_current();
                    snprintf(text, sizeof text, "%s%s", characters[i],
                             (current == i || (i == 0 && current == 4)) ? " (current)" : "");
                }
                s = text;
            } else if (page == ROXAS_COSTUME && i < 2) {
                snprintf(text,sizeof text,"%s%s",fixed[page][i],look_current()==(i?4:0)?" (current)":"");
                s=text;
            } else if (page == DISPLAY) {
                /* the three title screens; a screen whose pack is missing is not offered */
                snprintf(text, sizeof text, "%s%s", screens[i], !title_screen_available(i) ? " -" :
                         title_screen() == i ? " (current)" : "");
                s = text;
            } else if (page == CONTROLLER && i < 3) {
                menu_pad_text(text, sizeof text, i);
                s = text;
            }
        }
        if (RMC_ROXAS_ONLY && page==HOME && !from_title && i==0) s="Roxas costume";
        if (!RMC_ROXAS_ONLY && page==MORE && i==3 && campaign_friends()) s="Co-op / PvP";
        if (page==NETWORK && i==friends_network_mode) {
            snprintf(text,sizeof text,"%s (current)",fixed[NETWORK][i]);
            s=text;
        }
        label(i, s);
    }
}
static const char *hint(void) {
    if (page == GUIDE) {
        static char caption[100];
        int cursor=(int)call4(0x2f7fb0, active_list, 0, 0, 0);
        int index=reader.pos[reader.depth]+cursor;
        if (cursor>=0 && cursor<2 && index<guide_count(&reader)) {
            const char *selected=guide_label(&reader,index);
            if (reader.depth==2 || strlen(selected)>24) return selected;
        }
        snprintf(caption, sizeof caption, "%s   %d / %d", guide_heading(&reader),
                 reader.pos[reader.depth]/2 + 1, (guide_count(&reader)+1)/2);
        return caption;
    }
    if (feedback)
        return feedback;
    if (page == CHARACTER || page == ROXAS_COSTUME) {
        const char *why = look_reason(!standalone);
        if (page == ROXAS_COSTUME)
            return why ? why : "Confirm to change Roxas costume";
        if (!why && look_current() == 3 && look_weapon_ready() &&
            (int)call4(0x2f7fb0, active_list, 0, 0, 0) == 3)
            return "Confirm to switch weapon: Keyblade / Chakrams";
        return why ? why : "Confirm to change character";
    }
    if (extras && page==HOME) return "Confirm to open settings";
    if (extras && page==CHEATS) return "Cancel selects, Confirm goes back";
    if (page == HOME)
        return "LB / F1 Guide - Confirm to select";
    if (page == CHEATS)
        return "LB / F1 Guide - Cancel selects, Confirm goes back";
    if (page == MORE)
        return "Confirm to open a page";
    if (page == ABOUT)
        return "Build information";
    if (page == DISPLAY)
        return "Title screen - R3 / F7 on the title cycles";
    if (page == MULTIPLIERS)
        return "Cancel selects, Confirm goes back";
    if (page == GAMEPLAY) {
        static const char *const hints[] = {"Next tutorial fight", "Applies to player names",
                                            "Next save list", "Other saves - Xion uses Sora moves"};
        unsigned row = (unsigned)call4(0x2f7fb0, active_list, 0, 0, 0);
        return row < 4 ? hints[row] : "Gameplay";
    }
    if (page == CONTROLLER)
        return "Use Steam Input for controller mapping";
    return "Roxas May Cry";
}
static void show_help(void) {
    static const char *const headings[] = {
        [HOME]="Settings", [MORE]="Settings", [CHARACTER]="Character", [CHEATS]="Cheats",
        [DISPLAY]="Display", [GAMEPLAY]="Gameplay", [CONTROLLER]="Controller", [ABOUT]="About",
        [NETWORK]="Co-op / PvP", [GUIDE]="Guide", [MULTIPLIERS]="Multipliers", [ROXAS_COSTUME]="Roxas"
    };
    char line[sizeof help];
    if(page==MULTIPLAYER && mp_outcome && !practice && mp.rounds && mp_round){
        snprintf(line,sizeof line,"Round %d/%d   Host - Guest   Score %d - %d   HP %d - %d",
                 mp_round,mp.rounds+1,mp_wins[0],mp_wins[1],mp_life[0],mp_life[1]);
        guest_score_changed=0;
    }else if(page==MULTIPLAYER){
        const char *tip="Select a row";
        if(mp.screen==MP_KEYS || mp.screen==MP_DIGIT) tip=mp.code;
        else if(!mp_outcome && (mp.screen==MP_PRACTICE || mp.screen==MP_GAUNTLET || mp.screen==MP_SETUP))
            tip="LB/RB or F1/F2: browse fighter";
        snprintf(line,sizeof line,"%s / %s",mp_heading(),feedback?feedback:tip);
    }else if(extras && (page==CHEATS || page==GUIDE || page==HOME)){
        const char *tabs=page==CHEATS?"(CHEATS)  GUIDE  SETTINGS":page==GUIDE?"CHEATS  (GUIDE)  SETTINGS":"CHEATS  GUIDE  (SETTINGS)";
        snprintf(line,sizeof line,"LB  %s  RB / %.76s",tabs,hint());
    }else if (page == STOCK || page == GUIDE) snprintf(line, sizeof line, "%s", hint());
    else snprintf(line, sizeof line, "%s / %s", headings[page], hint());
    menu_encode(help, line);
    call4(0x2fa1d0, 0x8000 | HELP_ID, 1, 0, 0);
}
static void enter(enum page next, int cursor) {
    if (RMC_ROXAS_ONLY && next==CHARACTER) next=ROXAS_COSTUME;
    page = next;
    wr16(active_list + 4, (next == ROXAS_COSTUME || (next == HOME && from_title)) ? 3 : 4);
    if (RMC_ROXAS_ONLY && (next==ROXAS_COSTUME || next==GAMEPLAY || next==DISPLAY))
        wr16(active_list+4,next==DISPLAY?1:3);
    if(next==HOME && extras) wr16(active_list+4,2);
    if(next==MULTIPLAYER) wr16(active_list+4,mp_outcome?2:mp_count());
    if (next == STOCK)
        for (int i = 0; i < 4; i++)
            wr64(widget(active_list, i) + 0x1f8, saved[i]);
    else
        draw_page();
    call5(0x2f8c90, active_list, cursor, 1, 0, 2);
}
static u64 build(u64 a, u64 b, u64 c, u64 d) {
    u64 result = orig_build(a, b, c, d);
    if (rd32(data_at(0x900724)) != 3)
        return result;
    active_list = rd64(data_at(0xbef650));
    stock_rows = rd16(active_list + 4);
    if (stock_rows != 2 && stock_rows != 3)
        rmc_fail("Unexpected save menu row count");
    typedef void (*Row)(u64, int, int, int, u64, int, u64, u64);
    Row add = (Row)rmc_site(0x2f8e20);
    for (int i = stock_rows; i < 4; i++) {
        menu_encode(extra, RMC_ROXAS_ONLY ? "Roxas costume" : "Change Character");
        add(active_list, i, 0, 0, rd64(data_at(0xbef680)), 0x8000 | EXTRA_ID, data_at(0x5ba580),
            data_at(0x5ba580) + 8);
        call4(0x2f8db0, active_list, i, 0, UINT32_MAX);
        u64 w = widget(active_list, i);
        call4(0x166ba0, w, 0, 0, 0);
        call4(0x1672c0, w, 0, 0, 0);
    }
    static unsigned char root_labels[2][32];
    menu_encode(root_labels[0], RMC_ROXAS_ONLY ? "Roxas costume" : "Change Character");
    menu_encode(root_labels[1], "Roxas May Cry");
    for (int i = stock_rows; i < 4; i++)
        wr64(widget(active_list, i) + 0x1f8, (u64)root_labels[i - stock_rows]);
    for (int i = 0; i < 4; i++)
        saved[i] = rd64(widget(active_list, i) + 0x1f8);
    feedback = NULL;
    if (!standalone) look_save_open();
    reader=(struct guide_view){0};
    enter(mp_direct ? MULTIPLAYER : direct_guide ? GUIDE : direct_cheats ? CHEATS : standalone ? HOME : STOCK, 0);
    return result;
}
static u64 help_update(u64 a, u64 b, u64 c, u64 d) {
    if (active_list && active_list == rd64(data_at(0xbef650)) && rd32(data_at(0x900724)) == 3 &&
        !call4(0x2f5f30, 0, 0, 0, 0) &&
        (page != STOCK || (int)call4(0x2f7fb0, active_list, 0, 0, 0) >= stock_rows)) {
        show_help();
        return 0;
    }
    return orig_help(a, b, c, d);
}
static int change_value(const struct option *o) {
    int value = rmc_int(o->section, o->key);
    if (page == MULTIPLIERS) {
        static const int steps[] = {1, 2, 3, 5, 10, 1};
        for (int i = 0; i < 5; i++)
            if (value == steps[i]) {
                value = steps[i + 1];
                break;
            }
    } else
        value = !value;
    return settings_store(o->section, o->key, value);
}
static void return_to_parent(void) {
    switch (page) {
    case MULTIPLIERS: enter(CHEATS, 3); break;
    case ROXAS_COSTUME: enter(RMC_ROXAS_ONLY ? (standalone ? HOME : STOCK) : CHARACTER, 0); break;
    case NETWORK: enter(MORE, 3); break;
    case DISPLAY: enter(MORE, 0); break;
    case GAMEPLAY: enter(MORE, 1); break;
    case ABOUT: enter(MORE, 2); break;
    case MORE: enter(HOME, extras ? 1 : from_title ? 2 : 3); break;
    case CONTROLLER: enter(HOME, extras ? 0 : from_title ? 1 : 2); break;
    case CHEATS: enter(HOME, from_title ? 0 : 1); break;
    case HOME: enter(STOCK, 3); break;
    case CHARACTER:
        if (standalone) enter(HOME, 0);
        else enter(STOCK, stock_rows);
        break;
    default: break;
    }
}
static int select_row(int row) {
    if (row == -1 || (row < 0 && row != -2 && row != -4))
        return row;
    if (row >= 4)
        return -1;
    if (RMC_ROXAS_ONLY && ((page==GAMEPLAY && row==3) || (page==DISPLAY && row>0) ||
        (page==CHARACTER && (row==1 || row==2)))) return -1;
    feedback = NULL;
    if (page == STOCK) {
        if (row < stock_rows)
            return row;
        enter(row == stock_rows ? CHARACTER : HOME, 0);
    }else if(page==MULTIPLAYER){
        if(mp_outcome){
            if(row<0){wr8(data_at(0xabac5a),1);return -2;}
            if(gauntlet_stage && row==1){
                if(mp_outcome==3){
                    gauntlet_next=solo_riku?gauntlet_stage:1;
                    if(!solo_riku) gauntlet_carry=GAUNTLET_MAX_HP;
                }else if(gauntlet_stage<GAUNTLET_STAGES){
                    gauntlet_next=gauntlet_stage+1;
                    gauntlet_carry=mp_life[0]+GAUNTLET_HEAL;
                    if(gauntlet_carry>gauntlet_max_hp()) gauntlet_carry=gauntlet_max_hp();
                }else gauntlet_next=0;
                wr8(data_at(0xabac5a),1);return -2;
            }
            if(!mp_joined && row==1){mp_next_round();return -2;}
            return -1;
        }
        if(row<0){if(!mp_back()) return -2;}
        else if(row>=mp_count()) return -1;
        else{
            mp_refresh_fighters();
            enum mp_page from=mp.screen;
            enum mp_action action=mp_select(row);
#ifdef _WIN32
            if(action==MP_CREATE){
                unsigned char bytes[8];
                if(BCryptGenRandom(NULL,bytes,sizeof bytes,BCRYPT_USE_SYSTEM_PREFERRED_RNG)) feedback="Invite unavailable";
                else{
                    mp.axel_host_chakrams=!mp.coop && mp.fighter==2 && look_weapon() &&
                        look_axel_arena_chakrams_ready();
                    mp_invite(bytes);
                }
            }else if(action==MP_CONNECT){
                int guest=mp.screen==MP_JOIN;
                struct mp_settings before_join=mp;
                mp_local=mp.fighter;
                if(guest && !mp_decode()) feedback="Invalid invite";
                else if((guest || mp.screen==MP_HOST) && mp.axel_host_chakrams &&
                        !look_axel_arena_chakrams_ready()) feedback="Axel chakram set missing";
                else if(mp.screen==MP_OPTIONS && (mp.fighter==MP_SORA || mp.cpu==MP_SORA) && !mp_sora_ready) feedback="Missing Sora Practice data";
                else if(mp.screen==MP_OPTIONS && mp.cpu==MP_KAIRI && !mp_kairi_versus_ready()) feedback="Missing Kairi companion data";
                else if(mp.screen==MP_OPTIONS && !mp_riku_practice_models_ready()) feedback="Missing Riku Practice data";
                else if((guest || mp.screen==MP_HOST) && !mp.coop && (mp.fighter==MP_SORA || mp_local==MP_SORA) &&
                        !mp_sora_versus_ready()) feedback="Missing Sora Versus data";
                else if((guest || mp.screen==MP_HOST) && !mp.coop && (mp_local==MP_KAIRI || mp.fighter==MP_KAIRI) &&
                        !mp_kairi_versus_ready()) feedback="Missing Kairi Versus data";
                else{
                    int offline=mp.screen==MP_OPTIONS || mp.screen==MP_GAUNTLET || mp.screen==MP_SOLO;
                    if(guest) mp.riku_look[1]=before_join.riku_look[0];
                    if(!offline && !mp.coop){
                        if(!mp_load_network_fighter(0,mp.fighter,mp.riku_look[0]) ||
                           !mp_load_network_fighter(1,guest?mp_local:0,mp.riku_look[1]))
                            feedback="Missing Versus fighter data";
                    }
                    if(!feedback && (guest || !mp.coop)){
                        FILE *f=open_packed("arena-start.bin");
                        int ok=f && fread(arena_start,1,sizeof arena_start,f)==sizeof arena_start && fgetc(f)==EOF;
                        if(f) fclose(f);
                        if(ok){
                            unsigned crc=rd32(data_at(0x745170));
                            ok=!!(call4(0x2ecc00,(uintptr_t)arena_start,0,0,0)&255);
                            wr32(data_at(0x745170),crc);
                        }
                        if(!ok || memcmp(arena_start,"KH2J\x3a\0\0\0",8)) feedback="Invalid arena data";
                    }
                    if(!feedback && !offline && !coop_menu_start(mp.code,guest,mp.coop)) feedback="Relay unavailable";
                    if(!feedback && mp.screen==MP_OPTIONS &&
                       (!roster_load(0,mp.fighter) || !roster_load(1,mp.cpu)))feedback="Missing fighter data";
                    if(!feedback && mp.screen==MP_SOLO){
                        if(!(mp_riku_practice_ready[0]&mp_riku_look_bit(mp.solo_look)) ||
                           !roster_load(0,MP_RIKU) || !roster[0].shared_riku) feedback="Missing Solo Riku data";
                        else if(!mp_is_bar("obj/AG_N_EX820_BTL.mdlx") || !mp_is_bar("obj/AR_N_EX820_BTL.mset") ||
                                !roster_load(1,SOLO_ROXAS)) feedback="Missing Solo Roxas data";
                    }
                    if(!feedback && (mp.screen==MP_GAUNTLET || mp.screen==MP_SOLO)){
                        pre_gauntlet=mp; gauntlet_start(1,mp.screen==MP_SOLO?SOLO_RIKU_HP:GAUNTLET_MAX_HP);return -2;
                    }
                    if(!feedback){practice=mp.screen==MP_OPTIONS;pc_session=1;mp_joined=guest;mp_room=0;mp_partner=practice?mp.cpu:-1;host_next_round=guest_round_hp=mp_seen_field=mp_notice=mp_outcome=mp_round=0;mp_until=0;mp_wins[0]=mp_wins[1]=0;mp_departure=1;pc_arena=!mp.coop;return -2;}
                }
                if(guest) mp=before_join;
            }
#else
            (void)action;
#endif
            if(mp.screen==from){enter(MULTIPLAYER,row);return -1;}
        }
        enter(MULTIPLAYER,0);
    } else if (page == GUIDE) {
        int *start = &reader.pos[reader.depth], count = guide_count(&reader);
        if (row < 0 || (row == 2 && !*start) || (row == 3 && *start + 2 >= count)) {
            if (reader.depth) --reader.depth;
            else if (direct_guide || extras) return row < 0 ? row : -2;
            else enter(guide_parent, guide_return_row);
        } else if (row == 2) *start -= 2;
        else if (row == 3) *start += 2;
        else if (*start + row < count) guide_select(&reader, *start + row);
        if (page == GUIDE) enter(GUIDE, 0);
    } else if (row < 0) {
        if ((page == HOME && standalone) || (page == CHEATS && (extras || direct_cheats)))
            return row;
        return_to_parent();
    } else if (page == HOME || page == MORE) {
        static const enum page links[][4] = {{CHARACTER, CHEATS, CONTROLLER, MORE},
                                             {DISPLAY, GAMEPLAY, ABOUT, HOME}};
        if (page==HOME && from_title) { row+=extras?2:1; if(row>3) return -1; }
        if (!RMC_ROXAS_ONLY && page==MORE && row==3 && campaign_friends()) enter(NETWORK,friends_network_mode);
        else if (page==MORE && row==3) return_to_parent();
        else enter(links[page == MORE][row], 0);
    } else if (page==NETWORK) {
        if (RMC_ROXAS_ONLY || !campaign_friends() || row==3) enter(MORE,3);
        else friends_network_mode=row;
    } else if (page == CHARACTER) {
        if (row==0 && look_available(4)) enter(ROXAS_COSTUME,look_current()==4);
        else if (row == 3 && !look_available(3))
            enter(HOME, 0);
        else if (row == 3 && look_current() == 3 && look_weapon_ready())
            feedback = look_weapon_set(!look_weapon(), !standalone);
        else
            feedback = look_request(row, !standalone);
    } else if (page == ROXAS_COSTUME) {
        if(row<2) feedback=look_request(row?4:0,!standalone);
        else enter(RMC_ROXAS_ONLY ? (standalone ? HOME : STOCK) : CHARACTER,0);
    } else if (page == CHEATS && row == 3) {
        enter(MULTIPLIERS, 0);
    } else if (page == MULTIPLIERS && row == 3) {
        guide_parent=page; guide_return_row=row;
        reader=(struct guide_view){0};
        enter(GUIDE, 0);
    } else if (page == MULTIPLIERS && row >= 2) {
        enter(CHEATS, 3);
    } else if (page == CHEATS || page == GAMEPLAY || page == MULTIPLIERS) {
        if (!change_value((page == CHEATS ? cheats : page == MULTIPLIERS ? multipliers : gameplay) + row))
            feedback = "Could not save rmc.ini";
    } else if (page == DISPLAY) {
        if (!title_screen_available(row))
            feedback = "Missing character pack";
        else if (!title_screen_select(row))
            feedback = "Could not save rmc.ini";
    } else if (row == 3)
        return_to_parent();
    call4(0x2eb740, row < 0 ? 3 : 2, 1, 0, 0);
    if (page != STOCK) {
        draw_page();
        show_help();
    }
    return -1;
}
/* Save-list action 4 returns the selected row. Action 8 returns -2. */
static int menu_selection(int row) {
    if (page == CHEATS || page == MULTIPLIERS || page == GUIDE || page==MULTIPLAYER) {
        if (row >= 0) return -2;
        if (row == -2) return (int)call4(0x2f7fb0, active_list, 0, 0, 0);
    }
    return row;
}
static int switch_extras_tab(int forward){
    static const enum page tabs[]={CHEATS, GUIDE, HOME};
    for(int i=0;extras && i<3;i++){
        if(page!=tabs[i]) continue;
        enter(tabs[(i+(forward?1:2))%3],0);
        call4(0x2eb740,1,1,0,0);
        show_help();
        return 1;
    }
    return 0;
}
static u64 input(u64 list, u64 b, u64 c, u64 d) {
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    int row = (int)orig_input(list, b, c, d);
    if(mp_joined && mp_notice && !mp_outcome && page==MULTIPLAYER && list==active_list){mp_notice=0;return (u32)-2;}
    if (caller != data_at(0x2e9ebf) || list != active_list || rd32(data_at(0x900724)) != 3)
        return (u32)row;
    if(page==MULTIPLAYER && mp_outcome && mp_joined && guest_score_changed){
        guest_score_changed=0;
        draw_page();
        show_help();
    }
    int guide_key=menu_buttons()==0x100 || menu_key(3);
    int press=guide_key && !guide_held;
    guide_held=guide_key;
    static int right_held;
    int right=menu_buttons()==0x200 || menu_key(1);
    int forward=right && !right_held;
    right_held=right;
    if(page==MULTIPLAYER && !mp_outcome && (press!=forward) && row==-1){
        int cursor=(int)call4(0x2f7fb0,active_list,0,0,0);
        mp_refresh_fighters();
        if(mp_browse_fighter(cursor,forward?1:-1)){
            feedback=NULL;
            enter(MULTIPLAYER,cursor);
            show_help();
            call4(0x2eb740,1,1,0,0);
            return (u32)-1;
        }
    }
    if((press || forward) && switch_extras_tab(forward)) return (u32)-1;
    if (press && (page==HOME || page==CHEATS)) {
        guide_parent=page;
        guide_return_row=(int)call4(0x2f7fb0, active_list, 0, 0, 0);
        direct_guide=0;
        reader=(struct guide_view){0};
        enter(GUIDE, 0);
        call4(0x2eb740, 2, 1, 0, 0);
        show_help();
        return (u32)-1;
    }
    if (page == CONTROLLER && row == -1)
        draw_page();
    return (u32)select_row(menu_selection(row));
}
static Fn4 orig_start_task,orig_draw_pass;
static u64 start_task;
static int clean_camp_frame;

static u64 start_loop(u64 task,u64 b,u64 c,u64 d) {
    start_task=task;
    u64 result=orig_start_task(task,b,c,d);
    start_task=0;
    return result;
}

/* owner 2026-11-25: the HP gauge and its ring above Axel's HUD portrait (the iOS port's runtime/aspect.c
 * kh_hud_order_apply does the same).  The dk loop draws a pass in list order, and the player gauge's face dk::FACE
 * is drawn after the HP bar dk::GAUGE_ONE and its ring dk::CIRCLE_MASK / dk::SECTOR_MASK (all dk group 3), so Axel's
 * hair covers the HP arc.  For the Axel look only, the face is relinked in front of the first gauge piece just before
 * the pass and the three links are put back after it; every other look never reads the list.  List as in the clean-camp
 * walk above: [task+0x18] manager, [manager+0x18] first object (no id names it), [obj+0xc] next id, 0 = end. */
#define RMC_VT(rva)   ((u64)(uintptr_t)rmc_base+(u64)(rva))   /* the loader's image base (rmc.h), not a fixed address */
#define RMC_VT_FACE   RMC_VT(0x5b2048u)   /* dk::FACE: the portrait */
#define RMC_VT_CIRCLE RMC_VT(0x5b2018u)   /* dk::CIRCLE_MASK: the face ring */
#define RMC_VT_GAUGE  RMC_VT(0x5b2078u)   /* dk::GAUGE_ONE: the HP / MP / Drive bars */
#define RMC_VT_SECTOR RMC_VT(0x5b1fe8u)   /* dk::SECTOR_MASK: a mask quad of the face gauge */
#define RMC_HUD_MAX 256
static int gauge_piece(u64 vt) { return vt==RMC_VT_GAUGE || vt==RMC_VT_CIRCLE || vt==RMC_VT_SECTOR; }
/* undo[n] = {node, the +0xc id it had}; returns the number of links written (0 = the list was not touched) */
static int hud_order_axel(u64 task,u64 undo[3][2]) {
    int nundo=0;
    if (look_current()!=3) return 0;                       /* the Axel look only */
    u64 manager=rd64(task+0x18); if (!manager) return 0;
    u64 head=rd64(manager+0x18); if (!head) return 0;
    u64 obj[RMC_HUD_MAX]; u32 inid[RMC_HUD_MAX]; int n=0;
    for (u64 o=head,id=0;o && n<RMC_HUD_MAX;) {
        obj[n]=o; inid[n]=id; ++n;
        u32 next=rd32(o+0xc); if (!next) break;
        u64 nx=call4(0x4ad270,next,0,0,0); if (nx==o) return 0;
        o=nx; id=next;
    }
    int f=-1,g=-1;
    for (int i=0;i<n;++i) {
        u64 vt=rd64(obj[i]); u32 group=rd32(obj[i]+0x14);
        if (group!=3) continue;                            /* the player gauges only (party: groups 4 / 5) */
        if (vt==RMC_VT_FACE) { if (f<0) f=i; }
        else if (gauge_piece(vt)) { if (g<0) g=i; }
    }
    if (f<0 || g<1 || f<g) return 0;                       /* the face already first, or the first object has no id */
    u32 fid=inid[f], gid=inid[g], fnext=rd32(obj[f]+0xc);
    int fprev=f-1, gprev=g-1;
    undo[0][0]=obj[gprev]; undo[0][1]=rd32(obj[gprev]+0xc); nundo=1;
    wr32(obj[gprev]+0xc,fid);
    undo[1][0]=obj[f]; undo[1][1]=fnext; nundo=2;
    wr32(obj[f]+0xc,gid);
    undo[2][0]=obj[fprev]; undo[2][1]=rd32(obj[fprev]+0xc); nundo=3;
    wr32(obj[fprev]+0xc,fnext);
    return nundo;
}

/* Each frame rebuilds this draw queue after updating the permanent DK objects. */
static u64 draw_pass(u64 task,u64 b,u64 c,u64 d) {
    if (clean_camp_frame) {
        u64 manager=rd64(task+0x18),prev=0;
        for (u64 obj=rd64(manager+0x18);obj;) {
            u32 next=rd32(obj+0xc),group=rd32(obj+0x14);
            u64 following=call4(0x4ad270,next,0,0,0);
            if (group==1 || group==2) {
                if (prev) wr32(prev+0xc,next);
                else wr64(manager+0x18,following);
            } else prev=obj;
            obj=following;
        }
    }
    u64 undo[3][2]; int nundo=hud_order_axel(task,undo);
    u64 result=orig_draw_pass(task,b,c,d);
    while (nundo) { --nundo; wr32(undo[nundo][0]+0xc,(u32)undo[nundo][1]); }
    return result;
}
static u64 open_menu(u64 id, u64 mode, u64 c, u64 d) {
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    if (caller == data_at(0x15731e) && !id && ((menu_buttons() & 0x40) || menu_key(0))) {
        opening = 1;
        id = 1;
        mode = 0;
    }
    if (caller==data_at(0x15731e) && !id && start_task) {
        clean_camp_frame=1;
        call4(0x150060,start_task,0,0,0);
        clean_camp_frame=0;
    }
    campaign_handback();
    standalone = opening && id == 1;
    from_title = standalone && opening >= 2;
    direct_cheats = standalone && opening == 3;
    direct_guide = standalone && opening == 4;
    extras=title_has_extras() && (direct_cheats || direct_guide);
    mp_direct=standalone && opening==5;
    if(mp_direct){
        mp.screen=MP_VERSUS;
        if(!mp_outcome) mp.coop=0;
    }
    opening = 0;
    active_list = 0;
    page = STOCK;
    return orig_open(id, mode, c, d);
}
static void mp_return_to_title(void){
    int next=gauntlet_next,hp=gauntlet_carry;
    mp_cleanup();
    if(next) gauntlet_start(next,hp);
}
static Fn4 orig_theater_refresh;
static u64 title_rows(u64 a,u64 b,u64 c,u64 d){
    (void)a; (void)b; (void)c; (void)d;
    wr8(data_at(0xb0d54d),title_prepared_rows()>=4);
    return 0;
}
static Fn4 original_cursor_group;
static u64 cursor_group(u64 a,u64 b,u64 c,u64 d){
    if(title_prepared_rows()==5 && rd32(data_at(0xb1d5e4))==4) return 0;
    return original_cursor_group(a,b,c,d);
}
static u64 title(u64 a, u64 b, u64 c, u64 d) {
    static int held, art_held;
    unsigned buttons=menu_buttons();
    /* R3 alone (XInput right thumb, 0x0080) or F7 on the title's list cycles the title screen; the screens layout
     * shows it at once (logo.c draw_layout), the per-screen aliases at the next title load */
    int art=buttons==0x80 || menu_key(2);
    if (art && !art_held && !rd8(data_at(0x9006b0)) && !rd32(data_at(0xb1d5ec)) &&
        rd64(data_at(0xb1d5d8)))
        title_screen_cycle();
    art_held=art;
    int key = (buttons & 0x200) || menu_key(1);
    int press = key && !held;
    held = key;
    int menu_up = !rd8(data_at(0x9006b0)) && !rd32(data_at(0xb1d5ec)) && rd64(data_at(0xb1d5d8));
    int prepared=title_prepared_rows();
    if(menu_up && mp_seen_field) mp_return_to_title();
    if(menu_up && (prepared==5 || title_has_extras())){
        wr32(data_at(0xb1d5f0),prepared);
        if(mp_departure){
            if(rd8(data_at(0xbf31a8))&8){mp_cleanup();return 0;}
            wr32(data_at(0xb1d5f4),0);
            if(!mp.coop && ((!mp_joined && mp_partner<0) || (mp_joined && !mp_room))) return 0;
            if(mp.coop && mp_joined && !mp_room) return 0;
            mp_departure=0;

            uintptr_t save=data_at(0x9a98b0);

            int partner=mp.coop?1:mp_joined?mp_local:mp_partner;
            uintptr_t row=call4(0x3e0f10,mp.coop?0x5d:0x5c,0,0,0);
            uintptr_t ally=call4(0x3e0f10,0x63,0,0,0),model=call4(0x3e0f10,partner==0?0xa41:0x428,0,0,0);
            int axel_guest=!mp.coop && !practice && partner==2;
            int sora_guest=!mp.coop && partner==MP_SORA;
            uintptr_t blade_row=axel_guest?call4(0x3e0f10,0x872,0,0,0):0;
            uintptr_t sora_row=sora_guest?call4(0x3e0f10,0x54,0,0,0):0;
            if(!row || !ally || !model || (axel_guest && !blade_row) || (sora_guest && !sora_row)){mp_cleanup();return 0;}
            if(gauntlet_partner_hp){
                gauntlet_partner_slot=call4(0x3e0f10,practice_boss[12],0,0,0);
                if(!gauntlet_partner_slot){mp_cleanup();return 0;}
            }
            mp_slot=row;memcpy(mp_old_row,(void *)row,96);
            memcpy((void *)(row+4),(void *)(ally+4),92);
            memcpy((void *)(row+8),(void *)(model+8),64);
            memcpy((void *)(row+88),(void *)(model+88),8);
            if(practice && mp_is_boss(partner)){
                int profiled=0,shared_riku=0;
#ifdef _WIN32
                profiled=(!gauntlet_stage || solo_final()) && roster_profile_controlled(1);
                shared_riku=profiled && roster[1].shared_riku;
#endif
                if(mp.level && !profiled){
                    uintptr_t boss=call4(0x3e0f10,practice_boss[partner],0,0,0);
                    if(!boss){mp_cleanup();return 0;}
                    memcpy((void *)(row+4),(void *)(boss+4),92);
                }else{
                    if(shared_riku) mp_riku_bank(row,1);
                    else mp_boss_bank(row,partner,1);
                }
            }
            int network_boss=!mp.coop && !practice && (mp.fighter==MP_RIKU || mp.fighter==MP_LARXENE);
            if((practice && mp_is_boss(mp.fighter)) || (!mp.coop && mp.fighter==MP_SORA) || network_boss){
                practice_player=call4(0x3e0f10,0x54,0,0,0);
                if(!practice_player){mp_cleanup();return 0;}
                memcpy(practice_names,(void *)(practice_player+8),64);
                int shared=network_boss && mp.fighter==MP_RIKU;
#ifdef _WIN32
                shared|=roster[0].shared_riku;
#endif
                mp_player_bank(practice_player,mp.fighter,shared);
            }
            if(partner==2) snprintf((char *)(row+8),32,"MP_AXEL_RTN");
            if(axel_guest) mp_axel_guest_banks(row,blade_row);
            if(!mp.coop && partner==MP_KAIRI) mp_kairi_guest_bank(row);
            if(!mp.coop && !practice && partner==MP_RIKU) mp_riku_bank(row,1);
            if(!mp.coop && !practice && partner==MP_LARXENE) mp_boss_bank(row,partner,1);
            if(sora_guest) mp_sora_guest_bank(row,sora_row);
            look_sora_guest_weapon(sora_guest);

            if(mp.coop && !mp_joined){
                wr32(data_at(0xb1d5e4),1);wr8(data_at(0xbf31a8),4);return orig_title(a,b,c,d);
            }
            memcpy((void *)save,arena_start,sizeof arena_start);
            if(gauntlet_stage) gauntlet_seed(save);
            wr16(save+12,mp.coop?mp_room:mp_places[mp.arena]);
            look_reset();
            int look=mp.fighter==MP_KAIRI?5:mp.fighter==2?3:mp.fighter==1?1:0;
            wr32(save+0x419c,0x46410000u|(look<<9));
            if(rmc_versus_axel_chakrams()) look_refresh_weapon();
            call4(0x3a05f0,0,0,0,0);call4(0x2e5000,0,0,0,0);
            wr32(data_at(0xb1d5e0),1);
            wr32(rd64(data_at(0x79cf00))+0x27c,1);
            uintptr_t layout=rd64(data_at(0xb1d5d0));
            ((Fn4)rd64(rd64(layout)+0x20))(layout,0,0,0);
            return 1;
        }
    }
    unsigned mapped=prepared && menu_up ? rd8(data_at(0xbf31a8)) : 0;
    unsigned cursor=rd32(data_at(0xb1d5e4));
    int picked=prepared && menu_up && rd32(data_at(0xb1d5f0))==(unsigned)prepared &&
        cursor>=2 && cursor<(unsigned)prepared && (mapped & 0x34)==4;
    int guide_key = buttons == 0x100 || menu_key(3);
    int guide_press = menu_up && guide_key && !guide_held;
    guide_held = guide_key;
    if ((press && menu_up) || picked || guide_press) {
        if(picked){
            call4(0x101f60,0,0,0,0);
            call4(0x2eb740,8,1,0,0);
        }
        if(picked && title_has_extras()) opening=cursor==2?5:3;
        else opening = picked && cursor==4 ? 5 : guide_press || (picked && cursor==3) ? 4 : picked ? 3 : 2;
        call4(0x2e4950, 1, 0, 0, 0);
        return 0;
    }
    u64 result=orig_title(a,b,c,d);
    if(prepared==5 && rd32(data_at(0xb1d5e4))==4) wr32(data_at(0xb1d5e8),4);
    return result;
}
static void mp_cleanup(void){
    mp_reset_host_defense();
    look_sora_guest_weapon(0);
    mp_restore_blade_names();
    if(mp_slot && mp_slot==call4(0x3e0f10,mp.coop?0x5d:0x5c,0,0,0))
        memcpy((void *)mp_slot,mp_old_row,96);
    if(practice_player){memcpy((void *)(practice_player+8),practice_names,64);practice_player=0;}
#ifdef _WIN32
    if(solo_riku) roster[0].actor=roster[1].actor=0;
#endif
    if(gauntlet_stage) mp=pre_gauntlet;
    restore_practice_selection();
    gauntlet_stage=gauntlet_next=gauntlet_partner_hp=solo_riku=0;
    gauntlet_partner=gauntlet_partner_slot=0;
    host_next_round=guest_score_changed=mp_round=0;
    mp_until=0;
    practice=practice_reset=0;practice_cpu=0;mp_slot=0;
    round_paused_at=0;
    pc_session=mp_seen_field=pc_arena=mp_outcome=mp_notice=mp_departure=0;
#ifdef _WIN32
    practice_reset_mark.saved=0;
    practice_dummy_jump_frame=0;
    extern void coop_menu_close(void);
    coop_menu_close();
#endif
}
#ifdef _WIN32
void practice_companion(uintptr_t,uintptr_t,int,int);
static void practice_track_player_defense(u64 host,u64 frame,int custom,int focused){
    if(!focused){
        practice_defense_clear();
        return;
    }
    if(custom){
        const RFighter *f=&roster[0];
        char action=0;
        unsigned window=0;
        if(f->bank==R_GUARD && frame<f->guard_until){
            action='G';
            window=f->shared_riku?ARENA_RIKU_GUARD_FRAMES:ARENA_GUARD_FRAMES;
        }else if(f->bank==R_DODGE && f->reversing && frame<f->until){
            action='V';
            window=ARENA_REVERSAL_FRAMES;
        }
        practice_defense_sample(host,f->start==frame?action:0,window);
    }else{
        char action=0;
        if(host_defense.guard && host_defense.guard_rearm==ARENA_GUARD_REARM) action='G';
        if(host_defense.reversal && host_defense.reversal_rearm==ARENA_REVERSAL_REARM) action='V';
        practice_defense_sample(host,action,host_defense.guard+host_defense.reversal);
    }
}
static void mp_release_stock_defense_pose(uintptr_t actor){
    if(host_defense.actor==actor && host_defense.motion && rd32(actor+0x184)==host_defense.motion)
        ((void (*)(u64,int,float,float))rmc_site(0x3c8cd0))(actor+0x158,0,0.f,0.f);
    host_defense.motion=0;
}

static void mp_stock_host_defense(uintptr_t host,uintptr_t guest,XINPUT_GAMEPAD pad,int focused){
    if(host_defense.actor!=host){
        mp_reset_host_defense();
        host_defense.actor=host;
    }
    unsigned motion=rd32(host+0x184),flags=rd32(host+0x18c);
    if(host_defense.dash_frames) --host_defense.dash_frames;
    if(host_defense.dash_rearm) --host_defense.dash_rearm;
    if(host_defense.motion && motion!=host_defense.motion &&
       ((motion>=10 && motion<=19 && !(flags&4)) || (flags&0x40))){
        host_defense.guard=host_defense.reversal=host_defense.dash_frames=0;
    }
    int locked=mp_pc_guard_recoiling(0) || ((host_defense.dash_pending || ((pad.wButtons&0x4000) && !host_defense.square_held)) &&
        ((((motion>=10 && motion<=19) || motion==42) && !(flags&4)) ||
         (flags&0x40) || (u8)call4(0x3ba9a0,host,0,0,0) ||
         (motion>=600 && motion<888 && rd64(host+0x4b0))));
    char action=mp_host_defense_sample(pad.wButtons,pad.bRightTrigger,locked || host_defense.dash_frames,focused);
    if(!host_defense.guard && !host_defense.reversal && !host_defense.dash_frames) mp_release_stock_defense_pose(host);
    if(mp_stock_dash_begin(host,guest,locked || (pad.wButtons&0x4100))) action='H';
    if(!action) return;
    roster_face(host,guest);
    unsigned slot=action=='H'?8:mp.fighter==0?0:692;
    if(action=='V'){
        float x=roster_float(host+0x670),z=roster_float(host+0x678);
        float dx=x-roster_float(guest+0x670),dz=z-roster_float(guest+0x678);
        float heading=arena_reversal_heading(dx,dz,roster_float(host+0x68c));
        if(!isfinite(x) || !isfinite(z) || !isfinite(heading)){
            host_defense.reversal=0;
            return;
        }
        host_defense.path=arena_reversal_path(x,z,heading);
        slot=mp.fighter==0?696:814;
    }
    uintptr_t bank=rd64(host+0x158);
    host_defense.motion=0;
    if(slot && bank && call4(0x40d7a0,bank,slot,0,0)){
        ((void (*)(u64,int,float,float))rmc_site(0x3c8cd0))(host+0x158,slot,0.f,0.f);
        host_defense.motion=slot;
    }else if(action=='V') host_defense.reversal=0;
    else if(action=='H') host_defense.dash_frames=0;
}
void mp_pc_roster_input(uintptr_t host,uintptr_t guest,int key){
    static u64 frame;
    if(!network_roster_active() || !host || !guest) return;
    ++frame;
    XINPUT_GAMEPAD pad={0};
    int focused=game_window_focused();
    if(focused){pad=read_pad();arena_keyboard(&pad);}
    else{
        host_defense.dash_pending=0;
        host_defense.attack_buffer_until=host_defense.attack_pulse_until=0;
    }
    if(roster_profile_controlled(0)){
        if(host_defense.actor) mp_reset_host_defense();
        if(roster[0].actor!=host) network_host_input.square=network_host_input.face_held=0;
        roster_step(0,host,guest,roster_input_key(pad,&network_host_input,focused),frame);
    }else mp_stock_host_defense(host,guest,pad,focused);
    if(roster_profile_controlled(1)) roster_step(1,guest,host,key,frame);
}
int practice_mp(void){return practice && (mp.unlimited&2);}
static uintptr_t practice_boss_actor(uintptr_t slot){
    uintptr_t actor=rd64(data_at(0x2a171c8));
    for(int k=0;actor && k<512;k++){
        if(practice_live(actor) && call4(0x4ad270,rd32(actor+8),0,0,0)==slot) return actor;
        u32 next=rd32(actor+0xa90);
        actor=next?call4(0x4ad270,next,0,0,0):0;
    }
    return 0;
}
static void gauntlet_frame(uintptr_t host,unsigned long long now){
    if(!practice_live(host)){
        mp_round_clock(now,0);
        return;
    }
    int first=!mp_until;
    if(solo_final()){
        practice_cpu=rd64(data_at(0x2a239b0));
        if(practice_cpu==host || !practice_live(practice_cpu)) practice_cpu=0;
    }else practice_cpu=(first || mp_life[1])?practice_boss_actor(mp_slot):0;
    gauntlet_partner=gauntlet_partner_hp?practice_boss_actor(gauntlet_partner_slot):0;
    if(first && (!practice_cpu || (gauntlet_partner_hp && !gauntlet_partner))) return;
    uintptr_t target=mp_stock_defense_target();
    if(!target && mp_life[0]>0 && (mp_life[1]>0 || gauntlet_partner_hp>0)){
        mp_round_clock(now,0);
        return;
    }
    if(first){
        static const float starts[3][3][3]={
            {{-1475,-12,-1050},{-500,-7,-1050}},
            {{-1500,-12,100},{-300,-12,100}},
            {{-1460,-12,-820},{-1000,-12,-1050},{-1350,-12,-600}}
        };
        static const float final_duel[2][3]={{-700,-12,-380},{170,-12,-380}};
        const float (*at)[3]=solo_final()?final_duel:starts[gauntlet_stage-1];
        if(solo_riku){
            practice_input=(struct roster_input){0};
            roster_suspend_input(&practice_input);
            for(int i=0;i<2;i++) roster[i].actor=roster[i].next_limit=roster[i].combo=0;
        }
        memcpy((void *)(host+0x670),at[0],12);
        memcpy((void *)(practice_cpu+0x670),at[1],12);
        roster_face(host,practice_cpu);roster_face(practice_cpu,host);
        if(gauntlet_partner){memcpy((void *)(gauntlet_partner+0x670),at[2],12);roster_face(gauntlet_partner,host);}
    }
    mp_round_clock(now,1);
    arena_gauge(rd64(host+0x5c0),mp_life[0],gauntlet_max_hp());
    if(practice_cpu) arena_gauge(rd64(practice_cpu+0x5c0),mp_life[1],gauntlet_enemy_hp());
    if(gauntlet_partner) arena_gauge(rd64(gauntlet_partner+0x5c0),gauntlet_partner_hp,GAUNTLET_PARTNER_HP);
    if(mp_outcome || !target) return;
    int focused=game_window_focused();
    if(!focused) host_defense.dash_pending=0;
    XINPUT_GAMEPAD pad={0};
    if(focused){pad=read_pad();arena_keyboard(&pad);}
    if(solo_riku){
        static unsigned frame;
        ++frame;
        mp_pc_combat_tick(host,target);
        roster_step(0,host,target,roster_input_key(pad,&practice_input,focused),frame);
        if(solo_final()){
            wr32(target+0x4dc,2);
            int key=mp_pc_guard_recoiling(1)?'.':roster_spar_input(mp.level,target,host,frame);
            roster_step(1,target,host,key,frame);
        }
    }else mp_stock_host_defense(host,target,pad,focused);
}
int practice_frame(void){
    static unsigned frame,blocked_buttons;
    if(!practice)return 0;
    if(mp_departure || mp_outcome)return 1;
    unsigned long long now=GetTickCount64();
    if(rd8(data_at(0x9006b0)) || rd16(data_at(0x717008))!=mp_places[mp.arena]){
        mp_round_clock(now,0);
        return 1;
    }
    uintptr_t host=rd64(data_at(0x2a11100)),cpu=rd64(data_at(0x2a239b0));
    if(gauntlet_stage){mp_seen_field=1;gauntlet_frame(host,now);return 1;}
    int profiled_cpu=roster_profile_controlled(1);
    if(mp.level && mp_is_boss(mp.cpu) && !profiled_cpu) cpu=practice_boss_actor(mp_slot);
    if(!practice_live(host) || cpu==host || !practice_live(cpu)){
        mp_round_clock(now,0);
        return 1;
    }
    practice_cpu=cpu;
    ++frame;
    XINPUT_GAMEPAD pad=read_pad();
    int custom=mp_is_boss(mp.fighter),focused=game_window_focused();
    unsigned reset=pad.wButtons&0x80;
    if(focused){
        arena_keyboard(&pad);
        if(custom) reset=pad.wButtons&0x80;
    }
    int reset_pressed=practice_reset_pressed(reset,focused,&practice_reset_held);
    int reset_now=practice_reset || reset_pressed;
    int air_reset=0;
    if(reset_now && !practice_reset && mp_until && !mp.level){
        if(pad.bLeftTrigger>=128){
            practice_toggle_reset_mark(host,cpu);
            reset_now=0;
        }else if((pad.wButtons&XINPUT_GAMEPAD_LEFT_SHOULDER) &&
                 practice_air_reset_fighter(mp.fighter) && practice_air_reset_fighter(mp.cpu)){
            air_reset=1;
        }
    }
    if(!mp_until){
        blocked_buttons=0;
        practice_input=(struct roster_input){0};
        if(mp.fighter==2) look_refresh_weapon();
        if(!practice_reset){
            if(mp_places[mp.arena]==0x0802){
                memcpy(arena_positions,station_plaza_starts,sizeof station_plaza_starts);
            }else{
                memcpy(arena_positions[0],(void *)(host+0x670),12);
                memcpy(arena_positions[1],(void *)(cpu+0x670),12);
            }
            if(!mp.level) practice_set_gap(arena_positions,mp.practice_gap?520.f:150.f);
        }
    }
    if(reset_now || (!mp_until && (!mp.level || mp_places[mp.arena]==0x0802))){
        practice_place_attempt(host,cpu,air_reset);
        if(!practice_reset_mark.saved && mp_places[mp.arena]==0x0802){
            roster_face(host,cpu);
            roster_face(cpu,host);
        }
    }
    if(reset_now){
        practice_dummy_pinned=!mp.level && (!air_reset || practice_reset_mark.saved);
        practice_dummy_jump_frame=air_reset && mp_is_boss(mp.cpu)?frame:0;
        if(mp_until){
            mp_life[0]=mp_life[1]=PRACTICE_HP;
            if(mp.level && mp.practice_time) mp_until=now+1000ULL*mp_seconds[mp.practice_time-1];
        }
        round_paused_at=0;
        practice_reset=0;
    }
    int new_attempt=!mp_until || reset_now;
    if(new_attempt){
        memset(&dummy_defense,0,sizeof dummy_defense);
        practice_defense_clear();
        guard_recoil_until[0]=guard_recoil_until[1]=0;
        int circle_held=host_defense.circle_held,dash_circle=host_defense.dash_circle;
        mp_release_stock_defense_pose(host);
        mp_reset_host_defense();
        if(reset_now && !custom && circle_held){
            host_defense.actor=host;
            host_defense.circle_held=circle_held;
            host_defense.dash_circle=dash_circle;
        }
        guard_window=guard_rearm=reversal_window=reversal_rearm=0;
        for(int i=0;i<2;i++) roster[i].actor=roster[i].next_limit=roster[i].contact_frame=roster[i].combo=0;
    }
    if(reset_now && !mp.level) reset_combo_dummy(host,cpu);
    mp_round_clock(now,1);
    if(mp_outcome)return 1;
    mp_pc_combat_tick(host,cpu);
    if(!mp.level && mp.dummy_response){
        ++combat_tick;
        practice_dummy_recovery(cpu);
        if(combat_tick>=dummy_defense.until && dummy_defense.reversing){
            if(dummy_defense.actor==cpu && dummy_defense.motion && rd32(cpu+0x184)==dummy_defense.motion)
                ((void (*)(uintptr_t,int,float,float))rmc_site(0x3c8cd0))(cpu+0x158,0,0.f,0.f);
            dummy_defense.reversing=0;
            dummy_defense.motion=0;
        }
    }
    wr32(cpu+0x4dc,2);
    pad.wButtons=practice_reset_buttons(pad.wButtons,reset_now,&blocked_buttons);
    if(custom) roster_step(0,host,cpu,roster_input_key(pad,&practice_input,focused),frame);
    else{
        if(!focused) host_defense.dash_pending=0;
        mp_stock_host_defense(host,cpu,focused?pad:(XINPUT_GAMEPAD){0},focused);
    }
    if(mp.level==PRACTICE_MASTER) practice_track_player_defense(host,frame,custom,focused);
    if(!mp.level && practice_dummy_pinned){
        /* Keep the drill lined up until a hit. The engine owns launch and knockback. */
        roster_set(cpu+0x670,practice_dummy_anchor[0]);
        roster_set(cpu+0x678,practice_dummy_anchor[1]);
    }
    /* Give the engine a frame to enter the jump action before checking for landing. */
    int dummy_landed=practice_dummy_jump_frame && frame-practice_dummy_jump_frame>1 && !practice_airborne(cpu);
    if(dummy_landed){
        practice_dummy_jump_frame=0;
        roster[1].actor=0;
    }
    if(!mp.level && !practice_dummy_jump_frame && (practice_dummy_pinned || dummy_landed)){
        roster_step(1,cpu,host,'.',frame);
        if(!practice_dummy_pinned) roster[1].actor=0;
    }
    if(mp.level && profiled_cpu){
        int key=mp_pc_guard_recoiling(1)?'.':roster_spar_input(mp.level,cpu,host,frame);
        roster_step(1,cpu,host,key,frame);
    }
    if(!mp_is_boss(mp.cpu)) practice_companion(host,cpu,mp.level,new_attempt);
    if(air_reset) practice_launch_dummy(cpu,frame);
    uintptr_t sheet=rd64(host+0x5c0),other=rd64(cpu+0x5c0);
    arena_gauge(sheet,mp_life[0],PRACTICE_HP);
    arena_gauge(other,mp_life[1],PRACTICE_HP);
    if(mp.unlimited&2)practice_refill_mp(sheet);
    if(mp.unlimited&4){
        wr8(sheet+0x1b1,rd8(sheet+0x1b2));wr8(sheet+0x1b0,100);
        if(rd8(sheet+0x1af)==2)wr32(sheet+0x1b4,rd32(sheet+0x1b8));
    }
    return 1;
}
#endif
static u64 tick(u64 a, u64 b, u64 c, u64 d) {
    if(pc_session && !practice && !mp_departure && rd64(data_at(0x2a11100))) mp_seen_field=1;
    if(mp_outcome && !mp_notice && !rd8(data_at(0x9006b0))){
        mp_notice=1; opening=5;
        call4(0x2e4950,1,0,0,0);
    }
    if(!mp_outcome && mp_notice && !rd8(data_at(0x9006b0))) mp_notice=0;
    campaign_frame();
    cheats_frame();
    look_frame();
    names_refresh();
    return orig_tick(a, b, c, d);
}
static u64 tutorial(u64 args, u64 b, u64 c, u64 d) {
    u64 actor = 0;
    u64 place = data_at(0x717008);
    if (rd16(place) == 0x0312 && rd16(place + 6) == 0x1301 && rd32(args + 8) == 130 &&
        rmc_int("gameplay", "tutorial_fight")) {
        u64 ref = call4(0x4ad270, rd32(args), 0, 0, 0);
        if (ref)
            actor = call4(0x4ad270, rd32(ref + 4), 0, 0, 0);
    }
    u64 result = orig_tutorial(args, b, c, d);
    if (actor) {
        u64 sheet = rd64(actor + 0x5c0), enemy = call4(0x3ebf30, 135, 0, 0, 0),
            level = call4(0x3ee8c0, 0, 0, 0, 0);
        if (sheet && enemy && rd16(enemy) == 135 && level) {
            u32 hp = ((u32)rd16(enemy + 4) * rd16(level) + 99) / 100;
            if (hp) {
                wr32(sheet, hp);
                wr32(sheet + 4, hp);
            }
        }
    }
    return result;
}
void settings_plan(void) {
    if (memcmp(rmc_site(0x321fba), "\xba\x04\x00\x00\x00", 5))
        rmc_fail("Steam save list capacity mismatch");
    rmc_hook(0x2eb490, build, (void **)&orig_build);
    rmc_hook(0x2eb620, help_update, (void **)&orig_help);
    rmc_hook(0x2f9440, input, (void **)&orig_input);
    rmc_hook(0x1572b0,start_loop,(void **)&orig_start_task);
    rmc_hook(0x166640,draw_pass,(void **)&orig_draw_pass);
    rmc_hook(0x2e4950, open_menu, (void **)&orig_open);
    rmc_hook(0x2b3d20,cursor_group,(void **)&original_cursor_group);
    rmc_hook(0x2b3400, title_rows, (void **)&orig_theater_refresh);
    rmc_hook(0x2b35a0, title, (void **)&orig_title);
    rmc_hook(0x3ad9a0, message, (void **)&orig_message);
    rmc_hook(0x105e10, tick, (void **)&orig_tick);
    rmc_hook(0x133e00, stock_pad_decode, (void **)&orig_stock_pad_decode);
    rmc_hook(0x431a70, tutorial, (void **)&orig_tutorial);
}
