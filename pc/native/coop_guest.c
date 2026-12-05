#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "tweaks_game.h"
#include "controller.h"
#include "guest_pad.h"
#include "guest_dash.h"
#include "arena_snapshot.h"
#include "arena_defense.h"
#include "../../fl/runtime/sora_combo.h"

/* Mirror only the two disposable field fixtures with live native party sheets. */
static int live_replica(uintptr_t actor) {
    MEMORY_BASIC_INFORMATION memory;
    if (!actor || actor > UINTPTR_MAX-0xa00 ||
        !VirtualQuery((void *)actor,&memory,sizeof memory) || memory.State != MEM_COMMIT ||
        memory.Protect != PAGE_READWRITE || actor+0xa00 > (uintptr_t)memory.BaseAddress+memory.RegionSize)
        return 0;
    uintptr_t first=data_at(0x2a17290), sheet=rd64(actor+0x5c0);
    return sheet >= first && sheet-first < 80*0x278 && (sheet-first)%0x278 == 0 && (s32)rd32(sheet)>0;
}

static Fn4 motion_original;
static uintptr_t driven_actor;
static char held;
static uint32_t host_tick,held_tick;
static uint16_t driven_room;
static uint32_t roster_snapshot_tick,roster_guest_hit_snapshot;
static char roster_actions[8];
static unsigned roster_action_count;

static void discard_roster_attacks(int discard_dash){
    unsigned retained=0;
    for(unsigned i=0;i<roster_action_count;i++){
        char key=roster_actions[i];
        if(key!='F' && (!discard_dash || key!='H')) roster_actions[retained++]=key;
    }
    roster_action_count=retained;
}

void coop_roster_guest_hit(void){
    roster_guest_hit_snapshot=roster_snapshot_tick;
    discard_roster_attacks(0);
}

int mp_pc_active(void),mp_pc_arena(void),mp_pc_pick(void),mp_pc_partner(void),mp_pc_result(void),mp_pc_room(void);
int mp_pc_lobby_state(void),mp_pc_custom_guest(void),mp_pc_sora_guest(void),mp_pc_kairi_guest(void);
void mp_pc_roster_input(uintptr_t,uintptr_t,int);
void mp_pc_host_gauges(uintptr_t,uintptr_t);
void mp_pc_guest_gauges(uintptr_t,uintptr_t);
unsigned mp_pc_wire_hp(int);
void mp_pc_write_score(unsigned char [12]),mp_pc_read_score(const unsigned char [12]);
int mp_pc_snapshot(unsigned,unsigned,unsigned,unsigned);
int practice_dummy_released(void);
void mp_guest_guard_tick(void);
void mp_release_guest_blade(void),mp_update_guest_blade(uintptr_t);
int mp_guest_guard(int press),mp_guest_reversal(int press),mp_guest_reversal_ready(void);
static struct arena_reversal_path reversal_path;
void mp_round_clock(unsigned long long,int),mp_pc_lobby(int);
void mp_pc_combat_tick(uintptr_t,uintptr_t);
int mp_pc_guard_recoiling(int side);
static int in_friends_field(uint16_t room){
    uintptr_t save=data_at(0x9a98b0);
    u32 mark=rd32(save+0x419c);
    return (mp_pc_active() || room==0x0804 || room==0x0402) && rd16(data_at(0x717008))==room &&
           (mp_pc_active() || (rd32(save+0x2498)==3 && (mark&0xfffff000)==0x46410000 && ((mark>>9)&7)<5)) &&
           !rd8(data_at(0x9006b0)) && !rd32(data_at(0xb1d5ec)) &&
           !rd64(data_at(0x2a11268)) && !rd64(data_at(0x9ba928)) && !rd8(data_at(0x9ba8d1)) &&
           !rd64(data_at(0x2a11478)) && !rd64(data_at(0x2a244d8)) && !rd8(data_at(0x2a11428)) &&
           !rd64(data_at(0x2ae9fa8)) && !rd32(data_at(0x2a10504));
}

enum { KAIRI_BLIZZARD_COST=12, KAIRI_BLIZZARD_MOTION=212, KAIRI_BLIZZARD_RETRY=18 };
static const char guest_blizzard_action[]="atk_blizzard";
static const unsigned magic_offsets[]={0x180,0x184,0x1bc,0x1c0};
static unsigned dash_frames,dash_recovery;
static uint32_t blizzard_first_refusal,blizzard_last_attempt;
static void advance_dash(void){
    if(dash_frames) --dash_frames;
    if(dash_recovery) --dash_recovery;
}
static int guest_action_locked(uintptr_t actor){
    unsigned motion=rd32(actor+0x184);
    int active=rd64(actor+0x4b0)!=0;
    return guest_motion_locked(motion,active) ||
           (active && motion==KAIRI_BLIZZARD_MOTION && mp_pc_kairi_guest()) ||
           (mp_pc_sora_guest() && sora_guest_strike(motion));
}

static int guest_dash_motion(uintptr_t actor,uintptr_t target,int starting,float *x,float *z){
    if(guest_action_locked(actor)) return 0;
    float from[3],to[3];
    memcpy(from,(void *)(actor+0x670),sizeof from);
    memcpy(to,(void *)(target+0x670),sizeof to);
    return guest_dash_step(from,to,starting,GUEST_DASH_STEP,x,z);
}

