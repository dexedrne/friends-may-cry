/* Arena pages for the four native PC save-list widgets. */
#pragma once
#include <math.h>
#include "arena_defense.h"
#include "guest_dash.h"
#include <stdio.h>
#include <string.h>
enum mp_page { MP_VERSUS, MP_SETUP, MP_RULES, MP_ROLE, MP_HOST, MP_KEYS, MP_DIGIT, MP_JOIN, MP_PRACTICE, MP_OPTIONS, MP_GAUNTLET, MP_APPEARANCE, MP_NETWORK_APPEARANCE, MP_CRITICAL, MP_CHALLENGES, MP_SOLO };
enum mp_action { MP_STAY, MP_CREATE, MP_CONNECT };
enum dummy_response { DUMMY_PASSIVE, DUMMY_GUARD, DUMMY_REVERSAL, DUMMY_MIXED, DUMMY_RECOVERY_GUARD };
#include "arena_roster.h"
static const char *const mp_arenas[]={"Sandlot","Struggle Sandlot","Coliseum","Station Plaza"};
static const unsigned short mp_places[]={0x0402,0x0502,0x0006,0x0802};
enum { LEGACY_NETWORK_ARENAS=3, STATION_PLAZA=3, PRACTICE_ARENAS=sizeof(mp_places)/sizeof(*mp_places) };
_Static_assert(sizeof(mp_arenas)/sizeof(*mp_arenas)==PRACTICE_ARENAS,"arena labels must match rooms");
enum { GAUNTLET_SECONDS=90, PRACTICE_HP=360, LONG_DUEL_HP_INDEX=3, LEGACY_INVITES=486 };
enum { NETWORK_HP_LIMITS=LONG_DUEL_HP_INDEX+1, SORA_INVITES=0xb00, LARXENE_INVITES=0xb80, RIKU_INVITES=0xc00, KAIRI_INVITES=0xe00,
       FIGHTER_RULES=LEGACY_NETWORK_ARENAS*3*NETWORK_HP_LIMITS*3, KAIRI_PICK='k', LARXENE_PICK='l', RIKU_PICK='r', SORA_PICK='z', RIKU_READY=64 };
_Static_assert(SORA_INVITES+FIGHTER_RULES<=LARXENE_INVITES,"Sora and Larxene invite ranges overlap");
_Static_assert(LARXENE_INVITES+FIGHTER_RULES<=RIKU_INVITES,"Larxene and Riku invite ranges overlap");
enum { MP_HP_200=NETWORK_HP_LIMITS, MP_HP_240 };
static const int mp_hp[]={40,80,120,PRACTICE_HP,200,240}, mp_seconds[]={30,60,120};
#define EXTENDED_HP_INVITE_SUFFIX "fffd"
#define CRITICAL_INVITE_SUFFIX "fffc"
#define STATION_INVITE_SUFFIX "fffb"
#define AXEL_INVITE_SUFFIX "fffa"
enum { HP_PRESETS=sizeof mp_hp/sizeof *mp_hp };
static const char mp_hex[]="0123456789abcdef";
static struct mp_settings {
    enum mp_page screen;
    int coop, fighter, arena, rounds, hp, time, bank, cpu, level, unlimited, practice_time, practice_gap, critical;
    int gauntlet_fighter, solo_look, riku_look[2], axel_host_chakrams;
    enum dummy_response dummy_response;
    char code[17];
} mp={.hp=LONG_DUEL_HP_INDEX,.time=2};
static int saved_practice_fighter=-1,saved_practice_arena,saved_practice_looks[2];
static void restore_practice_selection(void){
    if(saved_practice_fighter<0) return;
    mp.fighter=saved_practice_fighter;
    mp.arena=saved_practice_arena;
    memcpy(mp.riku_look,saved_practice_looks,sizeof mp.riku_look);
    saved_practice_fighter=-1;
}
static const struct {const char *label,*body[2];} riku_looks[]={
    {"Hooded",{"AR_N_EX940_BTL","AG_N_EX940_BTL"}},
    {"KH3",{"AR_SOLO_RIKU","AG_SOLO_RIKU"}},
    {"KH2",{"AR_SOLO_RIKU_KH2","AG_SOLO_RIKU_KH2"}},
    {"Dark",{"AR_SOLO_RIKU_DARK","AG_SOLO_RIKU_DARK"}}
};
enum { RIKU_LOOKS=sizeof riku_looks/sizeof *riku_looks };
_Static_assert(RIKU_INVITES+RIKU_LOOKS*FIGHTER_RULES<=KAIRI_INVITES,"Riku and Kairi invite ranges overlap");
enum { STATION_INVITE_RULES=3*3, INVITE_RULES=LEGACY_NETWORK_ARENAS*STATION_INVITE_RULES,
       EXTENDED_HP_RULES=INVITE_RULES*2, EXTENDED_HP_RIKU=MP_SORA+1 };
