#include <assert.h>
#include <winsock2.h>
static int fixture_recv(SOCKET link,char *packet,int capacity,int flags);
static int fixture_send(SOCKET link,const char *packet,int size,int flags);
#define recv fixture_recv
#define send fixture_send
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#define htonl __builtin_bswap32
#define htons __builtin_bswap16
#define ntohl __builtin_bswap32
#else
#define htonl(value) (value)
#define htons(value) (value)
#define ntohl(value) (value)
#endif
#include "coop_guest.c"

static unsigned char host_data[0xa00], guest_data[0xa00], row[96];
static unsigned char sheets[2][0x278],save[0x41a0],zero[8];
static uintptr_t field_host=(uintptr_t)host_data,field_guest=(uintptr_t)guest_data;
static unsigned defense_ticks,active_ticks,packet_sequence;
static int relay_ready,guard_tick_seen,round_result;
static unsigned char menu_open,result_packet[HOST_SNAPSHOT_SIZE];
static int check_result_packet,read_result_score;
static const char invite_header[]="G10123456789abcdef";
static const char *incoming,*repeat_input_sequence_at;
static uint32_t host_packet_snapshot;
static uint32_t guest_snapshot,guest_epoch=1,guest_ack,guest_sent_sequence,dropped_sequence;
static uint32_t guest_sent_snapshot,dropped_snapshot;
static int test_guest_client,test_guest_key,test_coop_client,drop_guest_packet;
static int test_magic_snapshot,test_guest_trigger;
static char guest_sent;
int friends_network_mode;
static unsigned attacks;
static const char *last_action;
static int guard, reversal, sora, custom_guest;
static int roster_input_key;
static int reversal_rearming;
static unsigned last_motion,jump_action,jumps;
static unsigned action_at_attack;
static int guest_jump_fixture;
static float jump_height;
static uint16_t room;
static int host_facing_sampled;
static int blizzard_available,blizzard_accepted;
static unsigned blizzard_spent,host_magic_mp;
static int kairi_guest;
static int guard_recoiling;
static int player_recovery_cue,player_windup_cue,player_guard_deferred;

int mp_pc_arena(void){ return !test_coop_client; }
int mp_pc_guard_recoiling(int side){ assert(side==1); return guard_recoiling; }
int mp_pc_sora_guest(void){ return sora; }
int mp_pc_kairi_guest(void){ return kairi_guest; }
void mp_update_guest_blade(uintptr_t actor){ assert(actor==(uintptr_t)guest_data); }
int mp_guest_guard(int press){
    if(press){
        guard=1;
        guard_tick_seen=defense_ticks;
    }
    return guard;
}
int mp_guest_reversal(int press){ if(press) reversal=1; return reversal; }
int mp_guest_reversal_ready(void){ return !reversal_rearming; }
void mp_guest_guard_tick(void){ ++defense_ticks; }
int practice_player_windup(u64 actor){ assert(actor==(uintptr_t)host_data); return player_windup_cue; }
int practice_player_guard_ready(u64 actor){ assert(actor==(uintptr_t)host_data); return !player_guard_deferred; }
int practice_player_recovery(u64 actor){ assert(actor==(uintptr_t)host_data); return player_recovery_cue; }
int practice_dummy_released(void){ return 0; }
int practice_horizontal(u64 actor,u64 delta){ (void)actor; (void)delta; return 0; }
int mp_pc_defense_delta(uintptr_t actor,uintptr_t delta){ (void)actor; (void)delta; return 0; }
void mp_pc_sora_host_facing(uintptr_t actor,int attack_input){
    assert(actor==field_host && !attack_input);
    host_facing_sampled=1;
}
static u64 stock_motion_after_facing(u64 actor,u64 out,u64 c,u64 d){
    assert(actor==field_host && !c && !d && host_facing_sampled);
    return out;
}