int practice_horizontal(u64 actor,u64 delta);
int mp_pc_defense_delta(uintptr_t actor,uintptr_t delta);
void mp_pc_sora_host_facing(uintptr_t actor,int attack_input);
static u64 companion_motion(u64 actor,u64 out,u64 c,u64 d){
    mp_pc_sora_host_facing(actor,0);
    u64 result=motion_original(actor,out,c,d);
    if(mp_pc_defense_delta(actor,result)) return result;
    if(practice_horizontal(actor,result)) return result;
    if(actor==driven_actor && actor && held && host_tick-held_tick<=6 &&
       rd64(data_at(0x2a239b0))==actor && rd64(data_at(0x2a11100))!=actor &&
       live_replica(actor) && in_friends_field(driven_room) && !practice_dummy_released()){
        if(mp_pc_custom_guest()) return result;
        if(!dash_frames && mp_pc_sora_guest() && sora_guest_strike(rd32(actor+0x184))) return result;
        float x=2.f*((held=='D')-(held=='A')), z=2.f*((held=='W')-(held=='S'));
        int left=mp_pc_arena()?mp_guest_reversal(0):0;
        if(dash_frames){
            uintptr_t target=rd64(data_at(0x2a11100));
            if(held=='?' || mp_pc_result() || !live_replica(target) ||
               !guest_dash_motion(actor,target,0,&x,&z)){
                dash_frames=0;
                x=z=0.f;
            }else{
                ((void (*)(uintptr_t,float))rmc_site(0x3b6560))(actor,atan2f(x,z));
            }
        }
        if(left){
            float at[3];memcpy(at,(void *)(actor+0x670),sizeof at);
            arena_reversal_delta(reversal_path,at[0],at[2],ARENA_REVERSAL_FRAMES+1-left,&x,&z);
        }else if(mp_pc_arena() && mp_guest_guard(0)){
            x=z=0.f;
        }else if(mp_pc_arena() && !mp_pc_result() && mp_pc_partner()==2 &&
                 rd32(actor+0x184)==203 && rd64(actor+0x4b0)){
            /* Leave a short step during the finisher windup. Cap the imported root travel. */
            float phase, native_x, native_z;
            memcpy(&phase,(void *)(actor+0x19c),4);
            memcpy(&native_x,(void *)result,4);
            memcpy(&native_z,(void *)(result+8),4);
            float travel=hypotf(native_x,native_z);
            if(phase>=0 && phase<14 && travel>0 && isfinite(travel)){
                float scale=fminf(1,2/travel);
                x=native_x*scale;
                z=native_z*scale;
            }
        }
        memcpy((void *)result,&x,4); memcpy((void *)(result+8),&z,4);
    }
    return result;
}

extern int friends_network_mode;
static int host_role;
static uintptr_t duel_actor,duel_sheet,manual_jump_actor;
static u32 original_team,last_attack;
static int queued_attack;
static int sora_guest_repeated_opener;
static unsigned practice_counter_frame;
static int practice_counter_pending,practice_defense_counted;
enum { ACTION_JUMP=1, GUEST_JUMP_ACTION=0x14 };

static void release_duel(void){
    mp_release_guest_blade();
    if(duel_actor && rd64(data_at(0x2a239b0))==duel_actor && live_replica(duel_actor) &&
       rd64(duel_actor+0x5c0)==duel_sheet && rd32(duel_actor+0x4dc)==2)
        wr32(duel_actor+0x4dc,original_team);
    queued_attack=0;
    sora_guest_repeated_opener=0;
    dash_frames=dash_recovery=0;
    duel_actor=manual_jump_actor=0;
}

static int duel_airborne(uintptr_t actor){
    return (u8)call4(0x3ba9a0,actor,0,0,0) || (rd32(actor+0x18c)&0x40);
}