_Static_assert((EXTENDED_HP_RIKU+RIKU_LOOKS)*EXTENDED_HP_RULES<=0x1000,"extended HP invite settings must fit");
_Static_assert((EXTENDED_HP_RIKU+RIKU_LOOKS)*INVITE_RULES*HP_PRESETS<=0x10000,"Critical invite settings must fit");
_Static_assert((EXTENDED_HP_RIKU+RIKU_LOOKS)*STATION_INVITE_RULES*HP_PRESETS*2<=0x1000,"Station Plaza invite settings must fit");
static int mp_max_hp(void){return mp_hp[mp.hp]/(mp.critical && !mp.coop?2:1);}
static unsigned mp_riku_ready;
static unsigned mp_riku_practice_ready[2];
static int mp_riku_shared_profile;
static int mp_advanced_cpu(void){
    return !mp_is_boss(mp.cpu) || mp.cpu==MP_LARXENE || (mp.cpu==MP_RIKU && mp_riku_shared_profile);
}
static int mp_larxene_ready;
static int mp_larxene_versus_ready(void){return mp_larxene_ready && !mp.coop;}
static unsigned mp_riku_look_bit(int look){return look>=0 && look<RIKU_LOOKS?1u<<look:0;}
static int mp_riku_look_ready(int look){return (mp_riku_ready&mp_riku_look_bit(look))!=0;}
static void mp_next_riku_look(int *pick,unsigned available){
    int current=mp_riku_look_bit(*pick)?*pick:-1;
    for(int i=1;i<=RIKU_LOOKS;i++){
        int look=(current+i)%RIKU_LOOKS;
        if(available&(1u<<look)){*pick=look;return;}
    }
}
static void mp_cycle_riku_look(int side,unsigned available){mp_next_riku_look(&mp.riku_look[side],available);}
static int riku_appearance_rows(void){return (mp.fighter==MP_RIKU)+(mp.cpu==MP_RIKU);}
static int riku_appearance_side(int row){return mp.fighter!=MP_RIKU || row==1;}
static int mp_riku_practice_look_ready(int side){
    return !mp_riku_shared_profile || (mp_riku_practice_ready[side]&mp_riku_look_bit(mp.riku_look[side]));
}
static inline int mp_riku_practice_models_ready(void){
    return (mp.fighter!=MP_RIKU || mp_riku_practice_look_ready(0)) &&
           (mp.cpu!=MP_RIKU || mp_riku_practice_look_ready(1));
}
static inline void practice_set_gap(float positions[2][3],float gap){
    float *player=positions[0], *dummy=positions[1];
    float dx=dummy[0]-player[0], dz=dummy[2]-player[2];
    float length=hypotf(dx,dz);
    if(length==0) return;
    float scale=gap/length;
    dummy[0]=player[0]+dx*scale;
    dummy[2]=player[2]+dz*scale;
}
static inline int practice_action(unsigned buttons,int direction,unsigned rt){
    if(buttons&0x100) return direction; /* L1 opens campaign shortcuts. */
    char defense=arena_defense(buttons,rt);
    if(defense) return defense=='G' && direction!='.'?'E':defense;
    return buttons&0x8000?(rt>=128?'L':'T'):buttons&0x2000?(rt>=128?'U':'F'):buttons&0x1000?'J':direction;
}
static inline int practice_reset_pressed(unsigned button,int focused,unsigned *held){
    int pressed=focused && button && !*held;
    *held=!focused || button;
    return pressed;
}
static inline unsigned practice_reset_buttons(unsigned buttons,int reset,unsigned *blocked){
    /* Face buttons and bumpers must be released before starting a new attempt. */
    if(reset) *blocked=buttons&0xf300;
    else *blocked&=buttons;
    return buttons&~*blocked;
}
/* The final three hexadecimal digits encode the host's settings in mixed radix. */
static void mp_invite(const unsigned char bytes[8]){
    for(int k=0;k<7;k++) snprintf(mp.code+2*k,3,"%02x",bytes[k]);
    if(!mp.coop && mp.fighter==2 && mp.axel_host_chakrams){
        unsigned rules=(((mp.arena*3+mp.rounds)*3+mp.time)*HP_PRESETS+mp.hp)*2+mp.critical;
        snprintf(mp.code+9,8,"%03x" AXEL_INVITE_SUFFIX,rules);
        mp.screen=MP_HOST;
        return;
    }
    int station=mp.arena==STATION_PLAZA;
    if(!mp.coop && (station || mp.critical || mp.hp>=MP_HP_200)){
        unsigned pick=mp.fighter==MP_RIKU?EXTENDED_HP_RIKU+mp.riku_look[0]:mp.fighter;
        unsigned matchup=station?pick:pick*LEGACY_NETWORK_ARENAS+mp.arena;
        unsigned rules=(matchup*3+mp.rounds)*3+mp.time;
        if(station) snprintf(mp.code+9,8,"%03x" STATION_INVITE_SUFFIX,(rules*HP_PRESETS+mp.hp)*2+mp.critical);
        else if(mp.critical) snprintf(mp.code+8,9,"%04x" CRITICAL_INVITE_SUFFIX,rules*HP_PRESETS+mp.hp);
        else snprintf(mp.code+9,8,"%03x" EXTENDED_HP_INVITE_SUFFIX,rules*2+mp.hp-MP_HP_200);
        mp.screen=MP_HOST;
        return;
    }
    if(mp.hp>=MP_HP_200) mp.hp=LONG_DUEL_HP_INDEX;
    unsigned matchup=(mp.fighter*3+mp.arena)*3+mp.rounds;
    /* New invites follow the original 486 codes so older builds reject them. */
    unsigned config=mp.hp==LONG_DUEL_HP_INDEX
        ? LEGACY_INVITES+(matchup*3+mp.time)*2+mp.coop
        : ((matchup*3+mp.hp)*3+mp.time)*2+mp.coop;
    unsigned fighter_base=mp.fighter==MP_KAIRI?KAIRI_INVITES:mp.fighter==MP_LARXENE?LARXENE_INVITES:
                          mp.fighter==MP_SORA?SORA_INVITES:0;
    if(mp.fighter==MP_RIKU) fighter_base=RIKU_INVITES+mp.riku_look[0]*FIGHTER_RULES;
    if(!mp.coop && fighter_base){
        unsigned rules=((mp.arena*3+mp.rounds)*NETWORK_HP_LIMITS+mp.hp)*3+mp.time;
        config=fighter_base+rules;
    }
    snprintf(mp.code+13,4,"%03x",config);
    mp.screen=MP_HOST;
}
static int mp_decode(void){
    unsigned cfg;
    if(strlen(mp.code)!=16 || strspn(mp.code,mp_hex)!=16 || sscanf(mp.code+13,"%3x",&cfg)!=1) return 0;
    if(!strcmp(mp.code+12,AXEL_INVITE_SUFFIX)){
        if(sscanf(mp.code+9,"%3x",&cfg)!=1 || cfg>=PRACTICE_ARENAS*3*3*HP_PRESETS*2) return 0;
        mp.axel_host_chakrams=1;
        mp.fighter=2;
        mp.coop=0;
        mp.critical=cfg%2; cfg/=2;
        mp.hp=cfg%HP_PRESETS; cfg/=HP_PRESETS;
        mp.time=cfg%3; cfg/=3;
        mp.rounds=cfg%3; mp.arena=cfg/3;
        return 1;
    }
    mp.axel_host_chakrams=0;
    int critical=!strcmp(mp.code+12,CRITICAL_INVITE_SUFFIX);
    int station=!strcmp(mp.code+12,STATION_INVITE_SUFFIX);
    if(station || critical || !strcmp(mp.code+12,EXTENDED_HP_INVITE_SUFFIX)){
        if((critical?sscanf(mp.code+8,"%4x",&cfg):sscanf(mp.code+9,"%3x",&cfg))!=1) return 0;
        if(station){critical=cfg%2; cfg/=2;}
        int hp=station || critical?cfg%HP_PRESETS:MP_HP_200+cfg%2;
        cfg/=station || critical?HP_PRESETS:2;
        unsigned rules=station?STATION_INVITE_RULES:INVITE_RULES;
        unsigned pick=cfg/rules;
        if(pick>=EXTENDED_HP_RIKU+RIKU_LOOKS ||
           (pick>=3 && pick<EXTENDED_HP_RIKU && pick!=MP_KAIRI && pick!=MP_LARXENE && pick!=MP_SORA))
            return 0;
        mp.coop=0;
        mp.critical=critical;
        mp.hp=hp;
        mp.fighter=pick>=EXTENDED_HP_RIKU?MP_RIKU:(int)pick;
        if(mp.fighter==MP_RIKU) mp.riku_look[0]=pick-EXTENDED_HP_RIKU;
        cfg%=rules;
        mp.time=cfg%3; cfg/=3;
        mp.rounds=cfg%3; mp.arena=station?STATION_PLAZA:cfg/3;
        return 1;
    }
    const struct {unsigned base,count;int fighter;} ranges[]={
        {SORA_INVITES,1,MP_SORA}, {LARXENE_INVITES,1,MP_LARXENE}, {RIKU_INVITES,RIKU_LOOKS,MP_RIKU}, {KAIRI_INVITES,1,MP_KAIRI}
    };
    for(size_t i=0;i<sizeof ranges/sizeof *ranges;i++){
        if(cfg<ranges[i].base || cfg>=ranges[i].base+ranges[i].count*FIGHTER_RULES) continue;
        cfg-=ranges[i].base;
        mp.coop=mp.critical=0; mp.fighter=ranges[i].fighter;
        if(mp.fighter==MP_RIKU){mp.riku_look[0]=cfg/FIGHTER_RULES;cfg%=FIGHTER_RULES;}
        mp.time=cfg%3; cfg/=3;
        mp.hp=cfg%NETWORK_HP_LIMITS; cfg/=NETWORK_HP_LIMITS;
        mp.rounds=cfg%3; mp.arena=cfg/3;
        return 1;
    }
    if(cfg>=LEGACY_INVITES+162) return 0;
    mp.critical=0;
    int long_duel=cfg>=LEGACY_INVITES;
    if(long_duel) cfg-=LEGACY_INVITES;
    mp.coop=cfg%2; cfg/=2;
    mp.time=cfg%3; cfg/=3;
    if(long_duel) mp.hp=LONG_DUEL_HP_INDEX;
    else {mp.hp=cfg%3; cfg/=3;}
    mp.rounds=cfg%3; cfg/=3;
    mp.arena=cfg%3; mp.fighter=cfg/3;
    return 1;
}
static const char *mp_heading(void){
    static const char *const titles[]={"Arena","Network Versus","Rules","Connection","Host invite","Enter invite","Choose digit","Join","Practice","Practice options","Level 1 Gauntlet","Riku appearance","Riku appearance","Critical","Solo challenges","Solo Riku"};
    return titles[mp.screen];
}
static int mp_count(void){
    static const int counts[]={4,4,4,2,2,4,4,2,4,4,2,0,2,2,2,2};
    return mp.screen==MP_APPEARANCE?riku_appearance_rows()+1:counts[mp.screen];
}
static void mp_label(int row,char *s,size_t n){
    static const char *const keys[]={"0  1  2  3","4  5  6  7","8  9  a  b","c  d  e  f"};
    switch(mp.screen){
    case MP_VERSUS: snprintf(s,n,"%s",((const char *[]){"Practice","Combo Dummy","Network Versus","Solo challenges"})[row]); break;
    case MP_CHALLENGES: snprintf(s,n,"%s",row?"Solo Riku":"Level 1 Gauntlet"); break;
    case MP_SOLO:
        if(row) snprintf(s,n,"Start Solo Riku");
        else snprintf(s,n,"Appearance  %s",(mp_riku_practice_ready[0]&mp_riku_look_bit(mp.solo_look))?
                      riku_looks[mp.solo_look].label:"Data missing");
        break;
    case MP_GAUNTLET:
        if(!row) snprintf(s,n,"Player  %s",mp_fighters[mp.gauntlet_fighter]);
        else snprintf(s,n,"Start (%d sec per fight)",GAUNTLET_SECONDS);
        break;
    case MP_PRACTICE:
        if(row==0) snprintf(s,n,"Player  %s",mp_fighters[mp.fighter]);
        if(row==1) snprintf(s,n,"CPU  %s",mp_fighters[mp.cpu]);
        if(row==2) snprintf(s,n,"Arena  %s",mp_arenas[mp.arena]);
        if(row==3) snprintf(s,n,"Options / Start");
        break;
    case MP_APPEARANCE:
        if(row==riku_appearance_rows()) snprintf(s,n,"Options / Start");
        else{
            int side=riku_appearance_side(row);
            const char *look=mp_riku_practice_look_ready(side)?riku_looks[mp.riku_look[side]].label:"Data missing";
            snprintf(s,n,"%s  %s",side?"CPU":"Player",look);
        }
        break;
    case MP_NETWORK_APPEARANCE:
        if(row) snprintf(s,n,"Host / Join");
        else snprintf(s,n,"Player  %s",riku_looks[mp.riku_look[0]].label);
        break;
    case MP_OPTIONS:
        if(row==0){
            const char *label=mp.level?((const char *[]){"","Easy","Normal","Hard","Expert","Master"})[mp.level]:
                ((const char *[]){"Combo Dummy","Dummy Guard","Dummy Reversal","Dummy Mixed","Recovery Guard"})[mp.dummy_response];
            snprintf(s,n,"CPU  %s",label);
        }
        if(row==1) snprintf(s,n,"Infinite  %s",((const char *[]){"Off","HP","MP","HP + MP","Drive","HP + Drive","MP + Drive","All"})[mp.unlimited]);
        if(row==2){
            if(!mp.level) snprintf(s,n,"Start gap  %s",mp.practice_gap?"Dash Range":"Close");
            else if(!mp.practice_time) snprintf(s,n,"Time  Off");
            else snprintf(s,n,"Time  %d sec",mp_seconds[mp.practice_time-1]);
        }
        if(row==3) snprintf(s,n,"Start practice");
        break;
    case MP_SETUP:
        if(row==0) snprintf(s,n,"%s",mp_fighters[mp.fighter]);
        else if(row==1) snprintf(s,n,"%s",mp_arenas[mp.arena]);
        else snprintf(s,n,"%s",row==2?"Rules":"Host / Join");
        break;
    case MP_RULES:
        if(row==0) snprintf(s,n,"Rounds  %d",mp.rounds+1);
        if(row==1) snprintf(s,n,"HP  %d",mp_max_hp());
        if(row==2) snprintf(s,n,"Time  %d sec",mp_seconds[mp.time]);
        if(row==3) snprintf(s,n,"%s",mp.coop?"Done":mp.critical?"Critical on / Done":"Critical / Done");
        break;
    case MP_CRITICAL:
        if(!row) snprintf(s,n,"Critical + Once More  %s",mp.critical?"On":"Off");
        else snprintf(s,n,"Done");
        break;
    case MP_ROLE: snprintf(s,n,"%s",row?"Join by code":mp.coop?"Host from save":"Host arena"); break;
    case MP_HOST: case MP_JOIN:
        snprintf(s,n,"%s",row?(mp.coop?(mp.screen==MP_JOIN?"Join host":"Choose save"):"Enter arena"):mp.code);
        break;
    case MP_KEYS: snprintf(s,n,"%s",keys[row]); break;
    case MP_DIGIT: snprintf(s,n,"%c",mp_hex[4*mp.bank+row]); break;
    }
}
static int mp_kairi_ready,mp_kairi_companion_ready,mp_sora_ready;
static int mp_kairi_versus_ready(void){return mp_kairi_ready && mp_kairi_companion_ready && !mp.coop;}
static int mp_sora_versus_ready(void){return mp_sora_ready && !mp.coop;}
/* Keep the same roster and eligibility for confirm and both browse directions. */
static int mp_browse_fighter(int row,int step){
    int *fighter, count;
    int lineup[MP_FIGHTERS+2];
    if(mp.screen==MP_PRACTICE && (row==0 || row==1)){
        fighter=row?&mp.cpu:&mp.fighter;
        count=0;
        for(int i=0;i<MP_FIGHTERS;i++){
            lineup[count++]=mp_order[i];
            if(mp_order[i]==2 && (row?mp_kairi_versus_ready():mp_kairi_ready)) lineup[count++]=MP_KAIRI;
            if(mp_order[i]==2 && mp_sora_ready) lineup[count++]=MP_SORA;
        }
    }else if(row==0 && (mp.screen==MP_GAUNTLET || mp.screen==MP_SETUP)){
        fighter=mp.screen==MP_GAUNTLET?&mp.gauntlet_fighter:&mp.fighter;
        lineup[0]=0; lineup[1]=1; lineup[2]=2; count=3;
        if(mp.screen==MP_GAUNTLET?mp_kairi_ready:mp_kairi_versus_ready()) lineup[count++]=MP_KAIRI;
        if(mp.screen==MP_SETUP && !mp.coop && mp_riku_ready) lineup[count++]=MP_RIKU;
        if(mp.screen==MP_SETUP && mp_larxene_versus_ready()) lineup[count++]=MP_LARXENE;
        if(mp.screen==MP_SETUP && mp_sora_versus_ready()) lineup[count++]=MP_SORA;
    }else return 0;
    int index=0;
    while(index<count && lineup[index]!=*fighter) index++;
    *fighter=index==count?lineup[0]:lineup[(index+count+step)%count];
    return 1;
}
static enum mp_action mp_select(int row){
    if(mp_browse_fighter(row,1)) return MP_STAY;
    switch(mp.screen){
    case MP_VERSUS:
        if(row==3){
            mp.gauntlet_fighter=(mp.fighter<3 || (mp.fighter==MP_KAIRI && mp_kairi_ready))?mp.fighter:0;
            mp.screen=MP_CHALLENGES;
        }else if(row==2){
            saved_practice_fighter=mp.fighter;
            saved_practice_arena=mp.arena;
            memcpy(saved_practice_looks,mp.riku_look,sizeof mp.riku_look);
            if(mp.fighter>=3 && !(mp.fighter==MP_KAIRI && mp_kairi_versus_ready()) &&
               !(mp.fighter==MP_RIKU && !mp.coop && mp_riku_ready) &&
               !(mp.fighter==MP_SORA && mp_sora_versus_ready()) &&
               !(mp.fighter==MP_LARXENE && mp_larxene_versus_ready())) mp.fighter=0;
            if(mp.coop && mp.arena>=LEGACY_NETWORK_ARENAS) mp.arena=0;
            mp.screen=MP_SETUP;
        }else{
            if(row==1) mp.level=0;
            else if(!mp.level) mp.level=2;
            mp.screen=MP_PRACTICE;
        }
        break;
    case MP_CHALLENGES:
        mp.screen=row?MP_SOLO:MP_GAUNTLET;
        if(row && !(mp_riku_practice_ready[0]&mp_riku_look_bit(mp.solo_look)))
            mp_next_riku_look(&mp.solo_look,mp_riku_practice_ready[0]);
        break;
    case MP_SOLO:
        if(row==1) return MP_CONNECT;
        mp_next_riku_look(&mp.solo_look,mp_riku_practice_ready[0]);
        break;
    case MP_GAUNTLET:
        if(row==1) return MP_CONNECT;
        break;
    case MP_PRACTICE:
        if(row==2) mp.arena=(mp.arena+1)%PRACTICE_ARENAS;
        if(row==3){
            if(mp.level>PRACTICE_HARD && !mp_advanced_cpu()) mp.level=PRACTICE_HARD;
            for(int i=0;i<riku_appearance_rows();i++){
                int side=riku_appearance_side(i);
                if(!mp_riku_practice_look_ready(side) && mp_riku_practice_ready[side]){
                    mp.riku_look[side]=-1;
                    mp_cycle_riku_look(side,mp_riku_practice_ready[side]);
                }
            }
            mp.screen=riku_appearance_rows()?MP_APPEARANCE:MP_OPTIONS;
        }
        break;
    case MP_APPEARANCE:
        if(row==riku_appearance_rows()) mp.screen=MP_OPTIONS;
        else{
            int side=riku_appearance_side(row);
            mp_cycle_riku_look(side,mp_riku_shared_profile?mp_riku_practice_ready[side]:(1u<<RIKU_LOOKS)-1);
        }
        break;
    case MP_OPTIONS:
        if(row==0){
            if(!mp.level && mp.dummy_response<DUMMY_RECOVERY_GUARD) ++mp.dummy_response;
            else{
                mp.dummy_response=DUMMY_PASSIVE;
                int last=mp_advanced_cpu()?PRACTICE_MASTER:PRACTICE_HARD;
                mp.level=mp.level>=last?0:mp.level+1;
            }
        }
        if(row==1) mp.unlimited=(mp.unlimited+1)%8;
        if(row==2){
            if(mp.level) mp.practice_time=(mp.practice_time+1)%4;
            else mp.practice_gap=!mp.practice_gap;
        }
        if(row==3) return MP_CONNECT;
        break;
    case MP_SETUP:
        if(row==1) mp.arena=(mp.arena+1)%(mp.coop?LEGACY_NETWORK_ARENAS:PRACTICE_ARENAS);
        if(row==2) mp.screen=MP_RULES;
        if(row==3){
            if(mp.fighter==MP_RIKU){
                if(!mp_riku_look_ready(mp.riku_look[0]) && mp_riku_ready){
                    mp.riku_look[0]=-1;
                    mp_cycle_riku_look(0,mp_riku_ready);
                }
                mp.screen=MP_NETWORK_APPEARANCE;
            }else mp.screen=MP_ROLE;
        }
        break;
    case MP_NETWORK_APPEARANCE:
        if(row) mp.screen=MP_ROLE;
        else mp_cycle_riku_look(0,mp_riku_ready);
        break;
    case MP_RULES:
        if(row==0) mp.rounds=(mp.rounds+1)%3;
        if(row==1){
            /* Keep the legacy 360 HP index while cycling Versus choices in HP order. */
            static const int next[]={1,2,MP_HP_200,0,MP_HP_240,LONG_DUEL_HP_INDEX};
            mp.hp=mp.coop?(mp.hp+1)%NETWORK_HP_LIMITS:next[mp.hp];
        }
        if(row==2) mp.time=(mp.time+1)%3;
        if(row==3) mp.screen=mp.coop?MP_SETUP:MP_CRITICAL;
        break;
    case MP_CRITICAL:
        if(!row) mp.critical=!mp.critical;
        else mp.screen=MP_SETUP;
        break;
    case MP_ROLE:
        mp.code[0]=0;
        if(!row) return MP_CREATE;
        mp.screen=MP_KEYS; break;
    case MP_KEYS: mp.bank=row; mp.screen=MP_DIGIT; break;
    case MP_DIGIT:{
        size_t pos=strlen(mp.code);
        if(pos<16){mp.code[pos]=mp_hex[4*mp.bank+row];mp.code[pos+1]=0;}
        mp.screen=pos==15?MP_JOIN:MP_KEYS; break;
    }
    case MP_HOST: case MP_JOIN: if(row) return MP_CONNECT; break;
    }
    return MP_STAY;
}
static int mp_back(void){
    switch(mp.screen){
    case MP_VERSUS: return 0;
    case MP_OPTIONS: mp.screen=riku_appearance_rows()?MP_APPEARANCE:MP_PRACTICE; break;
    case MP_APPEARANCE: mp.screen=MP_PRACTICE; break;
    case MP_SETUP: restore_practice_selection(); mp.screen=MP_VERSUS; break;
    case MP_SOLO: case MP_GAUNTLET: mp.screen=MP_CHALLENGES; break;
    case MP_PRACTICE: case MP_CHALLENGES: mp.screen=MP_VERSUS; break;
    case MP_RULES: mp.screen=MP_SETUP; break;
    case MP_CRITICAL: mp.screen=MP_RULES; break;
    case MP_ROLE: mp.screen=mp.fighter==MP_RIKU?MP_NETWORK_APPEARANCE:MP_SETUP; break;
    case MP_NETWORK_APPEARANCE: mp.screen=MP_SETUP; break;
    case MP_HOST: mp.screen=MP_ROLE; break;
    case MP_JOIN: mp.screen=MP_KEYS; mp.code[15]=0; break;
    case MP_KEYS:
        if(*mp.code) mp.code[strlen(mp.code)-1]=0;
        else mp.screen=MP_ROLE;
        break;
    case MP_DIGIT: mp.screen=MP_KEYS; break;
    }
    return 1;
}

static const unsigned practice_boss[]={0,0,0,0x51,0x6c9,0x3e5,0x5f8,0x8f7,0x646,0x951,0x8b6,0x96f,0x962,0x923,0x935,0x63c,0x933,0x97b,0x622,0x936};