int mp_pc_active(void){ return 1; }
int mp_pc_pick(void){ assert(!"unexpected lobby input"); return 0; }
int mp_pc_room(void){ return room; }
int mp_pc_snapshot(unsigned state,unsigned place,unsigned host,unsigned guest){
    if(check_result_packet){
        assert(state==3 && place==room && host==0 && guest==17);
        return 1;
    }
    assert(state==1 && place==room && host==360 && guest==360);
    return 0;
}
void mp_pc_guest_gauges(uintptr_t host,uintptr_t guest){ (void)host; (void)guest; assert(!"unexpected mirror"); }
int practice_frame(void){ return 0; }
int mp_pc_result(void){ return round_result; }
static int test_partner=1;
int mp_pc_partner(void){ return test_partner; }
int mp_pc_lobby_state(void){ return 0; }
int mp_pc_custom_guest(void){ return custom_guest; }
void mp_pc_lobby(int key){ assert(key); }
void mp_release_guest_blade(void){}
void mp_pc_write_score(unsigned char field[12]){ memcpy(field,"ARENAWIN\0\3\2\1",12); }
void mp_pc_read_score(const unsigned char field[12]){
    assert(check_result_packet && !memcmp(field,"ARENAWIN\0\3\2\1",12));
    ++read_result_score;
}
unsigned mp_pc_wire_hp(int side){ assert(side==0 || side==1); return check_result_packet?(side?17:0):360; }
void mp_pc_host_gauges(uintptr_t host,uintptr_t guest){
    assert(host==(uintptr_t)sheets[0] && guest==(uintptr_t)sheets[1]);
}
void mp_pc_roster_input(uintptr_t host,uintptr_t guest,int key){
    assert(relay_ready && host==field_host && guest==field_guest);
    if(custom_guest){
        assert(!roster_input_key);
        roster_input_key=key;
    }
    else assert(key=='.');
}
void mp_pc_combat_tick(uintptr_t host,uintptr_t guest){
    assert(relay_ready && host==field_host && guest==field_guest);
    ++active_ticks;
}
void mp_round_clock(unsigned long long now,int ready){
    assert(now);
    relay_ready=ready;
}
ULONGLONG WINAPI GetTickCount64(void){ return host_tick; }
DWORD WINAPI GetEnvironmentVariableA(LPCSTR name,LPSTR value,DWORD capacity){
    const char *text;
    if(!strcmp(name,"KHNMC_COOP_INVITE")) text=invite_header+2;
    else { assert(!strcmp(name,"KHNMC_COOP_RELAY")); text="127.0.0.1"; }
    assert(strlen(text)<capacity);
    strcpy(value,text);
    return (DWORD)strlen(text);
}
int WINAPI WSAStartup(WORD version,WSADATA *data){ assert(version==MAKEWORD(2,2) && data); return 0; }
int WINAPI WSACleanup(void){ assert(!"unexpected cleanup"); return 0; }
SOCKET WINAPI socket(int family,int type,int protocol){ assert(family==AF_INET && type==SOCK_DGRAM && !protocol); return 1; }
int WINAPI inet_pton(int family,PCSTR address,PVOID output){
    assert(family==AF_INET && !strcmp(address,"127.0.0.1") && output);
    return 1;
}
int WINAPI connect(SOCKET s,const struct sockaddr *address,int length){
    assert(s==1 && address->sa_family==AF_INET && length==sizeof(struct sockaddr_in));
    return 0;
}
int WINAPI ioctlsocket(SOCKET s,LONG command,u_long *blocking){ assert(s==1 && command==(LONG)FIONBIO && *blocking==1); return 0; }
int WINAPI closesocket(SOCKET s){ (void)s; assert(!"unexpected socket close"); return 0; }
HWND WINAPI GetForegroundWindow(void){ return (HWND)1; }
DWORD WINAPI GetCurrentProcessId(void){ return 1; }
DWORD WINAPI GetWindowThreadProcessId(HWND hwnd,LPDWORD process){ assert(hwnd==(HWND)1); *process=1; return 1; }
SHORT WINAPI GetAsyncKeyState(INT key){ return key==test_guest_key || (test_guest_trigger && key==VK_RCONTROL)?-1:0; }
HMODULE WINAPI GetModuleHandleW(LPCWSTR library){ assert(library); return 0; }
FARPROC WINAPI GetProcAddress(HMODULE module,LPCSTR name){ (void)module; (void)name; assert(!"unexpected XInput lookup"); return 0; }
void WINAPI OutputDebugStringA(LPCSTR message){ assert(message); }
SIZE_T WINAPI VirtualQuery(LPCVOID actor,PMEMORY_BASIC_INFORMATION memory,SIZE_T size){
    assert(actor==host_data || actor==guest_data);
    *memory=(MEMORY_BASIC_INFORMATION){.BaseAddress=(void *)actor,.RegionSize=0xa00,
        .State=MEM_COMMIT,.Protect=PAGE_READWRITE};
    return size;
}
static int fixture_recv(SOCKET link,char *packet,int capacity,int flags){
    assert(link==1 && capacity>=31 && !flags);
    if(test_guest_client){
        if(!guest_snapshot) return SOCKET_ERROR;
        if(check_result_packet){
            assert(capacity>=HOST_SNAPSHOT_SIZE);
            memcpy(packet,result_packet,HOST_SNAPSHOT_SIZE);
            guest_snapshot=0;
            return HOST_SNAPSHOT_SIZE;
        }
        int length=test_magic_snapshot?MAGIC_SNAPSHOT_SIZE:HOST_SNAPSHOT_SIZE;
        assert(capacity>=length);
        memset(packet,0,length);
        memcpy(packet,invite_header,18);
        packet[0]='H';
        wr32((uintptr_t)(packet+18),htonl(guest_epoch));
        wr32((uintptr_t)(packet+22),htonl(guest_snapshot));
        wr32((uintptr_t)(packet+26),htonl(guest_ack));
        packet[30]=room>>8; packet[31]=room&255; packet[32]=1;
        if(test_magic_snapshot){
            packet[1]='3';
            wr32((uintptr_t)(packet+MAGIC_SNAPSHOT_FIELDS),htonl(12));
            wr32((uintptr_t)(packet+MAGIC_SNAPSHOT_FIELDS+4),htonl(100));
            wr32((uintptr_t)(packet+MAGIC_SNAPSHOT_FIELDS+8),htonl(0x41f00000));
            wr32((uintptr_t)(packet+MAGIC_SNAPSHOT_FIELDS+12),htonl(0x42a00000));
        }else{
            wr32((uintptr_t)(packet+45),htonl(360));
            wr32((uintptr_t)(packet+61),htonl(360));
        }
        guest_snapshot=0;
        return length;
    }
    if(!*incoming) return SOCKET_ERROR;
    memcpy(packet,invite_header,18);
    wr32((uintptr_t)(packet+18),htonl(1));
    if(incoming==repeat_input_sequence_at) repeat_input_sequence_at=NULL;
    else packet_sequence++;
    wr32((uintptr_t)(packet+22),htonl(packet_sequence));
    wr32((uintptr_t)(packet+26),htonl(host_packet_snapshot?host_packet_snapshot:host_tick));
    packet[30]=*incoming++;
    return 31;
}
static int fixture_send(SOCKET link,const char *packet,int size,int flags){
    assert(link==1 && !flags);
    if(test_guest_client){
        assert(size==31 && !memcmp(packet,invite_header,18));
        uint32_t sequence=ntohl(rd32((uintptr_t)packet+22));
        uint32_t snapshot=ntohl(rd32((uintptr_t)packet+26));
        if(drop_guest_packet){
            assert(packet[30]=='F' || packet[30]=='M');
            dropped_sequence=sequence;
            dropped_snapshot=snapshot;
            drop_guest_packet=0;
        }else{
            guest_sent=packet[30];
            guest_sent_sequence=sequence;
            guest_sent_snapshot=snapshot;
        }
    }else{
        assert(packet[0]=='H');
        if(check_result_packet){
            assert(size==HOST_SNAPSHOT_SIZE && !memcmp(packet,"H1",2) && packet[32]==3);
            memcpy(result_packet,packet,size);
        }
        if(packet[1]=='3'){
            assert(size==MAGIC_SNAPSHOT_SIZE);
            host_magic_mp=ntohl(rd32((uintptr_t)packet+MAGIC_SNAPSHOT_FIELDS));
            assert(ntohl(rd32((uintptr_t)packet+MAGIC_SNAPSHOT_FIELDS+4))==100);
        }
    }
    return size;
}