static void duel_team(uintptr_t actor){
    if(!duel_actor){
        duel_actor=actor; duel_sheet=rd64(actor+0x5c0); original_team=rd32(actor+0x4dc);
        last_attack=host_tick-45;
    }
    wr32(actor+0x4dc,2);
}
void mp_start_jump(uintptr_t actor,int action,float height){
    ((void (*)(uintptr_t,float))rmc_site(0x3cbc30))(actor,height);
    call4(0x3b4da0,actor,action,0,0);
}
static void sora_guest_input(uintptr_t host,uintptr_t actor,int attack){
    unsigned motion=rd32(actor+0x184);
    if(dash_frames || guest_motion_locked(motion,0)) return;
    const SoraGuestStrike *strike=sora_guest_strike(motion);
    float phase;
    memcpy(&phase,(void *)(actor+0x19c),sizeof phase);
    int air=duel_airborne(actor);
    if(!air || motion!=724) sora_guest_repeated_opener=0;
    if(!attack){
        if((strike && phase>=strike->end-1) || motion==692 || motion==814)
            ((void (*)(uintptr_t,int,float,float))rmc_site(0x3c8cd0))(actor+0x158,air?18:0,0.f,0.f);
        return;
    }
    SoraGuestLink link=sora_guest_next_strike(motion,phase,air,sora_guest_repeated_opener);
    unsigned next=link.motion;
    if(!next) return;
    float from[3],to[3];
    memcpy(from,(void *)(actor+0x670),sizeof from);
    memcpy(to,(void *)(host+0x670),sizeof to);
    float dx=to[0]-from[0],dz=to[2]-from[2];
    if(isfinite(dx) && isfinite(dz) && (dx || dz))
        ((void (*)(uintptr_t,float))rmc_site(0x3b6560))(actor,atan2f(dx,dz));
    if(air) mp_start_jump(actor,1,sora_air_strike_lift(next));
    ((void (*)(uintptr_t,int,float,float))rmc_site(0x3c8cd0))(actor+0x158,next,0.f,0.f);
    sora_guest_repeated_opener=link.repeated_opener;
    queued_attack=0;
    last_attack=host_tick;
}
static void duel_input(uintptr_t host,uintptr_t actor,char key,int network_guest){
    uintptr_t row=call4(0x4ad270,rd32(actor+8),0,0,0);
    if(!row){ queued_attack=0; return; }
    const char *name=(const char *)(row+8);
    int sora=mp_pc_sora_guest() && !strcmp(name,"AR_SORA");
    if(!sora && (mp_pc_arena()?(strcmp(name,"N_PO010_RTN") && strcmp(name,"HM_ROX_RTN") && strcmp(name,"MP_AXEL_RTN") &&
                      strcmp(name,"MP_KAIRI_RTN")):strcmp(name,"N_PO010_BTL"))) return;
    duel_team(actor);
    int arena=mp_pc_arena();
    if(network_guest && arena) mp_update_guest_blade(actor);
    int recoiling=arena && network_guest && mp_pc_guard_recoiling(1);
    if(key=='V' || key=='G' || key=='J') queued_attack=0;
    if(key=='M'){
        if(!arena || !network_guest || !mp_pc_kairi_guest() || strcmp(name,"MP_KAIRI_RTN")) return;
        queued_attack='M';
        blizzard_first_refusal=0;
    }else if(arena && network_guest && key=='F' && (!sora || held!='F')) queued_attack='F';
    int blizzard=queued_attack=='M';
    uintptr_t sheet=blizzard?rd64(actor+0x5c0):0;
    if(blizzard && (!sheet || (s32)rd32(sheet+0x180)<=0 || duel_airborne(actor))){
        queued_attack=0;
        return;
    }
    if(recoiling || (arena && mp_guest_reversal(0))) return;
    if(arena && key=='V'){
        if(guest_action_locked(actor)) return;
        float a[3],b[3],yaw;
        memcpy(a,(void *)(actor+0x670),sizeof a);
        memcpy(b,(void *)(host+0x670),sizeof b);
        memcpy(&yaw,(void *)(actor+0x68c),sizeof yaw);
        float dx=a[0]-b[0],dz=a[2]-b[2];
        float heading=arena_reversal_heading(dx,dz,yaw);
        if(!isfinite(heading) || !mp_guest_reversal(1)) return;
        dash_frames=0;
        reversal_path=arena_reversal_path(a[0],a[2],heading);
        ((void (*)(uintptr_t,float))rmc_site(0x3b6560))(actor,heading);
        ((void (*)(uintptr_t,int,float,float))rmc_site(0x3c8cd0))(actor+0x158,sora?814:2,0.f,0.f);
        last_attack=host_tick-45;
        return;
    }
    if(arena && key=='G'){
        if(!guest_action_locked(actor) && !mp_guest_guard(0) && mp_guest_guard(1)){
            dash_frames=0;
            float target[3],position[3];
            memcpy(target,(void *)(host+0x670),sizeof target);
            memcpy(position,(void *)(actor+0x670),sizeof position);
            float dx=target[0]-position[0],dz=target[2]-position[2];
            if(isfinite(dx) && isfinite(dz) && (dx || dz))
                ((void (*)(uintptr_t,float))rmc_site(0x3b6560))(actor,atan2f(dx,dz));
            if(sora || !strcmp(name,"MP_AXEL_RTN")){
                u64 bank=rd64(actor+0x158);
                unsigned motion=sora?692:215;
                if(bank && call4(0x40d7a0,bank,motion,0,0))
                    ((void (*)(uintptr_t,int,float,float))rmc_site(0x3c8cd0))(actor+0x158,motion,0.f,0.f);
            }
        }
        return;
    }
    if(arena && mp_guest_guard(0)) return;
    int cpu_aerial=arena && !network_guest && !sora && key=='J';
    if(key=='J' && arena && !cpu_aerial){
        if(guest_action_locked(actor) || duel_airborne(actor)) return;
        dash_frames=0;
        mp_start_jump(actor,sora?ACTION_JUMP:GUEST_JUMP_ACTION,sora?SORA_JUMP_HEIGHT:140.f);
        /* Roxas, Xion and Axel use companion aerial scripts with their own takeoff. */
        if(network_guest && (!strcmp(name,"HM_ROX_RTN") || !strcmp(name,"N_PO010_RTN") || !strcmp(name,"MP_AXEL_RTN")))
            manual_jump_actor=actor;
        if(!sora) ((void (*)(uintptr_t,int,float,float))rmc_site(0x3c8cd0))(actor+0x158,3,0.f,0.f);
        return;
    }
    int manual_dash=arena && key=='H';
    if(manual_dash){
        queued_attack=0;
        if(!mp_guest_reversal_ready()) return;
    }
    if(sora && !manual_dash){
        /* Practice chooses its attack again each frame from the current spacing. */
        sora_guest_input(host,actor,network_guest?queued_attack:key=='F');
        return;
    }
    blizzard=queued_attack=='M';
    if(blizzard){
        if(blizzard_first_refusal && host_tick-blizzard_first_refusal>=KAIRI_BLIZZARD_RETRY){
            queued_attack=0;
            return;
        }
        if(blizzard_last_attempt==host_tick) return;
    }
    if((!manual_dash && !cpu_aerial && key!='F' && !(network_guest && arena && queued_attack)) ||
       (!manual_dash && host_tick-last_attack<45) || (!sora && !rd64(actor+0x4a0))) return;
    int aerial=arena && (cpu_aerial || duel_airborne(actor));
    if(manual_dash || (network_guest && arena)){
        float dx,dz;
        if(dash_frames || guest_action_locked(actor)) return;
        queued_attack=0;
        if(!blizzard && (manual_dash || !aerial) && !dash_recovery && guest_dash_motion(actor,host,!manual_dash,&dx,&dz)){
            dash_frames=GUEST_DASH_FRAMES;
            dash_recovery=GUEST_DASH_RECOVERY;
            ((void (*)(uintptr_t,float))rmc_site(0x3b6560))(actor,atan2f(dx,dz));
            ((void (*)(uintptr_t,int,float,float))rmc_site(0x3c8cd0))(actor+0x158,sora?8:2,0.f,0.f);
            return;
        }
    }
    if(manual_dash) return;
    const char *action=blizzard?guest_blizzard_action:arena?(aerial?"atk_combo_a":"atk_combo_g"):"atk_fire";
    uintptr_t cast=0;
    if(blizzard){
        cast=call4(0x3ca700,rd64(actor+0x4a0),(uintptr_t)action,0,0);
        if(!cast) return;
        float from[3],to[3];
        memcpy(from,(const void *)(actor+0x670),sizeof from);
        memcpy(to,(const void *)(host+0x670),sizeof to);
        float dx=to[0]-from[0],dz=to[2]-from[2];
        if(isfinite(dx) && isfinite(dz) && (dx || dz))
            ((void (*)(uintptr_t,float))rmc_site(0x3b6560))(actor,atan2f(dx,dz));
    }
    static _Alignas(16) unsigned char target[32];
    call4(0x3bda50,target,0,0,0);
    call4(0x3bee60,target,host,0,0);
    call4(0x1b8070,actor,1,target,0);
    unsigned motion=rd32(actor+0x184);
    if(network_guest && aerial && actor==manual_jump_actor && (motion==3 || motion==4)){
        /* The companion combo starts its own takeoff. Release only the manual Jump action. */
        uintptr_t active=call4(0x4ad270,rd32(actor+0xc),0,0,0);
        if(active && (active==call4(0x409d20,GUEST_JUMP_ACTION,0,0,0) ||
                      active==call4(0x409d20,ACTION_JUMP,0,0,0)))
            call4(0x3b4da0,actor,0,0,0);
        manual_jump_actor=0;
    }
    call4(0x3cae60,actor+0x390,action,0,0);
    if(blizzard){
        blizzard_last_attempt=host_tick;
        if(rd64(actor+0x4a8)!=cast || !rd64(actor+0x4b0)){
            if(!blizzard_first_refusal) blizzard_first_refusal=host_tick;
            queued_attack='M';
            return;
        }
        unsigned mp=rd32(sheet+0x180);
        call4(0x3d3cf0,actor,(u32)-(KAIRI_BLIZZARD_COST+(mp==KAIRI_BLIZZARD_COST)),0,0);
    }
    last_attack=host_tick;
}
void coop_network_plan(void){
    extern void practice_plan(void);practice_plan();
    char role[8],invite[17];
    host_role=GetEnvironmentVariableA("KHNMC_COOP_ROLE",role,sizeof role)==4 && !strcmp(role,"host") &&
              GetEnvironmentVariableA("KHNMC_COOP_INVITE",invite,sizeof invite)==16 &&
              strspn(invite,"0123456789abcdef")==16;
    rmc_hook(0x3b7ca0,companion_motion,(void **)&motion_original);
}

