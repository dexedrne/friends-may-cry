#include "guest_dash.h"
#include "../../fl/runtime/arena_shadow_counter.h"
#include "look.h"
#include "../../fl/runtime/axel_combo.h"
#include "../../fl/runtime/kairi_combo_timing.h"
#include "../../fl/runtime/xion_combo_timing.h"
#include "../../fl/runtime/sora_combo.h"
/* KH2 owns motion playback, collision and hit resolution. Score once per input. */
enum { R_GUARD=6,R_DODGE,R_JUMP,R_IDLE,R_RUN,R_AIR,R_BANKS };
typedef struct {short bank,begin,end,attack,power,bone,shape,x,y,z,offset,radius,height;} RContact;
typedef struct {
    unsigned short duration[R_BANKS],count;
    RContact rows[512];
    u64 actor,start,until,next_limit,next_reversal,dash_until,next_dash;
    u64 guard_until,next_guard;
    unsigned combo;
    int bank,hit,reversing,queued_attack,shared_riku;
    u64 jump_end,step_frame,contact_frame,hurt_until;
    u64 next_spar_defense,next_spar_punish;
    u64 spar_counter_until,spar_counter_defense;
    unsigned spar_reactions;
    int dagger_followup,blocked,contact_blocked;
    char spar_counter;
    float floor,move_x,move_z;
    struct arena_reversal_path reversal_path;
    unsigned reversal_elapsed;
    ArenaShadowCounter shadow;
} RFighter;
static RFighter roster[2];
static float arena_positions[2][3];
static struct { float positions[2][3],yaw[2]; int saved; } practice_reset_mark;
static float practice_dummy_anchor[2];
static int roster_picks[2];
static struct {
    u64 actor;
    unsigned active,rearm;
} practice_player_defense;

static void practice_defense_clear(void){
    practice_player_defense=(typeof(practice_player_defense)){0};
}

static void practice_defense_sample(u64 actor,char action,unsigned window){
    if(action){
        practice_player_defense=(typeof(practice_player_defense)){
            actor,window,action=='G'?ARENA_GUARD_REARM:ARENA_REVERSAL_REARM
        };
        return;
    }
    if(practice_player_defense.actor!=actor){
        practice_defense_clear();
        return;
    }
    if(!practice_player_defense.rearm) return;
    --practice_player_defense.rearm;
    if(practice_player_defense.active && --practice_player_defense.active && !window)
        practice_defense_clear(); /* An interrupted stance never reached recovery. */
}