static u64 object_row(u64 id,u64 b,u64 c,u64 d){
    assert(!b && !c && !d);
    if(guest_jump_fixture && id==2) return (uintptr_t)row+72;
    if(guest_jump_fixture && id==3) return (uintptr_t)row+80;
    assert(id==1);
    return (uintptr_t)row;
}

static u64 unused_result(u64 a,u64 b,u64 c,u64 d){
    (void)a; (void)b; (void)c; (void)d;
    return 0;
}

static void face(uintptr_t actor,float yaw){ assert(actor==(uintptr_t)guest_data && isfinite(yaw)); }

static void move(uintptr_t motion,int slot,float start,float blend){
    assert(motion==(uintptr_t)guest_data+0x158 && (sora || slot==2 || (guest_jump_fixture && slot==3)) && !start && !blend);
    last_motion=(unsigned)slot;
    if(sora) wr32((uintptr_t)guest_data+0x184,last_motion);
}

static u64 start_action(u64 script,u64 action,u64 c,u64 d){
    assert(script==(uintptr_t)guest_data+0x390 && !c && !d);
    last_action=(const char *)action;
    action_at_attack=jump_action;
    ++attacks;
    if(blizzard_accepted && !strcmp(last_action,"atk_blizzard")){
        wr64(field_guest+0x4a8,(uintptr_t)row);
        wr64(field_guest+0x4b0,1);
    }
    return 0;
}
static u64 find_blizzard(u64 table,u64 action,u64 c,u64 d){
    assert(table==1 && !strcmp((const char *)action,"atk_blizzard") && !c && !d);
    return blizzard_available?(uintptr_t)row:0;
}
static u64 spend_blizzard(u64 actor,u64 delta,u64 c,u64 d){
    assert(actor==field_guest && !c && !d);
    blizzard_spent=(unsigned)-(int32_t)delta;
    uintptr_t sheet=(uintptr_t)sheets[1];
    unsigned mp=rd32(sheet+0x180);
    wr32(sheet+0x180,mp>blizzard_spent?mp-blizzard_spent:0);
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
    if(guest_jump_fixture) wr32(actor+0xc,action==0x14?2:3);
    return 0;
}
static u64 action_descriptor(u64 action,u64 b,u64 c,u64 d){
    assert(guest_jump_fixture && (action==0x14 || action==1) && !b && !c && !d);
    return (uintptr_t)row+(action==0x14?72:80);
}
static u64 motion_present(u64 bank,u64 motion,u64 c,u64 d){
    assert(bank==1 && motion==692 && !c && !d);
    return 1;
}