static void host_frame(SOCKET link,const char *header){
    static u32 epoch,ack;
    static uintptr_t main_actor;
    host_tick++;
    int arena=mp_pc_arena();
    if(!arena) mp_guest_guard_tick();
    advance_dash();
    uint16_t room=rd16(data_at(0x717008));
    uintptr_t host=0,guest=0;
    if(friends_network_mode && in_friends_field(room)){
        host=rd64(data_at(0x2a11100)); guest=rd64(data_at(0x2a239b0));
        if(!live_replica(host) || !live_replica(guest) || guest==host) host=guest=0;
    }
    if(!guest) room=0;
    if(manual_jump_actor && (guest!=manual_jump_actor || mp_pc_result() || rd32(guest+0x184)<3 || rd32(guest+0x184)>4))
        manual_jump_actor=0;
    int duel=friends_network_mode==2 && (mp_pc_active() || room==0x0402);
    if(duel_actor && (!duel || guest!=duel_actor || rd64(guest+0x5c0)!=duel_sheet ||
       host_tick-held_tick>6)) release_duel();
    if(main_actor!=host || driven_actor!=guest || room!=driven_room){
        epoch++; ack=0; held=0; queued_attack=roster_action_count=0; driven_room=room; main_actor=host; driven_actor=guest;
        roster_snapshot_tick=roster_guest_hit_snapshot=0;
    }
    ULONGLONG now=GetTickCount64();
    enum { PACKETS_PER_FRAME=32 };
    char companion_actions[PACKETS_PER_FRAME];
    char companion_previous=held;
    unsigned companion_action_count=0;
    for(unsigned i=0;i<PACKETS_PER_FRAME;i++){
        unsigned char p[32];
        int n=recv(link,(char *)p,sizeof p,0);
        if(n==SOCKET_ERROR) break;
        if(n!=31 || memcmp(p,"G1",2) || memcmp(p+2,header+2,16)) continue;
        if(arena) mp_pc_lobby(p[30]);
        if(!guest) continue;
        u32 e=ntohl(rd32((uintptr_t)p+18)),seq=ntohl(rd32((uintptr_t)p+22));
        u32 snapshot_age=host_tick-ntohl(rd32((uintptr_t)p+26));
        if(e!=epoch || seq<=ack || snapshot_age>60 ||
           !p[30] || !strchr(arena?"WASD.FHMJGV?":duel?"WASD.F":"WASD.",p[30])) continue;
        if(duel){
            if(p[30]=='?'){
                mp_round_clock(now,0);
                roster_action_count=companion_action_count=0;
                companion_previous='?';
                queued_attack=dash_frames=0;
            }else if(mp_pc_custom_guest()){
                char key=p[30];
                if(key=='G' || key=='V') discard_roster_attacks(1);
                /* A retry can arrive for the first time after the hit that interrupted it. */
                if(key=='F' && roster_guest_hit_snapshot &&
                   snapshot_age>=host_tick-roster_guest_hit_snapshot) key='.';
                if(roster_action_count<sizeof roster_actions && strchr("FHJGV",key))
                    roster_actions[roster_action_count++]=key;
            }else if(arena) companion_actions[companion_action_count++]=p[30];
            else if(!mp_pc_result()) duel_input(host,guest,p[30],1);
            else queued_attack=dash_frames=0;
        }
        held=p[30]; held_tick=host_tick; ack=seq;
    }
    if(arena){
        int ready=guest && ack && held!='?' && host_tick-held_tick<=6;
        mp_round_clock(now,ready);
        if(ready && !mp_pc_result()){
            mp_guest_guard_tick();
            mp_pc_combat_tick(host,guest);
            /* Retain each packet's attack edge even when several arrive together. */
            if(companion_action_count){
                held=companion_previous;
                for(unsigned i=0;i<companion_action_count;i++){
                    duel_input(host,guest,companion_actions[i],1);
                    held=companion_actions[i];
                }
            }
        }
        if(!ready || mp_pc_result()) queued_attack=roster_action_count=dash_frames=0;
        else if(duel){
            char key=held && strchr("WASD",held)?held:'.';
            if(mp_pc_custom_guest()){
                duel_team(guest);
                if(roster_action_count){
                    key=roster_actions[0];
                    memmove(roster_actions,roster_actions+1,--roster_action_count);
                }
            }
            else if(queued_attack || mp_pc_sora_guest()) duel_input(host,guest,'.',1);
            mp_pc_roster_input(host,guest,key);
        }
    }
    if(guest && duel && ack) mp_pc_host_gauges(rd64(host+0x5c0),rd64(guest+0x5c0));
    if(host_tick%3==0){
        roster_snapshot_tick=host_tick;
        unsigned char p[POSE_SNAPSHOT_SIZE]={0};
        uintptr_t base=(uintptr_t)p;
        memcpy(p,header,18); p[0]='H';
        wr32(base+18,htonl(epoch)); wr32(base+22,htonl(host_tick)); wr32(base+26,htonl(ack));
        int result=mp_pc_result();
        /* The results menu suspends field input while the guest still needs the final snapshot. */
        uint16_t snapshot_room=arena && result?rd16(data_at(0x717008)):room;
        p[30]=snapshot_room>>8; p[31]=(u8)snapshot_room;
        p[32]=result?result:mp_pc_arena() && mp_pc_partner()>=0 && (!guest || !ack)?mp_pc_lobby_state():!!guest;
        if(guest){
            uintptr_t actors[]={host,guest};
            for(int i=0;i<2;i++){
                for(int j=0;j<3;j++) wr32(base+33+i*16+j*4,htonl(rd32(actors[i]+0x670+j*4)));
                if(!mp_pc_arena()) wr32(base+45+i*16,htonl(rd32(rd64(actors[i]+0x5c0))));
            }
        }
        if(mp_pc_arena()){
            if(result) mp_pc_write_score(p+33);
            for(int i=0;i<2;i++) wr32(base+45+i*16,htonl(mp_pc_wire_hp(i)));
        }
        send(link,(char *)p,HOST_SNAPSHOT_SIZE,0);
        if(guest && mp_pc_arena() && p[32]==1){
            /* The original relay and earlier guests can still use the H1 snapshot. */
            p[1]='2';
            wr32(base+65,htonl(rd32(host+0x68c)));
            wr32(base+69,htonl(rd32(guest+0x68c)));
            uintptr_t actors[]={host,guest};
            for(int i=0;i<2;i++){
                wr32(base+73+8*i,htonl(snapshot_model(actors[i])));
                wr32(base+77+8*i,htonl(rd32(actors[i]+0x184)));
            }
            send(link,(char *)p,POSE_SNAPSHOT_SIZE,0);
            if(mp_pc_kairi_guest() && ack && held!='?' && host_tick-held_tick<=6){
                uintptr_t sheet=rd64(guest+0x5c0),actions=rd64(guest+0x4a0);
                unsigned max=rd32(sheet+0x184);
                if(max && max<=255 && rd32(sheet+0x180)<=max && actions &&
                   call4(0x3ca700,actions,(uintptr_t)guest_blizzard_action,0,0)){
                    p[1]='3';
                    for(unsigned i=0;i<sizeof magic_offsets/sizeof *magic_offsets;i++)
                        wr32(base+MAGIC_SNAPSHOT_FIELDS+4*i,htonl(rd32(sheet+magic_offsets[i])));
                    send(link,(char *)p,MAGIC_SNAPSHOT_SIZE,0);
                }
            }
        }
    }
}