static int roster_profile_controlled(int side){return roster[side].shared_riku || roster_picks[side]==MP_LARXENE || (side && solo_final());}
static int roster_load(int side,int pick){
    RFighter *f=&roster[side];
    memset(f,0,sizeof *f); f->bank=-1;roster_picks[side]=pick;
    if(pick<0 || pick>MP_SORA)return 0;
    if(!mp_is_boss(pick))return 1;
    char rel[96],magic[4];
    snprintf(rel,sizeof rel,"roster/%s.bin",mp_objects[pick]);
    FILE *in=NULL;
    if(!strcmp(mp_objects[pick],"N_EX940_BTL")){
        in=open_packed("roster/riku-shared.bin");
        f->shared_riku=in!=NULL;
    }
    if(!in) in=open_packed(rel);
    if(!in)return 0;
    int banks=f->shared_riku?R_BANKS:R_AIR;
    int ok=fread(magic,1,4,in)==4 && !memcmp(magic,f->shared_riku?"RK02":"AR01",4) &&
        fread(&f->count,2,1,in)==1 && f->count && f->count<=512 &&
        fread(f->duration,2,banks,in)==(size_t)banks && fread(f->rows,sizeof(RContact),f->count,in)==f->count &&
        fgetc(in)==EOF;
    fclose(in);
    if(ok && f->shared_riku){
        for(int i=0;i<banks;i++) if(!f->duration[i] || f->duration[i]>600) return 0;
        for(int i=0;i<f->count;i++){
            RContact *r=f->rows+i;
            if(r->bank<0 || (r->bank>=R_GUARD && r->bank!=R_AIR) || r->begin<1 ||
               r->end<=r->begin || r->end>=f->duration[r->bank] || r->power<1 || r->power>40) return 0;
        }
    }
    return ok;
}
static float roster_float(u64 p){float v;memcpy(&v,(void *)p,4);return v;}
static void roster_set(u64 p,float v){memcpy((void *)p,&v,4);}
static int practice_airborne(u64 actor){
    return (rd32(actor+0x18c)&0x40) || (u8)call4(0x3ba9a0,actor,0,0,0);
}
static int practice_air_reset_fighter(int fighter){
    return (unsigned)fighter<3 || fighter==MP_RIKU || fighter==MP_LARXENE || fighter==MP_KAIRI || fighter==MP_SORA;
}
static void practice_toggle_reset_mark(u64 player,u64 dummy){
    if(practice_reset_mark.saved){
        practice_reset_mark.saved=0;
        return;
    }
    const u64 actors[]={player,dummy};
    for(int side=0;side<2;side++){
        u64 actor=actors[side];
        if(practice_airborne(actor)) return;
        memcpy(practice_reset_mark.positions[side],(void *)(actor+0x670),12);
        for(int axis=0;axis<3;axis++)
            if(!isfinite(practice_reset_mark.positions[side][axis])) return;
        practice_reset_mark.yaw[side]=roster_float(actor+0x68c);
        if(!isfinite(practice_reset_mark.yaw[side])) return;
    }
    practice_reset_mark.saved=1;
}
static void practice_place_attempt(u64 player,u64 dummy,int air_reset){
    float air_positions[2][3];
    const float (*positions)[3]=practice_reset_mark.saved?practice_reset_mark.positions:arena_positions;
    if(air_reset && !practice_reset_mark.saved){
        memcpy(air_positions,arena_positions,sizeof air_positions);
        air_positions[1][1]=air_positions[0][1];
        practice_set_gap(air_positions,92.f);
        positions=air_positions;
    }
    memcpy((void *)(player+0x670),positions[0],12);
    memcpy((void *)(dummy+0x670),positions[1],12);
    practice_dummy_anchor[0]=positions[1][0];
    practice_dummy_anchor[1]=positions[1][2];
}
void mp_start_jump(uintptr_t actor,int action,float height);
static int practice_key(XINPUT_GAMEPAD pad,int *square,int *face_held){
    int buttons=pad.wButtons,x=pad.sThumbLX,y=pad.sThumbLY;
    int dir=abs(x)>8000 && abs(x)>=abs(y)?(x>0?'D':'A'):abs(y)>8000?(y>0?'W':'S'):'.';
    int action=practice_action(buttons,dir,pad.bRightTrigger);
    int face=buttons&(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B);
    int pressed=face&~*face_held;
    if((action=='F' || action=='U') && !(pressed&XINPUT_GAMEPAD_B)) action=dir;
    else if(action=='F' && pad.bLeftTrigger>=128) action='H';
    if(action=='J' && !(pressed&XINPUT_GAMEPAD_A)) action=dir;
    *face_held=face;
    if(!(buttons&0x4000)) *square=0;
    else if(buttons&0x100) *square='.';
    else if(*square){
        if(*square=='E') return 'E';
        /* Square already started defense or was used as an L1 shortcut. */
        if(pressed&XINPUT_GAMEPAD_B) return 'F';
        if(pressed&XINPUT_GAMEPAD_A) return 'J';
        return dir;
    }
    else *square=action;
    return action;
}
struct roster_input {
    unsigned blocked;
    int square,face_held;
};
static void roster_suspend_input(struct roster_input *input){
    input->blocked=XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_Y;
    roster[0].queued_attack=0;
}
static void roster_pause_network(struct roster_input *host_input){
    if(roster_profile_controlled(0)) roster_suspend_input(host_input);
    if(roster_profile_controlled(1)) roster[1].queued_attack=0;
}
static int roster_input_key(XINPUT_GAMEPAD pad,struct roster_input *input,int focused){
    if(!focused){
        roster_suspend_input(input);
        return '.';
    }
    pad.wButtons=practice_reset_buttons(pad.wButtons,0,&input->blocked);
    return practice_key(pad,&input->square,&input->face_held);
}
static int practice_kairi_combo_bound(u64 actor){
    return roster_picks[0]==MP_KAIRI && look_kairi_full_combo_owned(rd64(actor+0x160));
}
int practice_player_guard_ready(u64 actor){
    return !practice_kairi_combo_bound(actor) ||
           kairi_combo_guard_ready(rd32(actor+0x184),roster_float(actor+0x19c));
}
static int practice_player_attack_phase(u64 actor,int recovery){
    float phase=roster_float(actor+0x19c);
    unsigned motion=rd32(actor+0x184);
    if((motion==768 || motion==776) && look_friends_blade_playing(actor))
        return friends_air_ability_phase(motion,phase,recovery);
    if(roster_picks[0]==MP_SORA){
        int cue=sora_strike_phase(motion,phase,recovery);
        if(cue>=0) return cue;
    }
    if(practice_kairi_combo_bound(actor)){
        int cue=kairi_combo_phase(motion,phase,recovery);
        if(cue>=0) return cue;
    }
    if(roster_picks[0]==1 && look_xion_combo_bound(actor)){
        int cue=xion_combo_phase(motion,phase,recovery);
        if(cue>=0) return cue;
    }
    if(motion==604 && roster_picks[0]==2 && look_axel_motion_owned(rd64(actor+0x160)))
        return arena_chakram_phase(0,phase,recovery);
    if(mp_is_boss(roster_picks[0])){
        RFighter *f=&roster[0];
        if(f->actor!=actor || f->hit || f->contact_blocked || f->bank<0 || motion!=1024u+(unsigned)f->bank) return 0;
        int windup=0,last_contact=-1;
        for(unsigned i=0;i<f->count;i++){
            RContact *r=&f->rows[i];
            if(r->bank!=f->bank) continue;
            if(recovery){
                if(r->end<r->begin) return 0;
                if(r->end>last_contact) last_contact=r->end;
                continue;
            }
            if(phase>=r->begin && (r->end<r->begin || phase<=r->end)) return 0;
            if(phase>=r->begin-5 && phase<r->begin) windup=1;
        }
        return recovery ? last_contact>=0 && phase>last_contact && phase<=last_contact+12 : windup;
    }
    unsigned reaction;
    if(motion==724 || motion==728) reaction=motion==724?12:8;
    else if(motion>=600 && motion<688){
        reaction=motion==616?20:13;
        if(motion==620){
            switch(roster_picks[0]){
            case 0: case 2: reaction=21; break;
            case 1: return recovery ? phase>20 && phase<=32 : phase>=6 && phase<10;
            case MP_KAIRI: reaction=25; break;
            default: reaction=16; break;
            }
        }
        if(motion==612 && roster_picks[0]==MP_KAIRI) reaction=20;
    }else return 0;
    return recovery ? phase>=reaction+10 && phase<reaction+22 : phase>=reaction && phase<reaction+6;
}
int practice_player_windup(u64 actor){return practice_player_attack_phase(actor,0);}
int practice_player_recovery(u64 actor){
    if(practice_player_defense.actor==actor && practice_player_defense.rearm)
        return !practice_player_defense.active;
    return practice_player_attack_phase(actor,1);
}
static void roster_face(u64 a,u64 b){
    float yaw=atan2f(roster_float(b+0x670)-roster_float(a+0x670),roster_float(b+0x678)-roster_float(a+0x678));
    ((void (*)(u64,float))rmc_site(0x3b6560))(a,yaw);
}
static void practice_refill_mp(u64 sheet){
    /* The stock refill also ends an active MP Charge. */
    if(rd32(sheet+0x180)!=rd32(sheet+0x184) || rd64(sheet+0x1bc))
        call4(0x3c20c0,sheet,0,0,0);
}
static void disable_practice_contacts(u64 player,u64 dummy){
    u32 player_id=call4(0x4ad240,player,0,0,0);
    u32 dummy_id=dummy?call4(0x4ad240,dummy,0,0,0):0;
    for(u64 hit=call4(0x3cfe90,0,0,0,0);hit;hit=call4(0x3cfe90,hit,0,0,0)){
        u32 owner=rd32(hit+0xc);
        u32 flags=rd32(hit+8);
        if(!owner || (flags&0x840)) continue;
        if(owner==player_id || owner==dummy_id ||
           player_weapon_hit(player,call4(0x4ad270,owner,0,0,0)))
            /* Disable fighter contact while the spell finishes using its attack object. */
            wr32(hit+8,flags|0x40);
    }
}
static void cancel_practice_items(u64 player,u64 dummy){
    u64 head=data_at(0x2ae75b0),tail=data_at(0x2ae75b8),previous=0;
    for(u64 task=rd64(head);task;){
        u32 next_id=rd32(task+0x18);
        u64 next=call4(0x4ad270,next_id,0,0,0);
        u64 owner=rd64(task+8);
        if(rd32(task+4) && (owner==player || owner==dummy)){
            /* Match KH2's unlink order before releasing the item task. */
            if(previous) wr32(previous+0x18,next_id);
            else wr64(head,next);
            if(rd64(tail)==task) wr64(tail,previous);
            wr32(task+0x18,(u32)call4(0x4ad240,0,0,0,0));
            call4(0x152570,task,0,0,0);
        }else previous=task;
        task=next;
    }
}
static void reset_combo_dummy(u64 player,u64 dummy){
    cancel_practice_items(player,dummy);
    disable_practice_contacts(player,dummy);
    /* Stop the caster's pending spell scripts before they can create fresh contacts. */
    for(u64 task=rd64(data_at(0x2a23a70));task;){
        u64 next=call4(0x4ad270,rd32(task+0xc),0,0,0);
        u64 vm=call4(0x4ad270,rd32(task),0,0,0);
        u64 caster=vm?rd64(vm+0x60):0;
        if(caster==player || caster==dummy) call4(0x3c5030,task,1,0,0);
        task=next;
    }
    u64 actors[]={player,dummy};
    for(int i=0;i<2;i++){
        u64 actor=actors[i];
        call4(0x3ca440,actor+0x390,0,0,0);
        call4(0x3b4da0,actor,0,0,0);
        ((void (*)(u64,int,float,float))rmc_site(0x3c8cd0))(actor+0x158,0,0.f,0.f);
        call4(0x3b64d0,actor,actor+0x670,0,0);
        practice_refill_mp(rd64(actor+0x5c0));
        if(practice_reset_mark.saved)
            ((void (*)(u64,float))rmc_site(0x3b6560))(actor,practice_reset_mark.yaw[i]);
        else roster_face(actor,actors[1-i]);
    }
}
static void roster_motion(RFighter *f,int bank,u64 frame){
    ((void (*)(u64,int,float,float))rmc_site(0x3c8cd0))(f->actor+0x158,1024+bank,0,0);
    f->bank=bank; f->start=frame;f->hit=0;f->blocked=0;f->contact_blocked=0;f->dagger_followup=0;
    f->until=frame+(bank==R_GUARD?15:bank==R_DODGE?20:bank==R_JUMP?40:
                    (bank==R_IDLE || bank==R_RUN)?0:f->duration[bank]);
    if(practice && f==&roster[1] && roster_profile_controlled(1) && (bank<R_GUARD || bank==R_AIR)){
        int last=0,duration=f->duration[bank];
        for(unsigned i=0;i<f->count;i++){
            const RContact *row=&f->rows[i];
            if(row->bank!=bank) continue;
            int end=row->end>=row->begin && row->end<=duration?row->end:duration;
            if(end>last) last=end;
        }
        /* A whiff starts recovery at the last active frame. A hit or block replaces this timestamp. */
        f->contact_frame=frame+(last?last:duration);
    }
}
static void practice_launch_dummy(u64 dummy,u64 frame){
    mp_start_jump(dummy,1,140.f);
    RFighter *f=&roster[1];
    if(f->shared_riku){
        f->actor=dummy;
        f->hurt_until=0;
        roster_motion(f,R_JUMP,frame);
    }else ((void (*)(u64,int,float,float))rmc_site(0x3c8cd0))(dummy+0x158,3,0.f,0.f);
}
static int roster_blocks(RFighter *f){
    if(f->bank!=R_GUARD || f->step_frame>=f->guard_until) return 0;
    /* Contacts from the same swing can arrive more than once this frame. */
    f->blocked=1;
    f->guard_until=f->step_frame+1;
    f->until=f->guard_until;
    return 1;
}
static int roster_arm_shadow(RFighter *f){
    return f->shared_riku && (f->bank==R_GUARD || (f->bank==R_DODGE && f->reversing)) &&
        shadow_arm(&f->shadow,f->step_frame,f->start);
}
static int roster_shadow_bonus(RFighter *f,u64 victim,int damage){
    if(shadow_status(&f->shadow,f->step_frame)!=SHADOW_READY) return 0;
    float dx=roster_float(f->actor+0x670)-roster_float(victim+0x670);
    float dy=roster_float(f->actor+0x674)-roster_float(victim+0x674);
    float dz=roster_float(f->actor+0x678)-roster_float(victim+0x678);
    return shadow_bonus(&f->shadow,f->step_frame,damage,shadow_in_range(dx,dy,dz));
}
static void roster_note_spar_counter(RFighter *f,char action){
    if(f->spar_counter_defense==f->start) return;
    f->spar_counter_defense=f->start;
    f->spar_counter_until=f->step_frame+PRACTICE_COUNTER_WINDOW;
    f->spar_counter=action;
}
static void roster_hurt(RFighter *f){
    if(!f->actor)return;
    disable_practice_contacts(f->actor,0);
    shadow_hurt(&f->shadow);
    f->bank=-1;
    f->spar_counter=0;
    f->combo=f->queued_attack=f->dagger_followup=0;
    f->jump_end=f->dash_until=f->until=0;
    f->hurt_until=f->step_frame+16;
}
/* 0x3c88c0 takes (controller, motion, float, float); the floats arrive in xmm2 and xmm3. */
typedef u64 (*MotionStart)(u64,u64,float,float);
static MotionStart original_motion;
static u64 practice_motion(u64 motion,u64 b,float c,float d){
    if((practice && (!gauntlet_stage || solo_riku)) || network_roster_active()) for(int i=0;i<2;i++)
        if(roster[i].actor && !roster[i].hurt_until && motion==roster[i].actor+0x158)return 1;
    return original_motion(motion,b,c,d);
}
void practice_plan(void){
    rmc_hook(0x3c88c0,practice_motion,(void **)&original_motion);
}
int practice_horizontal(u64 actor,u64 delta){
    if((!practice && !network_roster_active()) || (gauntlet_stage && !solo_riku) || mp_outcome || mp_departure || !actor || !delta)return 0;
    for(int i=0;i<2;i++){
        RFighter *f=&roster[i];
        if(f->actor!=actor || (f->bank!=R_RUN && f->bank!=R_IDLE && f->bank!=R_DODGE && f->bank!=R_GUARD &&
           !(f->shared_riku && ((f->bank>=0 && f->bank<R_GUARD) || f->bank==R_AIR)) && !f->dagger_followup))continue;
        float x=f->move_x,z=f->move_z;
        if(f->reversing && f->bank==R_DODGE)
            arena_reversal_delta(f->reversal_path,roster_float(actor+0x670),roster_float(actor+0x678),
                                 f->reversal_elapsed,&x,&z);
        roster_set(delta,x);
        roster_set(delta+8,z);
        return 1;
    }
    return 0;
}
static void roster_jump_height(RFighter *f,u64 frame){
    if(!f->jump_end) return;
    if(frame>=f->jump_end){
        roster_set(f->actor+0x674,f->floor);
        f->jump_end=0;
        return;
    }
    unsigned elapsed=40-(unsigned)(f->jump_end-frame);
    roster_set(f->actor+0x674,f->floor-90*sinf(3.14159265f*(elapsed+1)/40));
}
static void roster_step(int side,u64 actor,u64 other,int key,u64 frame){
    if(!mp_is_boss(roster_picks[side]))return;
    RFighter *f=&roster[side];
    int new_actor=f->actor!=actor;
    if(new_actor){
        f->shadow=(ArenaShadowCounter){0};
        f->actor=actor;f->contact_frame=0;f->floor=roster_float(actor+0x674);f->bank=-1;
        f->queued_attack=0;f->dagger_followup=0;f->jump_end=0;
        f->guard_until=f->next_guard=f->hurt_until=f->until=f->next_reversal=f->dash_until=f->next_dash=0;
        f->next_spar_defense=f->next_spar_punish=0;
        f->spar_counter_until=f->spar_counter_defense=0;
        f->spar_counter=0;
        f->spar_reactions=0;
    }
    if((f->shared_riku || roster_picks[side]==MP_LARXENE) && (f->bank<0 || f->bank>=3)) f->combo=0;
    f->move_x=f->move_z=0;
    f->step_frame=frame;
    if(f->hurt_until){
        unsigned motion=rd32(actor+0x184);
        if(frame<f->hurt_until || (motion>=10 && motion<=19) ||
           (rd32(actor+0x18c)&0x40) || (u8)call4(0x3ba9a0,actor,0,0,0)) return;
        f->hurt_until=0;
    }
    if(mp_pc_guard_recoiling(side)){
        if(key=='F') f->queued_attack=1;
        else if(key && strchr("GVEJHUTL",key)) f->queued_attack=0;
        roster_jump_height(f,frame);
        return;
    }
    int linked=0;
    int ground_combo=f->bank>=0 && f->bank<3;
    int defense_recovery=f->bank==R_GUARD || (f->bank==R_DODGE && f->reversing);
    int buffer_attack=side==0 || roster_profile_controlled(side);
    int dashing=frame<f->dash_until;
    if(buffer_attack){
        if(key=='F' && (dashing || ((ground_combo || defense_recovery) && frame<f->until))){
            f->queued_attack=1;
            if(dashing) key='.';
        }
        else if(key && strchr("GVEJHUTL",key)) f->queued_attack=0;
        linked=ground_combo && (f->shared_riku || roster_picks[side]==MP_LARXENE) && f->bank<2 && f->queued_attack && f->hit &&
               frame<f->until && frame>f->contact_frame && frame-f->contact_frame<=18;
        if(linked){
            disable_practice_contacts(actor,0);
            f->until=frame;
        }
    }
    int start_dash=key=='H' && frame>=f->until && frame>=f->next_dash && frame>=f->next_reversal;
    if(key=='F' || key=='G' || key=='V' || key=='E' || key=='J') f->dash_until=0;
    if(start_dash || frame<f->dash_until){
        float from[3],to[3];
        memcpy(from,(void *)(actor+0x670),sizeof from);
        memcpy(to,(void *)(other+0x670),sizeof to);
        if(guest_dash_step(from,to,0,f->shared_riku?RIKU_DASH_STEP:GUEST_DASH_STEP,&f->move_x,&f->move_z)){
            if(start_dash){
                f->next_dash=frame+GUEST_DASH_RECOVERY;
                f->dash_until=frame+(f->shared_riku?RIKU_DASH_FRAMES:GUEST_DASH_FRAMES);
                if(f->bank!=R_RUN) roster_motion(f,R_RUN,frame);
            }
            roster_face(actor,other);
            return;
        }
        f->dash_until=0;
    }
    if(buffer_attack && f->queued_attack && frame>=f->until){
        key='F';
        f->queued_attack=0;
    }
    if(frame>=f->jump_end) roster_jump_height(f,frame);
    if(f->jump_end && key=='J') key='.';
    int air_attack=f->shared_riku && f->bank==R_JUMP && frame<f->jump_end && key=='F';
    if(air_attack || frame>=f->until){
        if(key=='V' && frame<f->next_reversal)key='.';
        if(key=='G' && (frame<f->next_guard || frame<f->next_reversal))key='.';
        /* In Versus a block spends the swing but preserves the next attack stage. */
        int reset_combo=f->contact_blocked?practice:f->shared_riku;
        if(!linked && !f->hit && reset_combo) f->combo=0;
        int walking=key && strchr("WASD",key);
        int counter=!f->jump_end && shadow_status(&f->shadow,frame)==SHADOW_READY;
        int bank=air_attack?R_AIR:key=='F'?(counter?5:(int)(f->combo++%3)):key=='U'?3:key=='T'?4:key=='L' && frame>=f->next_limit?5:
                 key=='G'?R_GUARD:(key=='V' || key=='E')?R_DODGE:key=='J'?R_JUMP:walking?R_RUN:R_IDLE;
        if(bank<R_IDLE || bank!=f->bank){
            if(bank==R_GUARD){
                f->guard_until=frame+(f->shared_riku?ARENA_RIKU_GUARD_FRAMES:ARENA_GUARD_FRAMES);
                f->next_guard=frame+ARENA_GUARD_REARM;
            }
            if(bank==5)f->next_limit=frame+480;
            if(bank==R_JUMP){
                f->floor=roster_float(actor+0x674);
                f->jump_end=frame+40;
            }
            f->reversing=key=='V';
            if(f->reversing){
                float dx=roster_float(actor+0x670)-roster_float(other+0x670);
                float dz=roster_float(actor+0x678)-roster_float(other+0x678);
                float yaw=arena_reversal_heading(dx,dz,roster_float(actor+0x68c));
                f->reversal_path=arena_reversal_path(roster_float(actor+0x670),roster_float(actor+0x678),yaw);
                f->next_reversal=frame+ARENA_REVERSAL_REARM;
            }
            /* Preserve the reset heading when first putting the custom player in idle. */
            int hold_mark_yaw=practice && !mp.level && bank==R_IDLE && practice_reset_mark.saved &&
                              (side==1 || new_actor);
            if(!hold_mark_yaw)
                roster_face(actor,other);
            roster_motion(f,bank,frame);
            if(practice && side==1 && !air_attack &&
               ((key=='U' && f->spar_counter=='V') || (key=='F' && f->spar_counter=='G')))
                f->spar_counter=0;
            f->dagger_followup=linked && roster_picks[side]==MP_LARXENE;
            if(f->reversing) f->until=frame+ARENA_REVERSAL_FRAMES;
        }
        if(walking){
            f->move_x=12.f*((key=='D')-(key=='A'));
            f->move_z=12.f*((key=='W')-(key=='S'));
            ((void (*)(u64,float))rmc_site(0x3b6560))(actor,atan2f(f->move_x,f->move_z));
        }
    }
    int age=frame-f->start;
    int daggers=f->dagger_followup && !f->hit && !f->contact_blocked && age<(f->bank==1?44:10);
    if(daggers || (f->shared_riku && f->bank>=0 && f->bank<2 && age<8)){
        float dx=roster_float(other+0x670)-roster_float(actor+0x670);
        float dz=roster_float(other+0x678)-roster_float(actor+0x678);
        float distance=hypotf(dx,dz);
        if(distance>(daggers?1:85) && distance<=(daggers?240:180) && fabsf(roster_float(other+0x674)-roster_float(actor+0x674))<=85){
            float scale=fminf(fmaxf(0,distance-(daggers?55:85)),daggers?16:9)/distance;
            f->move_x=dx*scale; f->move_z=dz*scale;
            roster_face(actor,other);
        }
    }
    roster_jump_height(f,frame);
    if(f->reversing && f->bank==R_DODGE && age<12){
        f->reversal_elapsed=age+1;
    }else if(f->bank==R_DODGE && age<12){
        float dx=roster_float(actor+0x670)-roster_float(other+0x670);
        float dz=roster_float(actor+0x678)-roster_float(other+0x678);
        float n=fmaxf(1,hypotf(dx,dz));
        f->move_x=8.f*dx/n;
        f->move_z=8.f*dz/n;
    }
}
static int roster_spar_input(int level,u64 cpu,u64 host,u64 frame){
    RFighter *f=&roster[1];
    if(f->actor!=cpu && f->bank>=0) return '.';
    float x=roster_float(host+0x670)-roster_float(cpu+0x670);
    float y=roster_float(host+0x674)-roster_float(cpu+0x674);
    float z=roster_float(host+0x678)-roster_float(cpu+0x678);
    if(level==PRACTICE_HARD && f->bank==R_GUARD && f->blocked && frame==f->until &&
       hypotf(x,z)<=165 && fabsf(y)<=110) return 'F';
    if(f->shared_riku && f->bank==R_JUMP && frame<f->jump_end) return 'F';
    if(level>1 && f->bank>=0 && f->bank<2 && f->hit && frame-f->contact_frame<=18) return 'F';
    if(frame<f->until) return '.';
    int reversal_ready=frame>=f->next_reversal;
    if(level==PRACTICE_HARD && reversal_ready && hypotf(x,z)<180 && fabsf(y)<110 && practice_player_windup(host))
        return frame<f->next_guard?'V':practice_player_guard_ready(host)?'G':'.';
    if(level>=PRACTICE_EXPERT && !f->hurt_until && !f->jump_end){
        float distance=hypotf(x,z);
        float counter_range=level==PRACTICE_MASTER?135.f:165.f;
        int counter_ready=frame<f->spar_counter_until && f->spar_counter &&
            frame>=f->dash_until && fabsf(y)<=110.f && isfinite(distance);
        if((level==PRACTICE_MASTER || !counter_ready || distance>counter_range) &&
           reversal_ready && frame>=f->next_spar_defense && distance<230 && fabsf(y)<=185 &&
           practice_player_windup(host)){
            int reversal=(f->spar_reactions&1) || frame<f->next_guard;
            if(!reversal && !practice_player_guard_ready(host)) return '.';
            f->spar_reactions++;
            f->next_spar_defense=frame+(level==PRACTICE_MASTER?
                (reversal?ARENA_REVERSAL_REARM:ARENA_GUARD_REARM):26);
            return reversal?'V':'G';
        }
        if(counter_ready){
            if(distance>counter_range)
                return practice_cpu_input(level,x,y,z,0,reversal_ready && frame>=f->next_dash);
            return f->spar_counter=='V'?'U':'F';
        }
        if(frame>=f->next_spar_punish && frame>=f->dash_until &&
           practice_cpu_can_punish(level,distance,y) && practice_player_recovery(host)){
            f->next_spar_punish=frame+36;
            return 'F';
        }
    }
    unsigned elapsed=f->contact_frame?(frame>=f->contact_frame?(unsigned)(frame-f->contact_frame):0):120;
    if(f->shared_riku && elapsed>=practice_cpu_recovery(level) &&
       y< -45 && y>= -145 && hypotf(x,z)<150) return 'J';
    return practice_cpu_input(level,x,y,z,elapsed,
                              reversal_ready && frame>=f->next_dash);
}
static int roster_contact_power(int side,u64 attack){
    const RFighter *f=&roster[side];
    if(!attack || !f->actor || f->hit || f->contact_blocked || f->bank<0 ||
       (f->bank>=R_GUARD && f->bank!=R_AIR))return 0;
    int id=rd16(attack+2);
    for(int i=0;i<f->count;i++){
        const RContact *r=&f->rows[i];
        if(r->bank!=f->bank || r->attack!=id)continue;
        return f->shared_riku?r->power:f->bank==5?12:f->bank>=3?7:4;
    }
    return 0;
}
static void roster_confirm_contact(RFighter *f){
    f->hit=1;
    f->contact_frame=f->step_frame;
}
static void roster_block_contact(RFighter *f){
    /* Start recovery without opening a combo link. */
    f->contact_blocked=1;
    f->contact_frame=f->step_frame;
}
static int roster_network_contact_power(int side,u64 attacker,u64 attack){
    return roster[side].actor==attacker?roster_contact_power(side,attack):0;
}
void coop_roster_guest_hit(void);
static int roster_network_hit(int defender,u64 attacker,u64 victim,u64 attack,int damage){
    RFighter *source=&roster[1-defender],*target=&roster[defender];
    int scripted_source=roster_profile_controlled(1-defender);
    int scripted_target=roster_profile_controlled(defender) && target->actor==victim;
    if(scripted_source) damage=roster_network_contact_power(1-defender,attacker,attack);
    if(damage<=0) return 0;
    if(scripted_target && target->bank==R_DODGE){
        roster_arm_shadow(target);
        return 0;
    }
    if(scripted_target && target->bank==R_GUARD &&
       arena_guard_reaches(attacker,victim,!scripted_source && arena_standard_spell(attack)) &&
       roster_blocks(target)){
        roster_arm_shadow(target);
        if(scripted_source) roster_block_contact(source);
        if(arena_guard_reaches(attacker,victim,0)) mp_note_guard_recoil(1-defender);
        return 0;
    }
    if(scripted_source){
        roster_confirm_contact(source);
        damage+=roster_shadow_bonus(source,victim,damage);
    }
    if(scripted_target){
        roster_hurt(target);
        if(defender) coop_roster_guest_hit();
    }
    return damage;
}