unsigned char *rmc_site(unsigned id){
    switch(id){
    case 0x717008: return (void *)&room;
    case 0x9a98b0: return save;
    case 0x2a11100: return (void *)&field_host;
    case 0x2a239b0: return (void *)&field_guest;
    case 0x2a17290: return (void *)sheets;
    case 0x9006b0: return &menu_open;
    case 0xb1d5ec: case 0x2a11268: case 0x9ba928: case 0x9ba8d1:
    case 0x2a11478: case 0x2a244d8: case 0x2a11428: case 0x2ae9fa8: case 0x2a10504:
        return zero;
    case 0x4ad270: return (void *)object_row;
    case 0x3cae60: return (void *)start_action;
    case 0x3ca700: return (void *)find_blizzard;
    case 0x3d3cf0: return (void *)spend_blizzard;
    case 0x3b6560: return (void *)face;
    case 0x3c8cd0: return (void *)move;
    case 0x3cbc30: return (void *)jump;
    case 0x3b4da0: return (void *)jump_state;
    case 0x409d20: return (void *)action_descriptor;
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

static void test_guest_jump_handoff(const char *model,int normalized){
    const unsigned initial_attacks=attacks;
    guest_jump_fixture=1;
    test_coop_client=sora=guard=reversal=queued_attack=dash_frames=dash_recovery=0;
    strcpy((char *)row+8,model);
    wr32(field_guest+0x184,0);
    wr32(field_guest+0x18c,0);
    wr64(field_guest+0x4a0,1);
    wr64(field_guest+0x4b0,0);
    last_attack=host_tick-45;
    input('J');
    assert(jump_action==0x14 && last_motion==3 && attacks==initial_attacks);
    /* KH2 can switch the manual Jump to its ordinary airborne action before Attack arrives. */
    if(normalized) jump_state(field_guest,1,0,0);
    wr32(field_guest+0x184,3);
    wr32(field_guest+0x18c,0x40);
    input('F');
    assert(attacks==initial_attacks+1 && !strcmp(last_action,"atk_combo_a"));
    assert(action_at_attack==0 && !queued_attack);

    jump_state(field_guest,1,0,0);
    wr32(field_guest+0x184,4);
    last_attack=host_tick-45;
    input('F');
    assert(attacks==initial_attacks+2 && !strcmp(last_action,"atk_combo_a") && action_at_attack==1);
    assert(!manual_jump_actor);
}

static void test_kairi_guest_blizzard(void){
    const unsigned initial=attacks;
    guest_jump_fixture=test_coop_client=sora=guard=reversal=queued_attack=dash_frames=0;
    strcpy((char *)row+8,"MP_KAIRI_RTN");
    wr64(field_guest+0x5c0,(uintptr_t)sheets[1]);
    wr32(field_guest+0x184,0);
    wr32(field_guest+0x18c,0);
    wr64(field_guest+0x4a0,1);
    wr64(field_guest+0x4a8,0);
    wr64(field_guest+0x4b0,0);
    wr32((uintptr_t)sheets[1]+0x180,24);
    wr32((uintptr_t)sheets[1]+0x184,100);
    memcpy(host_data+0x670,(float[]){450,0,0},12);
    memcpy(guest_data+0x670,(float[]){0,0,0},12);
    last_attack=host_tick-45;
    blizzard_available=blizzard_accepted=1;
    kairi_guest=1;
    input('M');
    assert(attacks==initial+1 && !strcmp(last_action,"atk_blizzard"));
    assert(blizzard_spent==12 && rd32((uintptr_t)sheets[1]+0x180)==12 && !dash_frames);
    wr32(field_guest+0x184,212);
    input('M');
    assert(queued_attack);
    input('G');
    assert(!queued_attack && !guard);
    wr32(field_guest+0x184,0);
    wr32(field_guest+0x18c,0x40);
    wr64(field_guest+0x4a8,0);
    wr64(field_guest+0x4b0,0);
    last_attack=host_tick-45;
    input('M');
    assert(attacks==initial+1 && !queued_attack);
    wr32(field_guest+0x18c,0);
    blizzard_available=0;
    input('M');
    assert(attacks==initial+1 && !queued_attack);
    blizzard_available=1;
    blizzard_accepted=0;
    input('M');
    assert(attacks==initial+2 && rd32((uintptr_t)sheets[1]+0x180)==12);
    blizzard_accepted=1;
    input('.');
    assert(attacks==initial+3 && blizzard_spent==13 && rd32((uintptr_t)sheets[1]+0x180)==0);
    last_attack=host_tick-45;
    input('M');
    assert(attacks==initial+3 && !queued_attack);
    test_guest_client=0;
    wr64(field_guest+0x4a8,0);
    wr64(field_guest+0x4b0,0);
    wr32((uintptr_t)sheets[1]+0x180,100);
    incoming="MM.";
    repeat_input_sequence_at=incoming+1;
    host_frame(1,invite_header);
    assert(!repeat_input_sequence_at && attacks==initial+4 && !queued_attack);
    host_packet_snapshot=host_tick-61;
    incoming="M";
    host_frame(1,invite_header);
    assert(attacks==initial+4 && !queued_attack);
    host_packet_snapshot=0;
    for(int i=0;i<3;i++) host_frame(1,invite_header);
    assert(host_magic_mp==88);
    strcpy((char *)row+8,"N_PO010_RTN");
    kairi_guest=0;
    wr32((uintptr_t)sheets[1]+0x180,100);
    input('M');
    assert(attacks==initial+4 && !queued_attack);
    strcpy((char *)row+8,"MP_KAIRI_RTN");
    kairi_guest=1;
    blizzard_accepted=0;
    wr64(field_guest+0x4a8,0);
    wr64(field_guest+0x4b0,0);
    last_attack=host_tick-45;
    input('M');
    for(unsigned frame=0;frame<KAIRI_BLIZZARD_RETRY;frame++) input('.');
    assert(attacks==initial+4+KAIRI_BLIZZARD_RETRY && !queued_attack);
    assert(rd32((uintptr_t)sheets[1]+0x180)==100);
}

static void expect_roster_input(const char *packets,int key){
    incoming=packets;
    roster_input_key=0;
    host_frame(1,invite_header);
    if(roster_input_key!=key)
        fprintf(stderr,"Roster packets %s at snapshot %u dispatched %c, expected %c\n",
                packets,host_packet_snapshot,roster_input_key,key);
    assert(roster_input_key==key);
}

static void test_guest_guard_recoil(void){
    unsigned before=attacks;
    test_coop_client=sora=guard=reversal=queued_attack=dash_frames=0;
    strcpy((char *)row+8,"N_PO010_RTN");
    wr32(field_guest+0x184,0);
    wr32(field_guest+0x18c,0);
    wr64(field_guest+0x4a0,1);
    wr64(field_guest+0x4b0,0);
    memcpy(guest_data+0x670,host_data+0x670,3*sizeof(float));
    last_attack=host_tick-45;
    guard_recoiling=1;
    input('F');
    assert(attacks==before && queued_attack);
    input('G');
    assert(!guard && !queued_attack);
    input('V');
    assert(!reversal);
    input('F');
    input('H');
    assert(!dash_frames && queued_attack);
    input('.');
    assert(attacks==before && queued_attack);
    guard_recoiling=0;
    input('.');
    input('.');
    assert(attacks==before+1 && !queued_attack);

    strcpy((char *)row+8,"MP_KAIRI_RTN");
    wr64(field_guest+0x5c0,(uintptr_t)sheets[1]);
    wr32((uintptr_t)sheets[1]+0x180,24);
    kairi_guest=guard_recoiling=blizzard_accepted=blizzard_available=1;
    wr32(field_guest+0x18c,0x40);
    last_attack=host_tick-45;
    input('M');
    assert(!queued_attack);
    wr32(field_guest+0x18c,0);
    guard_recoiling=0;
    input('.');
    assert(attacks==before+1 && rd32((uintptr_t)sheets[1]+0x180)==24);
    kairi_guest=0;
}

static void test_relay_defense_clock(void){
    friends_network_mode=2;
    room=0x0802;
    driven_actor=duel_actor=0;
    wr32(field_host+8,1);
    wr64(field_host+0x5c0,(uintptr_t)sheets[0]);
    wr64(field_guest+0x5c0,(uintptr_t)sheets[1]);
    wr32((uintptr_t)sheets[0],360);
    wr32((uintptr_t)sheets[1],360);
    wr32(field_guest+0x184,0);
    wr64(field_guest+0x4b0,0);
    guard=reversal=0;
    defense_ticks=0;

    incoming="..";
    host_frame(1,invite_header);
    assert(relay_ready && defense_ticks==1 && active_ticks==1);
    incoming="G?";
    host_frame(1,invite_header);
    assert(!relay_ready && defense_ticks==1 && !guard);
    for(int i=0;i<25;i++) host_frame(1,invite_header);
    assert(!relay_ready && defense_ticks==1 && active_ticks==1);
    incoming="?G.";
    host_frame(1,invite_header);
    assert(relay_ready && defense_ticks==2 && active_ticks==2);
    assert(guard && guard_tick_seen==2);
    host_frame(1,invite_header);
    assert(relay_ready && defense_ticks==3 && active_ticks==3);

    guard=0;
    sora=1;
    strcpy((char *)row+8,"AR_SORA");
    incoming="FF";
    host_frame(1,invite_header);
    assert(relay_ready && held=='F' && defense_ticks==4);
    assert(rd32(field_guest+0x184)==604 && !queued_attack);
    for(int i=0;i<6;i++) host_frame(1,invite_header);
    assert(relay_ready && defense_ticks==10);
    host_frame(1,invite_header);
    assert(!relay_ready && defense_ticks==10 && active_ticks==10);

    round_result=2;
    dash_frames=4;
    incoming="G";
    host_frame(1,invite_header);
    assert(defense_ticks==10 && active_ticks==10 && !guard && !dash_frames);

    round_result=sora=0;
    strcpy((char *)row+8,"N_PO010_RTN");
    wr32(field_guest+0x184,0);
    memcpy(guest_data+0x670,host_data+0x670,3*sizeof(float));
    last_attack=host_tick-45;
    unsigned before=attacks;
    incoming="F";
    host_frame(1,invite_header);
    assert(attacks==before+1 && !queued_attack);
    incoming="F.";
    repeat_input_sequence_at=incoming;
    host_frame(1,invite_header);
    assert(!repeat_input_sequence_at && attacks==before+1 && !queued_attack);
    last_attack=host_tick-45;
    incoming="FF.";
    host_frame(1,invite_header);
    assert(attacks==before+2 && queued_attack);

    queued_attack=0;
    custom_guest=1;
    expect_roster_input("FFFFFFFFG.",'G');
    expect_roster_input("",'.');
    expect_roster_input("FHJV.",'J');
    expect_roster_input("F.",'V');
    expect_roster_input("",'F');
    expect_roster_input("",'.');
    expect_roster_input("FFF.",'F');
    expect_roster_input("G.",'G');
    expect_roster_input("",'.');
    expect_roster_input("GFV.",'G');
    expect_roster_input("",'V');
    expect_roster_input("",'.');

    uint32_t last_snapshot=roster_snapshot_tick;
    assert(last_snapshot && last_snapshot<=host_tick);
    coop_roster_guest_hit();
    host_packet_snapshot=last_snapshot-1;
    expect_roster_input("F.",'.');
    host_packet_snapshot=last_snapshot;
    expect_roster_input("F.",'.');
    for(unsigned i=0;i<3;i++) expect_roster_input(".",'.');
    assert(roster_snapshot_tick>last_snapshot);
    host_packet_snapshot=roster_snapshot_tick;
    expect_roster_input("F.",'F');
    host_packet_snapshot=0;
    expect_roster_input("GHFFJ.",'G');
    coop_roster_guest_hit();
    expect_roster_input("",'H');
    expect_roster_input("",'J');
    expect_roster_input("",'.');
    expect_roster_input("F.",'F');
    custom_guest=0;
}

static void test_companion_reversal_recovery(void){
    sora=guard=reversal=0;
    strcpy((char *)row+8,"N_PO010_RTN");
    wr32(field_guest+0x184,0);
    memcpy(host_data+0x670,(float[]){500,0,0},12);
    memcpy(guest_data+0x670,(float[]){0,0,0},12);

    reversal_rearming=1;
    practice_companion(field_host,field_guest,3,1);
    assert(held=='D' && !dash_frames);
    reversal_rearming=0;
    practice_companion(field_host,field_guest,3,0);
    assert(held=='H' && dash_frames);
}

static char guest_frame_at(unsigned now,uint32_t snapshot,int key){
    host_tick=now;
    guest_snapshot=snapshot;
    test_guest_key=key;
    guest_sent=0;
    coop_guest_frame();
    return guest_sent;
}

static void test_guest_magic_snapshot(void){
    const uintptr_t local_sheet=(uintptr_t)sheets[1];
    unsigned now=host_tick+1000;
    uint32_t snapshot=100;
    test_guest_client=1;
    test_coop_client=0;
    friends_network_mode=2;
    kairi_guest=1;
    test_magic_snapshot=0;
    test_guest_trigger=1;
    assert(guest_frame_at(now,snapshot++,0)=='.');
    assert(guest_frame_at(now+40,0,VK_RETURN)=='F');
    test_magic_snapshot=1;
    assert(guest_frame_at(now+80,snapshot++,VK_RETURN)=='.');
    assert(rd32(local_sheet+0x180)==12 && rd32(local_sheet+0x184)==100);
    assert(!rd64(local_sheet+0x1bc)); /* Positive MP never carries Charge. */
    uint32_t charging[4]={0,100,0x41f00000,0x42a00000};
    assert(snapshot_magic_valid(charging) && charging[2]==0x41f00000);
    uint32_t damaged[4]={0,100,0x7fc00000,0x42a00000};
    assert(snapshot_magic_valid(damaged) && !damaged[2] && !damaged[3]);
    assert(!rd32((uintptr_t)sheets[0]+0x184));
    assert(guest_frame_at(now+120,0,0)=='.');
    drop_guest_packet=1;
    assert(!guest_frame_at(now+160,0,VK_RETURN));
    assert(guest_frame_at(now+178,0,0)=='M');
    assert(guest_sent_sequence==dropped_sequence);
    test_magic_snapshot=0;
    ++guest_epoch;
    assert(guest_frame_at(now+220,snapshot++,0)=='.');
    assert(guest_frame_at(now+260,0,VK_RETURN)=='F');
    test_magic_snapshot=1;
    assert(guest_frame_at(now+520,snapshot++,VK_RETURN)=='.');
    test_magic_snapshot=test_guest_trigger=kairi_guest=0;
}

static void test_guest_input_after_snapshot_gap(void){
    test_guest_client=1;
    host_role=0;
    friends_network_mode=2;
    round_result=0;
    room=0x0802;
    wr64(field_guest+0x5c0,(uintptr_t)sheets[1]);
    wr32((uintptr_t)sheets[1],360);
    assert(guest_frame_at(100,1,0)=='.');
    assert(!guest_frame_at(110,0,VK_RETURN));
    assert(guest_frame_at(140,0,0)=='F'); /* Healthy link keeps a tap between sends. */

    assert(guest_frame_at(1000,2,0)=='.');
    assert(!guest_frame_at(1010,0,VK_RETURN));
    assert(guest_frame_at(2000,3,0)=='.'); /* The first returning snapshot must not flush the old tap. */
    assert(guest_frame_at(2040,0,VK_RETURN)=='F');
    assert(guest_frame_at(2080,0,0)=='.');

    assert(guest_frame_at(2249,0,VK_RETURN)=='F'); /* A brief gap is still within the grace period. */
    assert(guest_frame_at(2284,3,VK_RSHIFT)=='.'); /* A duplicate snapshot leaves the link stale. */
    assert(guest_frame_at(2320,4,VK_RSHIFT)=='.'); /* Guard held through the first new snapshot. */
    assert(guest_frame_at(2360,0,0)=='.');
    assert(guest_frame_at(2400,0,VK_RSHIFT)=='G');

    assert(guest_frame_at(2440,5,0)=='.');
    drop_guest_packet=1;
    assert(!guest_frame_at(2480,0,VK_RETURN));
    assert(guest_frame_at(2498,6,0)=='F');
    assert(guest_sent_sequence==dropped_sequence && guest_sent_snapshot==dropped_snapshot && dropped_snapshot==5);
    assert(guest_frame_at(2520,0,0)=='.');

    assert(guest_frame_at(2560,0,VK_RETURN)=='F');
    guest_ack=guest_sent_sequence;
    assert(!guest_frame_at(2578,7,0));
    assert(guest_frame_at(2600,0,0)=='.');

    assert(guest_frame_at(2640,0,VK_RETURN)=='F');
    assert(!guest_frame_at(2658,0,VK_RSHIFT));
    assert(guest_frame_at(2680,0,0)=='G');

    assert(guest_frame_at(2720,0,VK_RETURN)=='F');
    guest_epoch++;
    guest_ack=0;
    assert(!guest_frame_at(2738,8,VK_RETURN));
    assert(guest_frame_at(2760,0,VK_RETURN)=='.');
    assert(guest_frame_at(2800,0,0)=='.');
    assert(guest_frame_at(2840,0,VK_RETURN)=='F');

    test_coop_client=1;
    friends_network_mode=1;
    initialized=0;
    link=INVALID_SOCKET;
    assert(guest_frame_at(3000,0,'F')=='F'); /* Co-op dispatch does not require an Arena snapshot. */
}

int main(void){
    struct guest_pad blizzard_chord={0};
    guest_sample_arena(&blizzard_chord,0x2000,0,0,1);
    guest_sample_arena(&blizzard_chord,0x2000,0,255,1);
    assert(guest_command(&blizzard_chord,0,'.')=='M');
    guest_sample_arena(&blizzard_chord,0x2000,0,0,1);
    guest_sample_arena(&blizzard_chord,0x2000,0,255,1);
    assert(guest_command(&blizzard_chord,0,'.')=='.');
    motion_original=stock_motion_after_facing;
    assert(companion_motion(field_host,1,0,0)==1);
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
    reversal_rearming=1;
    input('H');
    assert(!dash_frames && !queued_attack);
    reversal_rearming=0;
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
    reversal_rearming=1;
    input('F');
    assert(dash_frames==GUEST_DASH_FRAMES && !queued_attack);
    reversal_rearming=0;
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
    assert(last_motion==776 && !queued_attack && jumps==5 && jump_action==1 && jump_height==14.f);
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
    memcpy(host_data+0x674,(float[]){0.f},sizeof(float));
    wr32(guest+0x184,0);
    wr32(guest+0x18c,0);
    wr64(guest+0x4b0,0);
    last_attack=host_tick-45;
    player_recovery_cue=1;
    practice_companion(host,guest,PRACTICE_EXPERT,1);
    assert(held=='.' && attacks==7);
    practice_companion(host,guest,PRACTICE_MASTER,1);
    assert(held=='F' && attacks==8 && !strcmp(last_action,"atk_combo_g"));
    player_recovery_cue=0;
    wr64(guest+0x4b0,0);
    guard=1;
    practice_note_companion_counter();
    practice_companion(host,guest,PRACTICE_EXPERT,0);
    assert(attacks==8 && practice_counter_pending);
    guard=0;
    practice_companion(host,guest,PRACTICE_EXPERT,0);
    assert(attacks==9 && !practice_counter_pending);
    guard_recoiling=1;
    dash_frames=3;
    last_attack=host_tick-120;
    practice_companion(host,guest,PRACTICE_MASTER,0);
    assert(held=='.' && !dash_frames && attacks==9);
    guard_recoiling=0;
    practice_companion(host,guest,PRACTICE_MASTER,0);
    assert(held=='F' && attacks==10);
    test_partner=2;
    wr64(guest+0x4b0,0);
    memcpy(guest_data+0x670,(float[]){100.f},sizeof(float));
    last_attack=host_tick;
    practice_companion(host,guest,PRACTICE_MASTER,1);
    assert(held=='.' && attacks==10);
    practice_note_companion_counter();
    practice_companion(host,guest,PRACTICE_MASTER,0);
    assert(held=='A' && attacks==10 && practice_counter_pending);
    memcpy(guest_data+0x670,(float[]){85.f},sizeof(float));
    practice_companion(host,guest,PRACTICE_MASTER,0);
    assert(held=='F' && attacks==11 && !practice_counter_pending);
    test_partner=1;
    wr64(guest+0x4b0,0);
    player_windup_cue=player_guard_deferred=1;
    practice_companion(host,guest,PRACTICE_MASTER,1);
    assert(held=='.' && !guard);
    player_guard_deferred=0;
    practice_companion(host,guest,PRACTICE_MASTER,0);
    assert(held=='G' && guard);
    guard=0;
    host_tick+=ARENA_GUARD_REARM;
    player_guard_deferred=1;
    practice_companion(host,guest,PRACTICE_MASTER,0);
    assert(held=='V' && reversal);
    reversal=player_guard_deferred=player_windup_cue=0;
    test_relay_defense_clock();
    test_companion_reversal_recovery();
    test_guest_input_after_snapshot_gap();
    test_guest_magic_snapshot();
    test_guest_jump_handoff("MP_AXEL_RTN",0);
    test_guest_jump_handoff("MP_AXEL_RTN",1);
    test_guest_jump_handoff("N_PO010_RTN",0);
    test_guest_jump_handoff("N_PO010_RTN",1);
    test_guest_jump_handoff("HM_ROX_RTN",0);
    test_guest_jump_handoff("HM_ROX_RTN",1);
    test_kairi_guest_blizzard();
    test_guest_guard_recoil();
    /* The host's results menu has released the field actors. Deliver the resulting H1 to a guest. */
    check_result_packet=menu_open=1;
    test_coop_client=test_guest_client=0;
    friends_network_mode=2;
    round_result=3;
    room=0x0802;
    incoming="";
    host_tick=50000;
    for(int frame=0;frame<3;frame++) host_frame(1,invite_header);
    assert(result_packet[30]==8 && result_packet[31]==2);
    test_guest_client=1;
    host_role=0;
    assert(guest_frame_at(50100,1,0)=='?');
    assert(read_result_score==1);
    puts("Windows Versus delivered the host's final score and HP while both result menus were open.");
    puts("Windows Kairi guest Blizzard used host MP, retried once, and synchronized MP and charge.");
    puts("Windows Versus guest snapshots cleared stale taps and required fresh presses after a gap.");
    puts("Windows Versus recovered a dropped guest Attack and ignored duplicates, acknowledged taps and old-epoch retries.");
    puts("Windows guest defense ticks once per active relay frame and stops during a pause.");
    puts("Windows host dispatched queued guest attacks once after recovery or Light Dash. Guard and Reversal canceled them.");
    puts("Guest aerial Attack, explicit Light Dash, and the Hard Practice aerial response passed.");
    return 0;
}