static void mirror_positions(const char *state) {
    uint16_t room=((uint16_t)(unsigned char)state[30]<<8) | (unsigned char)state[31];
    int result=mp_pc_arena() && state[32]>=2 && state[32]<=4;
    if(state[32]!=1 && !result) return;
    if(!in_friends_field(room)) return;
    uintptr_t actors[]={rd64(data_at(0x2a11100)),rd64(data_at(0x2a239b0))};
    if (actors[0]==actors[1] || !live_replica(actors[0]) || !live_replica(actors[1])) return;
    float positions[2][3];
    for (int i=0;i<2;i++)
        for (int axis=0;axis<3;axis++) {
            uint32_t bits;
            memcpy(&bits,state+33+i*16+axis*4,4);
            bits=ntohl(bits);
            memcpy(&positions[i][axis],&bits,4);
            if (!isfinite(positions[i][axis]) || fabsf(positions[i][axis])>1000000) return;
        }
    if(mp_pc_arena())
        mp_pc_guest_gauges(rd64(actors[0]+0x5c0),rd64(actors[1]+0x5c0));
    if(result) return;
    for (int i=0;i<2;i++)
        memcpy((void *)(actors[i]+0x670),positions[i],sizeof positions[i]);
}

static void mirror_pose(const char *state){
    uint16_t room=((uint16_t)(unsigned char)state[30]<<8) | (unsigned char)state[31];
    if(!mp_pc_arena() || state[32]!=1 || !in_friends_field(room)) return;
    uintptr_t actors[]={rd64(data_at(0x2a11100)),rd64(data_at(0x2a239b0))};
    if(actors[0]==actors[1] || !live_replica(actors[0]) || !live_replica(actors[1])) return;
    float yaw[2];
    if(!snapshot_headings(ntohl(rd32((uintptr_t)state+65)),ntohl(rd32((uintptr_t)state+69)),yaw)) return;
    for(int i=0;i<2;i++){
        snapshot_apply_pose(actors[i],ntohl(rd32((uintptr_t)state+73+8*i)),
                            ntohl(rd32((uintptr_t)state+77+8*i)),yaw[i]);
    }
}

static int initialized;
static SOCKET link=INVALID_SOCKET;
void coop_menu_close(void){
    if(link!=INVALID_SOCKET){closesocket(link);link=INVALID_SOCKET;WSACleanup();}
    release_duel();
    driven_actor=0; held=0;host_role=0;
}
int coop_menu_start(const char *invite,int guest,int coop){
    char ip[16];
    struct in_addr addr;
    DWORD n=GetEnvironmentVariableA("KHNMC_COOP_RELAY",ip,sizeof ip);
    if(!n || n>=sizeof ip || inet_pton(AF_INET,ip,&addr)!=1) return 0;
    if(link!=INVALID_SOCKET){ closesocket(link);WSACleanup();link=INVALID_SOCKET; }
    if(!SetEnvironmentVariableA("KHNMC_COOP_INVITE",invite)) return 0;
    host_role=!guest;friends_network_mode=coop?1:2;initialized=0;
    return 1;
}
/* Development controller. Open the UDP socket on the first game frame. */
int practice_live(uintptr_t actor){return live_replica(actor);}
int practice_player_windup(u64 actor);
int practice_player_guard_ready(u64 actor);
int practice_player_recovery(u64 actor);
void practice_note_companion_counter(void){
    if(practice_defense_counted) return;
    practice_defense_counted=1;
    practice_counter_pending=1;
    practice_counter_frame=host_tick;
}
void practice_clear_companion_counter(void){practice_counter_pending=0;}
void practice_companion(uintptr_t host,uintptr_t guest,int level,int reset){
    static unsigned last_defense,defense_delay,last_punish;
    static char defense;
    if(reset || driven_actor!=guest || !level){
        queued_attack=0;
        sora_guest_repeated_opener=0;
        dash_frames=dash_recovery=0;
        last_defense=host_tick-26;
        defense_delay=26;
        last_punish=host_tick-36;
        practice_counter_pending=practice_defense_counted=0;
        defense='G';
    }
    else advance_dash();
    mp_guest_guard_tick();
    if(level>=PRACTICE_EXPERT && mp_pc_guard_recoiling(1)){
        dash_frames=0;
        held='.';
        held_tick=++host_tick;
        return;
    }
    float player[3],cpu[3];
    memcpy(player,(void *)(host+0x670),sizeof player);
    memcpy(cpu,(void *)(guest+0x670),sizeof cpu);
    float x=player[0]-cpu[0],y=player[1]-cpu[1],z=player[2]-cpu[2];
    float distance=hypotf(x,z);
    unsigned elapsed=duel_actor==guest?host_tick+1-last_attack:120;
    int dash_ready=!dash_recovery && mp_guest_reversal_ready();
    char key=practice_cpu_input(level,x,y,z,elapsed,dash_ready);
    int punish=0;
    if(host_tick-practice_counter_frame>=PRACTICE_COUNTER_WINDOW) practice_counter_pending=0;
    float counter_range=level==PRACTICE_MASTER?(mp_pc_partner()==2?85.f:135.f):165.f;
    int counter_ready=level>=PRACTICE_EXPERT && practice_counter_pending && fabsf(y)<=110.f &&
        isfinite(distance) && !dash_frames &&
        !mp_guest_guard(0) && !mp_guest_reversal(0) && !guest_action_locked(guest) && !duel_airborne(guest);
    unsigned delay=level==PRACTICE_MASTER?defense_delay:26;
    int reacting=level>=PRACTICE_HARD && (!counter_ready || distance>counter_range || level==PRACTICE_MASTER) &&
        host_tick-last_defense>=delay && distance<230.f &&
        fabsf(y)<=185.f && !guest_action_locked(guest) &&
        !duel_airborne(guest) && practice_player_windup(host);
    if(reacting) key=defense=='G' && !practice_player_guard_ready(host)?'.':defense;
    else if(counter_ready){
        if(distance>counter_range){
            if(key!='H') key=practice_cpu_heading(x,z);
        }
        else{
            last_attack=host_tick-45;
            key='F';
        }
    }
    else if(dash_frames || (key=='H' && duel_airborne(guest))) key='.';
    else if(elapsed>=45 && host_tick-last_punish>=36 && practice_cpu_can_punish(level,distance,y) &&
            !duel_airborne(guest) && practice_player_recovery(host)){
        key='F';
        punish=1;
    }else if(practice_cpu_aerial(level,x,y,z,elapsed)) key='J';
    int sora=mp_pc_sora_guest();
    if(sora && level && !reacting){
        unsigned motion=rd32(guest+0x184);
        const SoraGuestStrike *strike=sora_guest_strike(motion);
        float phase;
        memcpy(&phase,(void *)(guest+0x19c),sizeof phase);
        int air=duel_airborne(guest);
        int close=x*x+z*z<=110.f*110.f && fabsf(player[1]-cpu[1])<=185.f;
        if(strike && phase<strike->end-1)
            key=close && strike->next && (motion>=724)==air &&
                sora_guest_next_strike(motion,phase,air,sora_guest_repeated_opener).motion?'F':'.';
        else if(air) key=close?'F':'.';
    }
    if(key=='F' || key=='J'){
        unsigned motion=rd32(guest+0x184);
        if(guest_action_locked(guest) && !(sora && key=='F' && sora_guest_strike(motion))) key='.';
        else if(x || z) ((void (*)(uintptr_t,float))rmc_site(0x3b6560))(guest,atan2f(x,z));
    }
    driven_actor=guest;driven_room=rd16(data_at(0x717008));held=key;held_tick=++host_tick;
    if(level) mp_update_guest_blade(guest);
    duel_input(host,guest,key,0);
    if(duel_actor==guest && last_attack==host_tick){
        if(punish) last_punish=host_tick;
        if(counter_ready && key=='F') practice_counter_pending=0;
    }
    if((key=='G' && mp_guest_guard(0)) || (key=='V' && mp_guest_reversal(0))){
        last_defense=host_tick;
        practice_defense_counted=0;
        if(level==PRACTICE_MASTER) defense_delay=key=='G'?ARENA_GUARD_REARM:ARENA_REVERSAL_REARM;
        defense=key=='G'?'V':'G';
    }
}
void coop_guest_frame(void) {
    extern int practice_frame(void);
    if(practice_frame())return;


    static char command[31] = {'G','1'};
    static char attack_retry[sizeof command];
    static struct guest_pad pad_state;
    static uint32_t sequence,tick,pose_tick,magic_tick,magic_epoch;
    /* Snapshots are sent every three host frames. Allow for arrival jitter. */
    enum { GUEST_SNAPSHOT_GRACE_MS=250, GUEST_SEND_MS=33, GUEST_ATTACK_RETRY_MS=15 };
    static ULONGLONG sent, reported, received, attack_sent;
    if (!initialized) {
        char ip[16], invite[17];
        pad_state=(struct guest_pad){0};
        attack_sent=0;
        sequence=tick=pose_tick=magic_tick=magic_epoch=0;sent=reported=received=0;initialized = 1;
        if (GetEnvironmentVariableA("KHNMC_COOP_INVITE", invite, sizeof invite) != 16 ||
            strspn(invite, "0123456789abcdef") != 16) return;
        DWORD size = GetEnvironmentVariableA("KHNMC_COOP_RELAY", ip, sizeof ip);
        if (!size || size >= sizeof ip) return;
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2,2), &wsa)) return;
        struct sockaddr_in relay = {.sin_family=AF_INET, .sin_port=htons(39751)};
        u_long nonblocking = 1;
        link = socket(AF_INET, SOCK_DGRAM, 0);
        if (link == INVALID_SOCKET || inet_pton(AF_INET, ip, &relay.sin_addr) != 1 ||
            connect(link, (struct sockaddr *)&relay, sizeof relay) ||
            ioctlsocket(link, FIONBIO, &nonblocking)) {
            if (link != INVALID_SOCKET) closesocket(link);
            link = INVALID_SOCKET;
            WSACleanup();
            OutputDebugStringA("Friends relay connection setup failed");
            return;
        }
        memcpy(command+2, invite, 16);
    }
    if (link == INVALID_SOCKET) return;
    if(host_role){ host_frame(link,command); return; }
    if(!friends_network_mode) return;
    ULONGLONG now = GetTickCount64();
    int snapshot_fresh=tick && now-received<GUEST_SNAPSHOT_GRACE_MS;
    for (int i = 0; i < 32; i++) {
        char p[POSE_SNAPSHOT_SIZE+1];
        int n = recv(link, p, sizeof p, 0);
        if (n == SOCKET_ERROR) break;
        int magic=n==MAGIC_SNAPSHOT_SIZE && !memcmp(p,"H3",2);
        int pose=n==POSE_SNAPSHOT_SIZE && !memcmp(p,"H2",2);
        if((!magic && !pose && (n!=HOST_SNAPSHOT_SIZE || memcmp(p,"H1",2))) ||
           memcmp(p+2,command+2,16)) continue;
        uint32_t wire;
        memcpy(&wire,p+22,4);
        uint32_t incoming=ntohl(wire);
        if(magic){
            unsigned packet_room=((unsigned char)p[30]<<8)|(unsigned char)p[31];
            if(snapshot_fresh && !mp_pc_result() && p[32]==1 && mp_pc_kairi_guest() &&
               packet_room && packet_room==(unsigned)mp_pc_room() && incoming>=tick &&
               incoming>magic_tick && !memcmp(p+18,command+18,4) && in_friends_field(packet_room)){
                uint32_t words[4];
                for(unsigned i=0;i<sizeof words/sizeof *words;i++)
                    words[i]=ntohl(rd32((uintptr_t)p+MAGIC_SNAPSHOT_FIELDS+4*i));
                uintptr_t actor=rd64(data_at(0x2a239b0));
                uintptr_t sheet=live_replica(actor)?rd64(actor+0x5c0):0;
                if(sheet && snapshot_magic_valid(words)){
                    for(unsigned i=0;i<sizeof words/sizeof *words;i++) wr32(sheet+magic_offsets[i],words[i]);
                    magic_tick=incoming;
                    magic_epoch=ntohl(rd32((uintptr_t)p+18));
                }
            }
            continue;
        }
        if(pose && snapshot_pose_due(incoming,tick,pose_tick)){
            mirror_pose(p);
            pose_tick=incoming;
        }
        if(incoming<=tick) continue;
        /* A snapshot can arrive on the first callback after the gap. */
        if(!snapshot_fresh || memcmp(p+18,command+18,4)){
            if(!snapshot_fresh) guest_suspend_buttons(&pad_state);
            else pad_state.attack_pending=0;
            attack_sent=0;
        }
        uint32_t ack=ntohl(rd32((uintptr_t)p+26));
        if(attack_sent && ack>=ntohl(rd32((uintptr_t)attack_retry+22))) attack_sent=0;
        snapshot_fresh=1;
        received=now;
        tick=incoming;
        if(mp_pc_snapshot((unsigned char)p[32],((unsigned char)p[30]<<8)|(unsigned char)p[31],
                          ntohl(rd32((uintptr_t)p+45)),ntohl(rd32((uintptr_t)p+61)))){
            mp_pc_read_score((const unsigned char *)p+33);
            mirror_positions(p);
        }
        memcpy(command+18,p+18,4);
        memcpy(command+26,p+22,4);
        if (now-reported >= 1000) {
            char message[128];
            snprintf(message,sizeof message,"Friends host tick %u, accepted input %u, room %02x:%02x, ready %d",
                     tick, (unsigned)ack, (unsigned char)p[31], (unsigned char)p[30], p[32]);
            OutputDebugStringA(message);
            reported=now;
        }
    }
    int focused=game_window_focused();
    XINPUT_GAMEPAD pad=focused?read_pad():(XINPUT_GAMEPAD){0};
    int arena=mp_pc_arena();
    int room=mp_pc_room();
    int field_ready=arena && room && in_friends_field(room) && live_replica(rd64(data_at(0x2a239b0)));
    if(focused && arena) arena_keyboard(&pad);
    int coop_attack=!arena && focused && ((pad.wButtons&XINPUT_GAMEPAD_A) || GetAsyncKeyState('F')<0);
    int controls_live=focused && field_ready && snapshot_fresh && !mp_pc_result();
    if(controls_live){
        int blizzard=magic_tick && mp_pc_kairi_guest() && magic_epoch==ntohl(rd32((uintptr_t)command+18));
        guest_sample_arena(&pad_state,pad.wButtons,pad.bLeftTrigger,pad.bRightTrigger,blizzard);
    }else guest_suspend_buttons(&pad_state);
    if(attack_sent){
        ULONGLONG age=now-attack_sent;
        if(!controls_live || pad_state.defense_pending || pad_state.jump_pending || age>=2*GUEST_SEND_MS)
            attack_sent=0;
        /* The host discards the same sequence if the original already arrived. */
        else if(age>=GUEST_ATTACK_RETRY_MS && send(link,attack_retry,sizeof attack_retry,0)==sizeof attack_retry)
            attack_sent=0;
    }
    if(now-sent<GUEST_SEND_MS) return;
    sent=now;
    uint32_t wire = htonl(++sequence);
    memcpy(command+22,&wire,4);
    char direction='.';
    if(focused){
        if(!arena) direction=keyboard_direction();
        if(direction=='.'){
            if(abs(pad.sThumbLX)>8000 && abs(pad.sThumbLX)>=abs(pad.sThumbLY)) direction=pad.sThumbLX>0?'D':'A';
            else if(abs(pad.sThumbLY)>8000) direction=pad.sThumbLY>0?'W':'S';
        }
    }
    struct guest_pad after_send=pad_state;
    command[30]=guest_command(&after_send,coop_attack,direction);
    if(arena && room && !field_ready) command[30]='?';
    if(arena && !room) command[30]=mp_pc_pick();
    if(send(link,command,sizeof command,0)==sizeof command){
        pad_state=after_send;
        attack_sent=0;
        if(controls_live && (command[30]=='F' || command[30]=='M')){
            memcpy(attack_retry,command,sizeof command);
            attack_sent=now;
        }
    }
}
