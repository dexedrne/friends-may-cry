#include <assert.h>
#include "guest_dash.h"
#include "arena_snapshot.h"
static unsigned char test_image_base[1];
unsigned char *rmc_base = test_image_base;      /* the stand-in game image base (rmc.h) for the class vtables */
#include "settings.c"

static unsigned char menu[80], widgets[4][0x220], *slots[4], room[10], actor[0xd70], status[16], enemy[16],
    level[16];
static u64 active, ref, layout = 42;
static u64 arena_host, arena_partner;
static u64 test_attack_table;
static u8 keys, running;
static u32 system_id = 3, title_mode, title_cursor, title_count;
static u8 mapped, theater, ready, soft_reset;
static int new_layout;
int title_has_extras(void){return new_layout;}
int title_prepared_rows(void){return ready;}
static int back_sounds;
static u64 last_sound;
static u64 sound(u64 id,u64 play,u64 c,u64 d){
    last_sound=id;
    if(id==8){ assert(play==1 && !c && !d); ++back_sounds; }
    return 0;
}
static int original_rows, built_rows, opened_via_cheats;
static void add_widget(u64 list, int row, int x, int y, u64 resource, int id, u64 desc, u64 animation) {
    assert(list == active && row == original_rows + built_rows && row < 4);
    assert(!x && !y && resource == layout && id == (0x8000 | EXTRA_ID) && animation == desc + 8);
    assert(message(id, 0, 0, 0) == (u64)extra);
    slots[row] = widgets[row];
    ++built_rows;
    wr16(active + 4, row + 1);
}
static u64 native_build(u64 a, u64 b, u64 c, u64 d) {
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    built_rows = 0;
    wr16(active + 4, original_rows);
    for (int i = 0; i < 4; i++) {
        slots[i] = i < original_rows ? widgets[i] : NULL;
        wr64((u64)widgets[i] + 0x1f8, 100 + i);
    }
    return 7;
}
static u64 native_open(u64 id, u64 mode, u64 a, u64 b) {
    assert(id == 1 && mode == 0 && !a && !b);
    opened_via_cheats = 1;
    return build(0, 0, 0, 0);
}
static int point, appearance, requested = -1, mode, stores, fail_write;
static unsigned char *stock_text;
static u64 stub(u64 a, u64 b, u64 c, u64 d) {
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    return 0;
}
static u64 mock_message(u64 a, u64 b, u64 c, u64 d) {
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    return (u64)stock_text;
}
static u64 mock_tutorial(u64 a, u64 b, u64 c, u64 d) {
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    wr32((u64)status, 2);
    return 42;
}
static u8 draw_nodes[4][32], draw_more[4][32];
/* 4ad240 as 4ad390 hands out handles: 64 slots of 32 MiB segments, and slot 0 once all are taken.
 * Slot 0 stays with the fixed ids mock_decode answers below. */
static u64 handle_segments[64];
static int handle_table_full;
static unsigned handle_encodes, handle_refused_encode;   /* that one encode gets slot 0, as for an unlisted segment */
static u64 mock_encode(u64 p, u64 b, u64 c, u64 d) {
    (void)b;
    (void)c;
    (void)d;
    ++handle_encodes;
    u64 segment=p&~(u64)0x1ffffff;
    unsigned slot=1;
    while(slot<64 && handle_segments[slot] && handle_segments[slot]!=segment) ++slot;
    if(slot==64 || (handle_table_full && !handle_segments[slot]) || handle_encodes==handle_refused_encode)
        return 0x80000000u|(p&0x1ffffff);
    handle_segments[slot]=segment;
    return 0x80000000u|(u64)slot<<25|(p&0x1ffffff);
}
/* coop_guest.c's check, and 3ba9a0 (the engine's airborne test), which only a live fighter reaches.
 * Only its low byte answers. */
static uintptr_t stale_fighter, airborne_fighter;
static unsigned airborne_queries;
int practice_live(uintptr_t fighter) { return fighter && fighter!=stale_fighter; }
static u64 airborne_query(u64 fighter, u64 b, u64 c, u64 d) {
    assert(practice_live(fighter) && !b && !c && !d);
    ++airborne_queries;
    return fighter==airborne_fighter?0x101:0x100;
}
static u64 mock_decode(u64 id, u64 b, u64 c, u64 d) {
    (void)b;
    (void)c;
    (void)d;
    unsigned handle_slot=(unsigned)(id>>25)&63;
    if((id&0x80000000u) && handle_slot && handle_segments[handle_slot])
        return handle_segments[handle_slot]|(id&0x1ffffff);
    if(id==0x9876) return arena_partner;
    if(id==0x80001234) return arena_host;
    if(id==0x8000abcd) return arena_partner;
    if (id>=5 && id<=8) return (u64)draw_more[id-5];      /* this job's HUD-order list */
    if (clean_camp_frame) return id>=1 && id<=4?(u64)draw_nodes[id-1]:0;
    return id == 1 ? (u64)&ref : (u64)actor;
}
static u64 mock_enemy(u64 a, u64 b, u64 c, u64 d) {
    (void)b;
    (void)c;
    (void)d;
    assert(a == 135);
    return (u64)enemy;
}
static u64 mock_level(u64 a, u64 b, u64 c, u64 d) {
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    return (u64)level;
}
static unsigned char blade_names_row[96];
static u64 lookup_blade_row(u64 id,u64 b,u64 c,u64 d){
    assert(id==0x872 && !b && !c && !d);
    return (uintptr_t)blade_names_row;
}
static unsigned mirrored_swings,turns;
static int round_mp_fixture;
static u64 round_refill_mp(u64 sheet,u64 b,u64 c,u64 d){
    assert(!b && !c && !d);
    if(round_mp_fixture){
        wr32(sheet+0x180,rd32(sheet+0x184));
        wr64(sheet+0x1bc,0);
    }
    return 0;
}
static unsigned gauntlet_warnings;
static u64 gauntlet_warning(u64 text,u64 b,u64 c,u64 d){
    unsigned char expected[40];
    menu_encode(expected,"10 seconds left!");
    assert(!b && !c && !d && !strcmp((const char *)text,(const char *)expected));
    ++gauntlet_warnings;
    return 0;
}
static int sora_facing_fixture;
static void mirror_turn(uintptr_t fighter,float yaw){
    if(sora_facing_fixture){
        assert(fighter==arena_host);
        memcpy((void *)(fighter+0x68c),&yaw,sizeof yaw);
        return;
    }
    assert(fighter && yaw==1.f); ++turns;
}
static u64 mirror_bank(u64 bank,u64 slot,u64 c,u64 d){
    assert(!c && !d);
    return bank==1 && slot==600;
}
static void mirror_swing(uintptr_t bank,int slot,float start,float blend){
    assert(slot==600 && !start && !blend); ++mirrored_swings;
    wr32(bank-0x158+0x184,slot);
}
unsigned char *rmc_site(unsigned id) {
    switch (id) {
    case 0x17b710: return (void *)gauntlet_warning;
    case 0x3e0f10: return (void *)lookup_blade_row;
    case 0x3b6560: return (void *)mirror_turn;
    case 0x40d7a0: return (void *)mirror_bank;
    case 0x3c8cd0: return (void *)mirror_swing;
    case 0x3c20c0: return (void *)round_refill_mp;
    case 0x2e4950:
        return (void *)open_menu;
    case 0x15731e:
        return NULL;
    case 0x900724:
        return (void *)&system_id;
    case 0x9006b0:
        return &running;
    case 0xb1d5ec:
        return (void *)&title_mode;
    case 0xb1d5d8:
        return (void *)&active;
    case 0xb1d5e4:
        return (unsigned char *)&title_cursor;
    case 0xb1d5f0:
        return (unsigned char *)&title_count;
    case 0x2eb740: return (void *)sound;
    case 0xbf31a8: return &mapped;
    case 0xabac5a: return &soft_reset;
    case 0x2a11100: return (void *)&arena_host;
    case 0x2a239b0: return (void *)&arena_partner;
    case 0x2ae57b0: return (void *)&test_attack_table;
    case 0xb0d54d: return &theater;
    case 0x101f60: return (void *)stub;
    case 0xbef650:
        return (void *)&active;
    case 0xbef680:
        return (void *)&layout;
    case 0x5ba580:
        return menu;
    case 0x2f8e20:
        return (void *)add_widget;
    case 0x2f8db0:
    case 0x166ba0:
    case 0x1672c0:
    case 0x2f8c90:
    case 0x2fa1d0:
    case 0x2f7fb0:
        return (void *)stub;
    case 0x717008:
        return room;
    case 0x4ad270:
        return (void *)mock_decode;
    case 0x4ad240:
        return (void *)mock_encode;
    case 0x3ba9a0:
        return (void *)airborne_query;
    case 0x3ebf30:
        return (void *)mock_enemy;
    case 0x3ee8c0:
        return (void *)mock_level;
    default:
        abort();
    }
}
void rmc_hook(unsigned id, void *fn, void **orig) {
    (void)id;
    (void)fn;
    (void)orig;
}
void rmc_fail(const char *msg) {
    fprintf(stderr, "%s\n", msg);
    abort();
}
static unsigned buttons;
unsigned menu_buttons(void) { return buttons; }
void menu_pad_text(char *text, size_t cap, int row) { snprintf(text, cap, "Input %d", row); }
static u8 f7, f1;
int menu_key(int t) { return t == 1 ? keys : t == 2 ? f7 : t == 3 ? f1 : 0; }
void look_frame(void) {}
void look_refresh_weapon(void) {}
void cheats_frame(void) {}
void campaign_frame(void) {}
void campaign_handback(void) {}
const unsigned char *campaign_message(int id) {
    (void)id;
    return NULL;
}
static int friends_save;
int campaign_friends(void) { return friends_save; }
int campaign_mode(void) { return mode; }
void look_save_open(void) { point=1; }
const char *look_reason(int save) { return save && !point ? "Left save point" : NULL; }
int look_current(void) { return appearance; }
const char *look_request(int target,int save) {
    if (look_reason(save)) return look_reason(save);
    if (!look_available(target)) return "Missing character pack";
    requested = appearance = target;
    return NULL;
}
static int kairi_installed, hd_installed, axel_installed, chakram_set, weapon_value, weapon_sets;
int look_available(int target) { return target == 5 ? kairi_installed : target == 4 ? hd_installed : target == 3 ? axel_installed : target != 2; }
/* logo.c's title screens, as there (logo_test.c tests them in full) */
int title_screen_available(int s) { return !s || (s == 1 && (look_available(1) || look_available(2))) || (s == 2 && look_available(3)); }
int title_screen(void) { int s = rmc_int("display", "title_screen"); return s >= 0 && s <= 2 && title_screen_available(s) ? s : 0; }
int title_screen_select(int s){return settings_store("display","title_screen",s);}
int title_screen_next(int s) { for (int i = 1; i <= 3; ++i) if (title_screen_available((s + i) % 3)) return (s + i) % 3; return 0; }
int title_screen_cycle(void) { int to = title_screen_next(title_screen()); settings_store("display", "title_screen", to); return to; }
void look_reset(void){appearance=0;}
void look_sora_guest_weapon(int active){(void)active;}
int look_weapon_ready(void) { return chakram_set; }
int look_weapon(void) { return weapon_value; }
const char *look_weapon_set(int value, int save) {
    if (look_reason(save)) return look_reason(save);
    ++weapon_sets;
    weapon_value = value;
    return NULL;
}
int settings_store(const char *s, const char *k, int v) {
    if (fail_write)
        return 0;
    ++stores;
    rmc_config_publish(s, k, v);
    return 1;
}
#include "guest_pad.h"
static void assert_menu_text(const unsigned char *actual,const char *expected){
    unsigned char encoded[128];
    menu_encode(encoded,expected);
    assert(!strcmp((const char *)actual,(const char *)encoded));
}

static void test_versus_series_menu(void){
    struct mp_settings saved=mp;
    int session=pc_session;
    unsigned char score[12]={0};
    pc_session=pc_arena=1;
    mp_joined=practice=mp_outcome=mp_round=guest_round_hp=0;
    host_next_round=mp_wins[0]=mp_wins[1]=0;
    assert(mp_pc_wire_hp(0)==UINT32_MAX);
    mp=(struct mp_settings){.rounds=2,.fighter=1,.hp=LONG_DUEL_HP_INDEX};
    mp_partner=2;
    mp_room=mp_places[0];
    for(int round=1;round<=3;round++){
        mp_pc_round(100);
        assert(mp_round==round && mp_life[0]==360 && mp_life[1]==360);
        mp_life[0]=round==3?0:17;
        mp_life[1]=round==3?17:0;
        mp_pc_round(200);
        draw_page();
        assert_menu_text(rows[0]+2,round==3?"Host wins match  2 - 1":"Host wins round");
        assert_menu_text(rows[1]+2,round==3?"Rematch":"Next round");
        if(round<3) assert(select_row(1)==-2);
    }
    mp_pc_write_score(score);
    assert(!memcmp(score,"ARENAWIN\0\3\2\1",12));
    unsigned host=mp_pc_wire_hp(0),guest=mp_pc_wire_hp(1);
    assert(select_row(1)==-2);
    mp_round_clock(250,0);
    unsigned ready_host=mp_pc_wire_hp(0),ready_guest=mp_pc_wire_hp(1);
    assert(!mp_until && ready_host==360 && ready_guest==360);
    mp_pc_round(300);
    assert(mp_round==1 && !mp_wins[0] && !mp_wins[1] && mp_life[0]==360 && mp_life[1]==360);

    /* The guest missed both earlier results. Repeat the final snapshot without awarding another point. */
    mp_joined=1;
    assert(mp_pc_snapshot(1,mp_room,360,360));
    for(int repeat=0;repeat<2;repeat++){
        assert(mp_pc_snapshot(3,mp_room,host,guest));
        mp_pc_read_score(score);
        draw_page();
        show_help();
        assert_menu_text(rows[0]+2,"Host wins match  2 - 1");
        assert_menu_text(rows[1]+2,"Waiting for host");
        assert_menu_text(help,"Round 3/3   Host - Guest   Score 2 - 1   HP 0 - 17");
    }
    score[11]=3;
    mp_pc_read_score(score);
    assert(!mp_round);
    draw_page();
    assert_menu_text(rows[0]+2,"Guest wins round  0 - 17");
    score[9]=2; score[10]=score[11]=1;
    mp.rounds=1;
    mp_pc_read_score(score);
    draw_page();
    assert_menu_text(rows[0]+2,"Match draw  1 - 1");
    score[0]=0;
    mp_pc_read_score(score);
    assert(!mp_round);
    assert(mp_pc_snapshot(1,mp_room,ready_host,ready_guest));
    mp_pc_read_score(score);
    assert(!mp_outcome && mp_life[0]==360 && mp_life[1]==360);
    puts("Windows Versus series fixture passed host and guest results, tied series and rematch handshake.");
    mp=saved;
    pc_session=session;
    mp_until=0;
    mp_room=mp_round=mp_joined=mp_outcome=guest_round_hp=pc_arena=0;
    mp_partner=-1;
}

static void test_four_rows(void) {
    assert(snapshot_pose_due(12,9,9) && snapshot_pose_due(12,12,9));
    assert(!snapshot_pose_due(12,12,12) && !snapshot_pose_due(12,15,9));
    float yaw[2]; /* +pi and -pi are both valid directions. */
    assert(snapshot_headings(0x40490fdb,0xc0490fdb,yaw) && yaw[0]>3 && yaw[1]<-3);
    assert(!snapshot_headings(0x7fc00000,0,yaw) && !snapshot_headings(0,0x7f800000,yaw));
    unsigned char replica[0x190]={0};
    uintptr_t fighter=(uintptr_t)replica;
    mirrored_swings=turns=0;
    wr32(fighter+8,17); wr64(fighter+0x158,1); wr64(fighter+0x160,2);
    /* mock_decode returns actor as the Objentry for object 17. */
    memcpy(actor+8,"HM_ROX_RTN",11);
    memcpy(actor+40,"HM_ROX_RTN.mset",16);
    unsigned model=snapshot_model(fighter);
    actor[40]='X';
    snapshot_apply_pose(fighter,model,600,1.f);
    actor[40]='H';
    assert(!turns && !mirrored_swings);
    snapshot_apply_pose(fighter,model,600,1.f);
    snapshot_apply_pose(fighter,model,600,1.f);
    snapshot_apply_pose(fighter,model,601,1.f);
    assert(turns==3 && mirrored_swings==1);
    memset(actor+8,0,64);
    for(const char *cancel="GVJ"; *cancel; cancel++){
        struct guest_pad tap={0};
        guest_sample_buttons(&tap,0,'F');
        guest_sample_buttons(&tap,*cancel=='J',0);
        if(*cancel!='J') guest_sample_defense(&tap,*cancel);
        assert(guest_command(&tap,0,'.')==*cancel);
        assert(guest_command(&tap,0,'.')=='.');
        guest_sample_buttons(&tap,0,'F');
        assert(guest_command(&tap,0,'.')=='F');
        assert(guest_command(&tap,0,'.')=='.');
    }
    for(const char *defense="GV"; *defense; defense++){
        struct guest_pad tap={0};
        guest_sample_buttons(&tap,1,0);
        guest_sample_defense(&tap,*defense);
        assert(guest_command(&tap,0,'.')==*defense);
        assert(guest_command(&tap,0,'.')=='.');
        guest_sample_buttons(&tap,0,0);
        guest_sample_defense(&tap,0);
        guest_sample_buttons(&tap,1,0);
        assert(guest_command(&tap,0,'.')=='J');
    }
    struct guest_pad guest_pad={0};
    guest_sample_buttons(&guest_pad,0,'H');
    guest_sample_buttons(&guest_pad,0,'F');
    assert(guest_command(&guest_pad,0,'.')=='H');
    assert(guest_command(&guest_pad,0,'.')=='.');
    guest_sample_buttons(&guest_pad,0,0);
    guest_sample_buttons(&guest_pad,1,0);
    guest_sample_buttons(&guest_pad,0,0);
    assert(guest_command(&guest_pad,0,'D')=='J');
    assert(guest_command(&guest_pad,0,'D')=='D');
    guest_sample_buttons(&guest_pad,1,0);
    assert(guest_command(&guest_pad,1,'.')=='J');
    guest_sample_buttons(&guest_pad,1,0);
    assert(guest_command(&guest_pad,1,'.')=='F');
    guest_sample_buttons(&guest_pad,0,'F');
    guest_sample_buttons(&guest_pad,0,0);
    assert(guest_command(&guest_pad,0,'D')=='F');
    assert(guest_command(&guest_pad,0,'D')=='D');
    guest_sample_buttons(&guest_pad,1,'F');
    guest_sample_buttons(&guest_pad,0,0);
    assert(guest_command(&guest_pad,0,'.')=='J');
    assert(guest_command(&guest_pad,0,'.')=='F');
    assert(guest_command(&guest_pad,0,'.')=='.');
    guest_sample_buttons(&guest_pad,0,'F');
    assert(guest_command(&guest_pad,0,'.')=='F');
    guest_sample_buttons(&guest_pad,0,'F');
    assert(guest_command(&guest_pad,0,'D')=='D');
    guest_sample_buttons(&guest_pad,0,0);
    guest_sample_buttons(&guest_pad,0,'F');
    assert(guest_command(&guest_pad,0,'.')=='F');
    guest_sample_defense(&guest_pad,'G');
    assert(guest_command(&guest_pad,0,'.')=='G');
    guest_sample_defense(&guest_pad,'G');
    assert(guest_command(&guest_pad,0,'.')=='.');
    guest_sample_defense(&guest_pad,'V');
    assert(guest_command(&guest_pad,0,'.')=='.');
    guest_sample_defense(&guest_pad,0);
    guest_sample_defense(&guest_pad,'G');
    guest_sample_defense(&guest_pad,'V');
    assert(guest_command(&guest_pad,0,'.')=='G');
    assert(practice_action(0x4000,'.',127)=='G' && practice_action(0x4000,'.',128)=='V');
    guest_sample_defense(&guest_pad,0);
    guest_sample_defense(&guest_pad,arena_defense(0x4000,255));
    assert(guest_command(&guest_pad,0,'.')=='V');
    guest_sample_defense(&guest_pad,arena_defense(0x4000,0));
    assert(guest_command(&guest_pad,0,'.')=='.');
    guest_sample_shortcut(&guest_pad,1,1,'G');
    guest_sample_buttons(&guest_pad,1,'F');
    guest_sample_defense(&guest_pad,'V');
    assert(guest_command(&guest_pad,0,'D')=='D');
    guest_sample_buttons(&guest_pad,0,0);
    guest_sample_defense(&guest_pad,0);
    guest_sample_defense(&guest_pad,'V');
    assert(guest_command(&guest_pad,0,'.')=='V');

    for(unsigned rt=0;rt<=255;rt+=255){
        struct guest_pad chord={0};
        guest_sample_arena(&chord,0x4000,0,rt,0);
        assert(guest_command(&chord,0,'.')==(rt?'V':'G'));
        guest_sample_arena(&chord,0x6000,255,rt,0);
        assert(guest_command(&chord,0,'.')=='F');
        guest_sample_arena(&chord,0x2000,255,0,0);
        assert(guest_command(&chord,0,'.')=='.');
        guest_sample_arena(&chord,0,0,0,0);
        guest_sample_arena(&chord,0x2000,255,0,0);
        assert(guest_command(&chord,0,'.')=='H');
    }
    pc_arena=1;
    mp_round_clock(100,0);
    assert(!mp_until && !mp_round);
    mp_round_clock(1000,1);
    assert(mp_life[0]==360 && mp_life[1]==360 && mp_until==121000);
    unsigned sheets[2][2]={{0}};
    mp_life[1]=240;
    mp_pc_host_gauges((uintptr_t)sheets[0],(uintptr_t)sheets[1]);
    assert(sheets[0][0]==360 && sheets[1][0]==240 && sheets[0][1]==360 && sheets[1][1]==360);
    mp_joined=1;
    int old_session=pc_session,old_room=mp_room;
    pc_session=1; mp_room=mp_places[mp.arena];
    assert(!mp_pc_snapshot(2,mp_room,360,0));
    assert(!mp_outcome && !guest_round_hp);
    assert(!mp_pc_snapshot(1,mp_room,370,60));
    mp_pc_guest_gauges((uintptr_t)sheets[0],(uintptr_t)sheets[1]);
    assert(sheets[0][0]==360 && sheets[1][0]==240);
    assert(!mp_pc_snapshot(1,mp_room+1,360,360));
    assert(mp_pc_snapshot(1,mp_room,360,360));
    assert(mp_pc_snapshot(1,mp_room,256,255));
    assert(!mp_pc_snapshot(3,mp_room,256,255));
    assert(!mp_outcome && mp_life[0]==256 && mp_life[1]==255);
    assert(mp_pc_snapshot(2,mp_room,256,255) && mp_outcome==2);
    assert(!mp_pc_snapshot(0,0,0,0) && mp_outcome==2);
    assert(mp_pc_snapshot(1,mp_room,360,360) && !mp_outcome);
    assert(mp_pc_snapshot(3,mp_room,0,255) && mp_outcome==3 && !mp_life[0]);
    assert(mp_pc_snapshot(1,mp_room,360,360) && !mp_outcome);
    assert(mp_pc_snapshot(4,mp_room,256,256) && mp_outcome==4);
    assert(mp_pc_snapshot(1,mp_room,180,60) && !mp_outcome);
    mp_pc_guest_gauges((uintptr_t)sheets[0],(uintptr_t)sheets[1]);
    assert(sheets[0][0]==180 && sheets[1][0]==60);
    unsigned char dummy[0x680]={0};
    arena_host=(u64)actor;
    arena_partner=(u64)dummy;
    wr64(arena_partner+0x5c0,(u64)status);
    wr64(arena_host+0x5c0,(u64)sheets[0]);
    unsigned long long host_deadline=mp_until;
    mp_until=0; /* Guests never start the host round clock. */
    wr32((u64)status,3);
    assert(mp_pc_hit(arena_host,(u64)status,0,50,0)==0);
    assert(mp_pc_hit(arena_partner,(u64)sheets[0],0,200,0)==0);
    assert(mp_pc_hit(arena_host,(u64)sheets[1],0,50,0)==50);
    assert(mp_pc_hit(arena_host,(u64)status,0,50,1)==50);
    mp_departure=1;
    assert(mp_pc_hit(arena_host,(u64)status,0,50,0)==50);
    mp_departure=0;
    guest_round_hp=0; /* Untagged short invites keep legacy host behavior. */
    mp.hp=1;
    assert(mp_pc_hit(arena_host,(u64)status,0,50,0)==2);
    assert(mp_pc_hit(arena_host,(u64)status,0,1,0)==1);
    for(int rule=0;rule<(int)(sizeof mp_hp/sizeof *mp_hp);rule++){
        mp.hp=rule; int maximum=mp_hp[rule];
        mp_joined=0; mp_until=host_deadline; mp_life[0]=maximum/2; mp_life[1]=0;
        unsigned host=mp_pc_wire_hp(0),guest=mp_pc_wire_hp(1);
        mp_joined=1; mp_until=0; guest_round_hp=0;
        mp_life[0]=mp_life[1]=maximum;
        if(rule<LONG_DUEL_HP_INDEX){
            assert(mp_pc_snapshot(1,mp_room,maximum/2,1) && !guest_round_hp);
            assert(mp_pc_snapshot(2,mp_room,maximum/2,1) && mp_outcome==2 && !guest_round_hp);
        }else if(rule>LONG_DUEL_HP_INDEX){
            assert(!mp_pc_snapshot(1,mp_room,maximum/2,1) && !guest_round_hp);
            assert(mp_pc_hit(arena_host,(u64)status,0,50,0)==0);
        }
        assert(!mp_pc_snapshot(1,mp_room,host,guest+maximum+1)); assert(!guest_round_hp);
        assert(mp_pc_snapshot(1,mp_room,host,guest));
        assert(guest_round_hp && mp_life[0]==maximum/2 && !mp_life[1]);
        mp_pc_guest_gauges((uintptr_t)sheets[0],(uintptr_t)sheets[1]);
        assert(sheets[0][0]==(unsigned)maximum/2 && sheets[1][0]==1 && sheets[1][1]==(unsigned)maximum);
        assert(mp_pc_hit(arena_host,(u64)status,0,50,0)==0);
        if(rule>LONG_DUEL_HP_INDEX){
            assert(mp_pc_snapshot(2,mp_room,host,guest) && mp_outcome==2);
            mp_joined=0;
            mp_round=1;
            mp.rounds=0;
            mp_next_round();
            mp_pc_round(100);
            assert(mp_life[0]==maximum && mp_life[1]==maximum && !mp_outcome && mp_round==1);
            assert(mp_wins[0]==0 && mp_wins[1]==0);
            mp_pc_host_gauges((uintptr_t)sheets[0],(uintptr_t)sheets[1]);
            assert(sheets[0][0]==(unsigned)maximum && sheets[0][1]==(unsigned)maximum &&
                   sheets[1][0]==(unsigned)maximum && sheets[1][1]==(unsigned)maximum);
            mp_joined=1;
            mp_until=0;
        }
    }
    pc_session=old_session; mp_room=old_room;
    mp_life[0]=360; mp_life[1]=240;
    mp.hp=LONG_DUEL_HP_INDEX;
    mp_until=host_deadline;
    mp_joined=0;
    wr32((u64)status,240);
    unsigned char host_weapon[0x920]={0};
    wr64(arena_host+0xd60,(uintptr_t)host_weapon);
    wr32((uintptr_t)host_weapon+0x6a0,0x80001234);
    assert(mp_pc_hit((uintptr_t)host_weapon,(u64)status,0,7,0)==7);
    assert(mp_life[1]==233 && mp_pc_wire_hp(1)==233);
    mp_life[1]=240;
    wr64(arena_host+0xd60,0);
    assert(mp_pc_hit(arena_host,(u64)status,0,400,1)==400 && mp_life[1]==240);
    /* Both seats score Sora's authored ground and aerial contacts independently of campaign Attack. */
    int saved_fighter=mp.fighter,saved_partner=mp_partner;
    uintptr_t fighters[]={arena_host,arena_partner};
    uintptr_t gauges[]={(uintptr_t)sheets[0],(uintptr_t)status};
    const u16 hits[][3]={{126,100,6},{127,80,5},{129,200,12},{201,100,6},{199,100,6},{133,200,12}};
    for(int side=0;side<2;side++){
        mp.fighter=side?2:MP_SORA;
        mp_partner=side?MP_SORA:2;
        int target=1-side;
        mp_life[target]=360;
        wr32(gauges[target],360);
        int hp=360;
        unsigned char attack[16]={0};
        for(unsigned hit=0;hit<sizeof hits/sizeof *hits;hit++){
            wr16((uintptr_t)attack+2,hits[hit][0]);
            wr16((uintptr_t)attack+6,hits[hit][1]);
            assert(mp_pc_hit(fighters[side],gauges[target],(uintptr_t)attack,side?3:29,0)==hits[hit][2]);
            hp-=hits[hit][2];
            assert(mp_pc_wire_hp(target)==(unsigned)hp);
        }
        attack[4]=5;
        attack[5]=1;
        assert(mp_pc_hit(fighters[side],gauges[target],(uintptr_t)attack,17,0)==17);
        assert(mp_pc_wire_hp(target)==(unsigned)(hp-17));
        attack[5]=0;
        pc_arena=0;
        assert(mp_pc_hit(fighters[side],gauges[target],(uintptr_t)attack,29,0)==29);
        pc_arena=1;
        assert(mp_pc_wire_hp(target)==(unsigned)(hp-17));
    }
    mp.fighter=saved_fighter;mp_partner=saved_partner;
    mp_life[0]=360;mp_life[1]=240;
    wr32((uintptr_t)sheets[0],360);wr32((uintptr_t)status,240);
    unsigned char axel_row[96]={0},saved_names[64];
    memcpy(blade_names_row+8,"N_PO010_SIT_RTN",16);
    memcpy(blade_names_row+40,"N_PO010_SIT_RTN.mset",21);
    memcpy(saved_names,blade_names_row+8,64);
    mp_axel_guest_banks((uintptr_t)axel_row,(uintptr_t)blade_names_row);
    assert(!strcmp((char*)axel_row+40,"MP_AXEL_RTN.mset"));
    assert(!strcmp((char*)blade_names_row+40,"MP_AXEL_DISC.mset"));
    assert(!strcmp((char*)blade_names_row+8,"MP_AXEL_DISC"));
    mp_restore_blade_names();
    assert(!memcmp(saved_names,blade_names_row+8,64) && !mp_blade_row);
    unsigned char blade[0x920]={0},owner[0x920]={0};
    u32 blade_type=0x872;
    uintptr_t previous_partner=arena_partner;
    arena_partner=(uintptr_t)owner;
    wr64(arena_partner+0x8b8,(uintptr_t)blade+0x7b0);
    wr64((uintptr_t)blade+0x918,(uintptr_t)&blade_type);
    wr32((uintptr_t)blade+0x6a0,0x9876);
    wr32((uintptr_t)blade+0x4dc,7);
    mp_update_guest_blade(arena_partner);
    assert(guest_blade==(uintptr_t)blade && rd32(guest_blade+0x4dc)==2);
    mp_pc_hit(guest_blade,(uintptr_t)sheets[0],0,17,0);
    assert(mp_life[0]==343);
    wr32(guest_blade+0x6a0,1); /* The attachment now belongs to another actor. */
    assert(mp_pc_hit(guest_blade,(uintptr_t)sheets[0],0,400,0)==0);
    assert(mp_life[0]==343);
    assert(mp_pc_hit(guest_blade,(uintptr_t)sheets[1],0,17,0)==17);
    wr32(guest_blade+0x6a0,0x9876);
    mp_release_guest_blade();
    assert(!guest_blade && rd32((uintptr_t)blade+0x4dc)==7);
    arena_partner=previous_partner; mp_life[0]=360;
    unsigned char cure[16]={0};
    cure[4]=6; cure[5]=1;
    host_defense.actor=arena_host;
    assert(!mp_host_defense_sample(0x4100,0,0,1)); /* L1 + Square is a shortcut. */
    assert(!mp_host_defense_sample(0x4000,0,0,1));
    mp_host_defense_sample(0,0,0,1);
    assert(!mp_host_defense_sample(0x4000,0,1,1)); /* An attack or hit reaction owns the actor. */
    mp_host_defense_sample(0,0,0,1);
    assert(mp_host_defense_sample(0x4000,0,0,1)=='G');
    assert(mp_pc_hit(arena_partner,(uintptr_t)sheets[0],0,12,0)==0 && mp_life[0]==360);
    assert(mp_pc_hit(arena_partner,(uintptr_t)sheets[0],0,4,0)==0);
    assert(!mp_host_defense_sample(0x4000,0,0,1));
    for(int frame=0;frame<ARENA_GUARD_RECOIL;frame++) mp_pc_combat_tick(arena_host,arena_partner);
    assert(mp_pc_hit(arena_partner,(uintptr_t)sheets[0],0,12,0)==12 && mp_life[0]==348);
    mp_host_defense_sample(0,0,0,1);
    assert(!mp_host_defense_sample(0x4000,0,0,1)); /* Released and pressed during rearm. */
    for(int frame=0;frame<ARENA_GUARD_REARM;frame++) assert(!mp_host_defense_sample(0x4000,0,0,1));
    assert(mp_pc_hit(arena_partner,(uintptr_t)sheets[0],0,12,0)==12 && mp_life[0]==336);
    mp_host_defense_sample(0,0,0,1);
    assert(mp_host_defense_sample(0x4000,255,0,1)=='V');
    assert(mp_pc_hit(arena_partner,(uintptr_t)sheets[0],0,12,0)==0 && mp_life[0]==336);
    for(int frame=0;frame<12;frame++) mp_host_defense_sample(0x4000,255,0,1);
    assert(mp_pc_hit(arena_partner,(uintptr_t)sheets[0],0,12,0)==12 && mp_life[0]==324);
    for(int frame=0;frame<12;frame++) mp_host_defense_sample(0,0,0,1);
    assert(mp_host_defense_sample(0x4000,0,0,1)=='G');
    float saved_position;
    memcpy(&saved_position,(void *)(arena_partner+0x670),4);
    memcpy((void *)(arena_partner+0x670),(float[]){300.f},4);
    assert(mp_pc_hit(arena_partner,(uintptr_t)sheets[0],0,12,0)==12 && mp_life[0]==312);
    unsigned char host_spell[16]={0};
    host_spell[5]=1;
    assert(mp_pc_hit(arena_partner,(uintptr_t)sheets[0],(uintptr_t)host_spell,12,0)==0 && mp_life[0]==312);
    memcpy((void *)(arena_partner+0x670),&saved_position,4);
    mp_life[0]=360;
    mp_round_clock(999,0);
    assert(!host_defense.guard && !host_defense.reversal);
    mp_round_clock(999,1);
    assert(!mp_host_defense_sample(0x4000,0,0,1));
    mp_host_defense_sample(0,0,0,1);
    assert(!mp_host_defense_sample(0x4000,0,0,1)); /* Rearm survives the pause. */
    for(int frame=0;frame<ARENA_GUARD_REARM;frame++) assert(!mp_host_defense_sample(0x4000,0,0,1));
    mp_host_defense_sample(0,0,0,1);
    mp_round_clock(1000,0);
    mp_round_clock(1000,1);
    assert(!mp_host_defense_sample(0x4000,255,0,1)); /* Square was first pressed during the pause. */
    mp_host_defense_sample(0,0,0,1);
    assert(mp_host_defense_sample(0x4000,255,0,1)=='V');
    host_defense.reversal=host_defense.reversal_rearm=0;
    mp_host_defense_sample(0,0,0,1);
    assert(!mp_host_defense_sample(0,0,0,0)); /* The unfocused pad sample is neutral. */
    assert(!mp_host_defense_sample(0x4000,0,0,1));
    mp_host_defense_sample(0,0,0,1);
    assert(mp_host_defense_sample(0x4000,0,0,1)=='G');
    host_defense.guard=host_defense.guard_rearm=0;
    puts("Windows host Guard and Reversal fixture passed contact, resume, focus and expiry checks.");
    assert(mp_pc_hit(arena_host,(u64)status,(u64)cure,40,0)==0 && mp_life[1]==240);
    assert(mp_pc_hit(arena_partner,(u64)status,(u64)cure,150,0)==120 && mp_life[1]==360);
    assert(mp_pc_hit(arena_partner,(u64)status,(u64)cure,40,0)==0);
    mp_life[1]=240;
    assert(mp_guest_reversal(1)==12 && !mp_guest_guard(1));
    assert(mp_pc_hit(arena_host,(u64)status,0,50,0)==0 && mp_life[1]==240);
    for(int frame=0;frame<12;frame++) mp_guest_guard_tick();
    assert(!mp_guest_reversal(1));
    assert(!mp_guest_reversal_ready());
    assert(!mp_guest_guard(1));
    for(int frame=12;frame<23;frame++) mp_guest_guard_tick();
    assert(!mp_guest_guard(1));
    assert(!mp_guest_reversal_ready());
    mp_guest_guard_tick();
    assert(mp_guest_reversal_ready());
    assert(mp_guest_guard(1));
    for(int frame=1;frame<8;frame++) mp_guest_guard_tick();
    assert(mp_pc_hit(arena_host,(u64)status,0,30,0)==0 && mp_life[1]==240);
    assert(mp_pc_hit(arena_host,(u64)status,0,4,0)==0);
    mp_guest_guard_tick();
    assert(!mp_guest_guard(1));
    for(int frame=8;frame<24;frame++){
        mp_guest_guard_tick();
        mp_pc_combat_tick(arena_host,arena_partner);
    }
    assert(mp_guest_guard(1));
    float distant=300.f;
    memcpy((void *)(arena_partner+0x670),&distant,sizeof distant);
    assert(mp_pc_hit(arena_host,(u64)status,0,10,0)==10 && mp_life[1]==230);
    unsigned char spell[16]={0};
    spell[5]=1;
    assert(mp_pc_hit(arena_host,(u64)status,(u64)spell,10,0)==0 && mp_life[1]==230);
    mp_life[1]=240;
    mp_round_clock(2000,0);
    assert(!mp_guest_guard(0));
    assert(mp_pc_hit(arena_host,(u64)status,0,50,0)==0 && mp_life[1]==240);
    mp_round_clock(250000,0);
    assert(!mp_outcome && mp_round==1 && mp_life[1]==240);
    mp_round_clock(300000,1);
    assert(!mp_outcome && mp_until==419000);
    assert(mp_pc_hit(arena_host,(u64)status,0,50,0)==50 && mp_life[1]==190);
    mp_round_clock(418999,1);
    assert(!mp_outcome);
    mp_round_clock(419000,1);
    assert(mp_outcome==2);
    mp_pc_host_gauges((uintptr_t)sheets[0],(uintptr_t)status);
    assert(mp_pc_hit(arena_host,(uintptr_t)status,0,30,0)==0);
    assert(mp_pc_hit(arena_partner,(uintptr_t)sheets[0],0,30,0)==0);
    assert(mp_pc_wire_hp(0)==sheets[0][0] && mp_pc_wire_hp(1)==rd32((uintptr_t)status));
    mp_next_round();
    assert(!mp_until && !round_paused_at && !mp_outcome);
    mp_until=0;
    mp_round=0;
    pc_arena=practice=1;
    mp_pc_round(1000);
    assert(mp_life[0]==360 && mp_life[1]==360 && !practice_dummy_released());
    practice_cpu=arena_partner;
    wr64(practice_cpu+0x5c0,(u64)status);
    wr32((u64)status,360);
    assert(mp_pc_hit(arena_host,(u64)status,0,0,0)==0 && !practice_dummy_released());
    assert(mp_pc_hit(arena_host,(u64)status,0,40,0)==40 && mp_life[1]==320);
    assert(practice_dummy_released());
    mp_life[1]=1;
    wr32((u64)status,1);
    int applied=mp_pc_hit(arena_host,(u64)status,0,10,0);
    assert(applied==10 && rd32((u64)status)>(unsigned)applied);
    wr32((u64)status,rd32((u64)status)-applied);
    assert(mp_life[1]==PRACTICE_HP && !mp_outcome);
    assert(mp_pc_hit(arena_host,(u64)status,0,7,0)==7);
    mp_pc_round(1001);
    assert(mp_life[1]==PRACTICE_HP-7 && practice_dummy_released() && !mp_outcome);
    mp.level=2; mp.cpu=0;
    wr64(practice_cpu+0x8b8,(uintptr_t)blade+0x7b0);
    mp_update_guest_blade(practice_cpu);
    mp_life[0]=360; sheets[0][0]=360;
    assert(mp_pc_hit((uintptr_t)blade,(uintptr_t)sheets[0],0,7,0)==7 && mp_life[0]==353);
    wr32((uintptr_t)blade+0x6a0,1);
    assert(mp_pc_hit((uintptr_t)blade,(uintptr_t)sheets[0],0,7,0)==0 && mp_life[0]==353);
    wr32((uintptr_t)blade+0x6a0,0x9876);
    mp_release_guest_blade();
    mp.level=3; mp.cpu=0;
    mp_life[1]=360;
    wr32((u64)status,360);
    memcpy((void *)(practice_cpu+0x670),(float[]){100},4);
    mp_reset_host_defense();
    host_defense.actor=arena_host;
    mp_life[0]=PRACTICE_HP;
    assert(mp_host_defense_sample(0x4000,0,0,1)=='G');
    float defense_delta[3]={10.f,2.f,-10.f};
    assert(mp_pc_defense_delta(arena_host,(uintptr_t)defense_delta));
    assert(defense_delta[0]==0.f && defense_delta[1]==2.f && defense_delta[2]==0.f);
    assert(mp_pc_hit(practice_cpu,(uintptr_t)sheets[0],0,12,0)==0 && mp_life[0]==PRACTICE_HP);
    assert(mp_pc_hit(practice_cpu,(uintptr_t)sheets[0],0,4,0)==0);
    mp_host_defense_sample(0,0,0,1);
    assert(mp_host_defense_sample(0x4000,255,0,1)=='V');
    float defense_start[3];
    memcpy(defense_start,(void *)(arena_host+0x670),sizeof defense_start);
    host_defense.path=arena_reversal_path(defense_start[0],defense_start[2],0.f);
    assert(mp_pc_defense_delta(arena_host,(uintptr_t)defense_delta));
    assert(defense_delta[0]==0.f && defense_delta[1]==2.f && defense_delta[2]==9.f);
    assert(!mp_pc_defense_delta(practice_cpu,(uintptr_t)defense_delta));
    assert(mp_pc_hit(practice_cpu,(uintptr_t)sheets[0],0,12,0)==0 && mp_life[0]==PRACTICE_HP);
    for(int frame=0;frame<12;frame++) mp_host_defense_sample(0x4000,255,0,1);
    assert(!mp_pc_defense_delta(arena_host,(uintptr_t)defense_delta));
    assert(mp_pc_hit(practice_cpu,(uintptr_t)sheets[0],0,12,0)>0 && mp_life[0]<PRACTICE_HP);
    mp_reset_host_defense();
    mp_life[0]=PRACTICE_HP;
    host_defense.actor=arena_host;

    assert(mp_stock_pad_filter(0x8000,1)==0);
    assert(mp_stock_pad_filter(0x8400,1)==0x400);
    assert(mp_stock_pad_filter(0,1)==0);
    assert(mp_stock_pad_filter(0x8400,1)==0x8400);
    assert(mp_stock_pad_filter(0x8000,1)==0);
    assert(mp_stock_pad_filter(0x8000,0)==0x8000);
    assert(mp_stock_pad_filter(0,0)==0);
    assert(mp_stock_pad_filter(0xa100,1)==0x2100 && !host_defense.dash_pending);
    assert(mp_stock_pad_filter(0x2000,1)==0x2000);
    assert(mp_stock_pad_filter(0,1)==0);
    float dash_from[3]={0.f,0.f,0.f},dash_to[3]={330.f,0.f,0.f};
    memcpy((void *)(arena_host+0x670),dash_from,sizeof dash_from);
    memcpy((void *)(practice_cpu+0x670),dash_to,sizeof dash_to);
    assert(mp_host_defense_sample(0x4000,255,0,1)=='V');
    for(int frame=1;frame<=24;frame++){
        mp_host_defense_sample(0,0,0,1);
        if(frame<12) continue;
        host_defense.dash_pending=1;
        assert(mp_stock_dash_begin(arena_host,practice_cpu,0)==(frame==24));
        assert(!host_defense.dash_pending);
    }
    mp_reset_host_defense();
    host_defense.actor=arena_host;
    assert(mp_stock_pad_filter(0x2500,1)==0x2500); /* L1 shortcut */
    assert(mp_stock_pad_filter(0x2100,1)==0x2100); /* No press on L1 release */
    assert(!mp_stock_dash_begin(arena_host,practice_cpu,0));
    assert(mp_stock_pad_filter(0,1)==0);
    assert(mp_stock_pad_filter(0x2100,1)==0);
    assert(mp_stock_pad_filter(0,1)==0);
    assert(mp_stock_pad_filter(0x2000,1)==0x2000);
    assert(!mp_stock_dash_begin(arena_host,practice_cpu,0));
    assert(mp_stock_pad_filter(0,1)==0);
    assert(mp_stock_pad_filter(0x2100,1)==0);
    assert(mp_stock_dash_begin(arena_host,practice_cpu,0));
    assert(mp_pc_defense_delta(arena_host,(uintptr_t)defense_delta));
    assert(defense_delta[0]==45.f && defense_delta[1]==2.f && defense_delta[2]==0.f);
    practice=0;
    assert(mp_pc_defense_delta(arena_host,(uintptr_t)defense_delta) && defense_delta[0]==45.f);
    practice=1;
    memcpy((void *)(arena_host+0x670),(float[]){215.f,0.f,0.f},sizeof dash_from);
    assert(mp_pc_defense_delta(arena_host,(uintptr_t)defense_delta) && defense_delta[0]==5.f);
    memcpy((void *)(arena_host+0x670),(float[]){220.f,0.f,0.f},sizeof dash_from);
    assert(!mp_pc_defense_delta(arena_host,(uintptr_t)defense_delta));
    assert(mp_stock_pad_filter(0x2000,1)==0); /* A held Circle is still consumed. */
    assert(mp_stock_pad_filter(0,1)==0);
    assert(mp_stock_pad_filter(0x2000,1)==0x2000);
    assert(mp_stock_pad_filter(0,1)==0);
    assert(mp_stock_pad_filter(0x2100,1)==0);
    assert(mp_stock_pad_filter(0,0)==0); /* The menu observed the release. */
    assert(mp_stock_pad_filter(0x2000,1)==0x2000);
    assert(!mp_stock_dash_begin(arena_host,practice_cpu,0));
    memcpy((void *)(arena_host+0x670),dash_from,sizeof dash_from);
    memcpy((void *)(practice_cpu+0x670),(float[]){100.f,0.f,0.f},sizeof dash_to);
    mp_reset_host_defense();
    puts("Windows stock Practice Guard and Reversal fixture passed movement, contact and expiry checks.");
    puts("Stock Windows Light Dash consumed the chord, stopped at range, and passed a fresh Attack through.");
    assert(mp_guest_guard(1));
    assert(mp_pc_hit(arena_host,(u64)status,0,12,0)==0 && mp_life[1]==360);
    mp_guest_guard_tick();
    assert(mp_guest_reversal(1)==12);
    assert(mp_pc_hit(arena_host,(u64)status,0,12,0)==0 && mp_life[1]==360);
    for(int frame=0;frame<12;frame++) mp_guest_guard_tick();
    assert(mp_pc_hit(arena_host,(u64)status,0,12,0)==12 && mp_life[1]==348);
    /* Larxene's attacking copies use the same battle object entry as the boss. */
    unsigned char boss_copy[0x920]={0},boss_entry[96]={0};
    mp_slot=(uintptr_t)boss_entry;
    mp.level=2; mp.cpu=12;
    mp_life[0]=5;
    wr32((uintptr_t)sheets[0],5);
    assert(mp_pc_hit((uintptr_t)boss_copy,(uintptr_t)sheets[0],0,7,0)==0 && mp_life[0]==5);
    assert(mp_pc_hit((uintptr_t)boss_copy,(u64)status,0,7,0)==0 && mp_life[1]==348);
    assert(mp_pc_hit((uintptr_t)boss_copy,(uintptr_t)&blade_type,0,7,0)==7);
    wr64((uintptr_t)boss_copy+0x918,mp_slot);
    assert(mp_pc_hit((uintptr_t)boss_copy,(uintptr_t)sheets[0],0,7,0)==4 && mp_life[0]==0);
    mp_pc_round(1002);
    assert(mp_outcome==3 && mp_wins[1]==1);
    mp_outcome=mp.level=mp.cpu=0; mp_slot=0; mp_life[0]=PRACTICE_HP;
    arena_host=arena_partner=practice_cpu=0;
    mp_life[1]=0;
    mp_pc_round(1000+24*60*60*1000ULL);
    assert(mp_life[1]==360 && !mp_outcome);
    mp_until=0;
    mp_pc_round(1000);
    assert(!practice_dummy_released());
    float origin[3]={0}, target[3]={312,0,416}, dx=0,dz=0;
    for(unsigned motion=201; motion<=206; motion++){
        assert(guest_motion_locked(motion,1));
        assert(!guest_motion_locked(motion,0));
    }
    assert(guest_motion_locked(12,0) && !guest_motion_locked(2,1));
    assert(guest_dash_step(origin,target,1,GUEST_DASH_STEP,&dx,&dz) && fabsf(dx-27)<0.001f && fabsf(dz-36)<0.001f);
    for(int frame=0;frame<GUEST_DASH_FRAMES && guest_dash_step(origin,target,0,GUEST_DASH_STEP,&dx,&dz);frame++){
        origin[0]+=dx; origin[2]+=dz;
    }
    assert(fabsf(hypotf(target[0]-origin[0],target[2]-origin[2])-110)<0.001f);
    assert(!guest_dash_step(origin,target,1,GUEST_DASH_STEP,&dx,&dz));
    target[1]=111;
    assert(!guest_dash_step((float[3]){0},target,1,GUEST_DASH_STEP,&dx,&dz));
    target[1]=0; target[2]=1201;
    assert(!guest_dash_step((float[3]){0},target,1,GUEST_DASH_STEP,&dx,&dz));
    assert(practice_action(0x0200,'.',0)=='.' && practice_action(0x2200,'.',0)=='F');
    assert(practice_action(0x4100,'W',255)=='W' && practice_action(0x2100,'.',0)=='.');
    assert(practice_action(0x4000,'W',0)=='E' && practice_action(0x4000,'W',255)=='V');
    assert(practice_action(0x8000,'.',255)=='L');
    assert(practice_action(0x2000,'.',0)=='F' && practice_action(0x1000,'.',0)=='J');
    unsigned blocked=0;
    assert(practice_reset_buttons(0x2180,1,&blocked)==0x80);
    assert(practice_reset_buttons(0x3000,0,&blocked)==0x1000);
    assert(practice_reset_buttons(0,0,&blocked)==0);
    assert(practice_reset_buttons(0x2000,0,&blocked)==0x2000);
    unsigned reset_held=0;
    assert(!practice_reset_pressed(0x80,0,&reset_held)); /* R3 in the background. */
    assert(!practice_reset_pressed(0x80,1,&reset_held)); /* Refocus while R3 is held. */
    assert(!practice_reset_pressed(0,1,&reset_held));
    assert(practice_reset_pressed(0x80,1,&reset_held));
    assert(!practice_reset_pressed(0x80,1,&reset_held));
    assert(!practice_reset_pressed(0,0,&reset_held)); /* Focus lost before keyboard sample. */
    assert(!practice_reset_pressed(0x80,1,&reset_held)); /* R held on the first focused sample. */
    assert(!practice_reset_pressed(0,1,&reset_held));
    assert(practice_reset_pressed(0x80,1,&reset_held));
    mp.level=1;
    mp.practice_time=1;
    mp_until=0;
    mp_pc_round(1000);
    assert(mp_until==31000);
    mp_round_clock(11000,0);
    mp_round_clock(61000,0);
    mp_round_clock(61000,1);
    assert(!mp_outcome && mp_until==81000);
    mp_round_clock(80999,1);
    assert(!mp_outcome);
    mp_round_clock(81000,1);
    assert(mp_outcome==4);
    mp.level=mp.practice_time=mp_outcome=0;
    pc_arena=practice=mp_round=mp_seen_field=0;
    mp_until=0;

    orig_title=stub; orig_build=native_build; orig_open=native_open;
    original_rows=2;
    ready=title_count=5; title_cursor=4; mapped=4;
    mp.coop=1;
    title(0,0,0,0);
    assert(page==MULTIPLAYER && mp.screen==MP_VERSUS && !mp.coop);
    mp_outcome=3; mp_life[0]=0; mp_life[1]=17;
    unsigned char result_text[70];
    for(int seat=0;seat<2;seat++){
        mp_joined=seat;
        guest_round_hp=seat;
        draw_page();
        menu_encode(result_text,"Guest wins  0 - 17");
        assert(!strcmp((char *)rows[0]+2,(char *)result_text));
    }
    guest_round_hp=0;
    draw_page();
    menu_encode(result_text,"Guest wins");
    assert(!strcmp((char *)rows[0]+2,(char *)result_text));
    test_versus_series_menu();
    draw_page();
    assert(cursor_group(0,0,0,0)==0 && mp_count()==4);
    assert(select_row(-2)==-2);
    assert(select_row(0)==-1 && mp.screen==MP_PRACTICE);
    assert(mp.level==2);
    char arena_name[64];
    for(int i=0;i<3;i++) select_row(2);
    mp_label(2,arena_name,sizeof arena_name);
    assert(!strcmp(arena_name,"Arena  Station Plaza") && mp_places[mp.arena]==0x0802);
    select_row(2);
    assert(mp.arena==0);
    kairi_installed=1; mp.fighter=2;
    select_row(0); assert(mp.fighter==MP_KAIRI && mp.cpu==0);
    select_row(0); assert(mp.fighter==3);
    assert(mp_browse_fighter(0,-1) && mp.fighter==MP_KAIRI);
    assert(mp_browse_fighter(0,-1) && mp.fighter==2);
    assert(mp_browse_fighter(1,-1) && mp.cpu==mp_order[MP_FIGHTERS-1]);
    assert(mp_browse_fighter(1,1) && mp.cpu==0);
    assert(!mp_browse_fighter(3,-1) && mp.screen==MP_PRACTICE);
    mp_sora_ready=1;
    mp.fighter=2;
    assert(mp_browse_fighter(0,1) && mp.fighter==MP_KAIRI);
    assert(mp_browse_fighter(0,1) && mp.fighter==MP_SORA);
    mp_label(0,arena_name,sizeof arena_name);
    assert(!strcmp(arena_name,"Player  Sora"));
    assert(mp_browse_fighter(0,1) && mp.fighter==3);
    mp.cpu=2;
    assert(mp_browse_fighter(1,1) && mp.cpu==MP_SORA);
    mp_label(1,arena_name,sizeof arena_name);
    assert(!strcmp(arena_name,"CPU  Sora"));
    assert(mp_browse_fighter(1,1) && mp.cpu==3);
    assert(mp_browse_fighter(1,-1) && mp.cpu==MP_SORA);
    mp_kairi_companion_ready=1;
    assert(mp_browse_fighter(1,-1) && mp.cpu==MP_KAIRI);
    mp_label(1,arena_name,sizeof arena_name);
    assert(!strcmp(arena_name,"CPU  Kairi"));
    mp_kairi_companion_ready=0;
    assert(mp_browse_fighter(1,-1) && mp.cpu==0);
    unsigned char sora_row[96]={0};
    mp_player_bank((uintptr_t)sora_row,MP_SORA,0);
    assert(!strcmp((char *)sora_row+8,"AR_SORA") && !strcmp((char *)sora_row+40,"AR_SORA.mset"));
    mp_sora_ready=0;
    mp.fighter=MP_RIKU; mp.cpu=0;
    select_row(3);assert(mp.screen==MP_APPEARANCE && mp_count()==2);
    for(int i=0;i<4;i++){select_row(0);assert(mp.riku_look[0]==(i+1)%4);}
    select_row(1);assert(mp.screen==MP_OPTIONS && mp_back() && mp.screen==MP_APPEARANCE && mp_back());
    mp.cpu=MP_RIKU;mp.fighter=0;
    select_row(3);select_row(0);mp_label(0,arena_name,sizeof arena_name);
    assert(!strcmp(arena_name,"CPU  KH3") && mp.riku_look[0]==0 && mp_back());
    mp.fighter=MP_RIKU;
    select_row(3);assert(mp_count()==3);
    select_row(0);select_row(1);mp_label(1,arena_name,sizeof arena_name);
    assert(!strcmp(arena_name,"CPU  KH2") && mp.riku_look[0]==1 && mp.riku_look[1]==2);
    select_row(2);assert(mp.screen==MP_OPTIONS && mp_back() && mp_back());
    mp.fighter=mp.cpu=0; kairi_installed=0;
    for(int i=0;i<MP_FIGHTERS;i++){
        assert(mp.fighter==mp_order[i] && mp.cpu==mp_order[i]);
        select_row(0);select_row(1);
    }
    select_row(3);assert(mp.screen==MP_OPTIONS);
    select_row(0);select_row(1);assert(mp.level==3 && mp.unlimited==1);
    assert(mp_select(3)==MP_CONNECT);
    assert(mp_back() && mp_back() && mp.screen==MP_VERSUS);
    assert(select_row(1)==-1 && mp.screen==MP_PRACTICE && !mp.level);
    select_row(3);
    char gap[64];
    mp_label(2,gap,sizeof gap);
    assert(!strcmp(gap,"Start gap  Close"));
    select_row(2);
    mp_label(2,gap,sizeof gap);
    assert(!strcmp(gap,"Start gap  Dash Range"));
    float positions[2][3]={{10.f,4.f,20.f},{13.f,9.f,24.f}};
    assert(practice_cpu_aerial(3,130,-140,0,45));
    assert(!practice_cpu_aerial(3,131,-140,0,45));
    assert(!practice_cpu_aerial(3,130,-141,0,45));
    assert(!practice_cpu_aerial(3,130,-90,0,45));
    assert(!practice_cpu_aerial(3,130,120,0,45));
    assert(!practice_cpu_aerial(3,130,-120,0,44));
    assert(!practice_cpu_aerial(2,130,-120,0,45));
    assert(practice_cpu_input(0,100,0,0,500,1)=='.');
    assert(practice_cpu_input(2,150,0,0,72,1)=='F');
    assert(practice_cpu_input(2,150,0,0,71,1)=='.');
    assert(practice_cpu_input(1,100,0,100,119,1)=='.');
    assert(practice_cpu_input(1,100,0,100,120,1)=='F');
    assert(practice_cpu_input(3,0,110,165,45,1)=='F');
    assert(practice_cpu_input(3,0,111,165,80,1)=='.');
    assert(practice_cpu_input(2,-130,0,120,100,1)=='A');
    assert(practice_cpu_input(2,0,0,166,100,1)=='W');
    assert(practice_cpu_input(3,NAN,0,0,99,1)=='.');
    assert(practice_cpu_input(3,0,0,520,45,1)=='H');
    assert(practice_cpu_input(2,0,0,520,72,1)=='W');
    assert(practice_cpu_input(3,-240,110,0,45,1)=='H');
    assert(practice_cpu_input(3,-240,111,0,45,1)=='A');
    assert(practice_cpu_input(3,0,0,520,45,0)=='W');
    assert(practice_cpu_input(3,0,0,1201,45,1)=='W');
    typeof(mp) previous=mp;
    mp.level=3;
    mp.cpu=0;
    mp_select(0); mp_label(0,gap,sizeof gap);
    assert(!strcmp(gap,"CPU  Expert"));
    assert(practice_cpu_input(mp.level,165,0,0,71,1)=='.');
    assert(practice_cpu_input(mp.level,165,0,0,72,1)=='F');
    mp_select(0); mp_label(0,gap,sizeof gap);
    assert(!strcmp(gap,"CPU  Master"));
    assert(practice_cpu_input(mp.level,135,0,0,51,1)=='.');
    assert(practice_cpu_input(mp.level,135,0,0,52,1)=='F');
    assert(practice_cpu_input(mp.level,136,0,0,52,1)=='D');
    mp_select(0); mp_label(0,gap,sizeof gap);
    assert(!strcmp(gap,"CPU  Combo Dummy"));
    mp.level=3;
    mp.cpu=3;
    mp_select(0);
    assert(!mp.level);
    mp=previous;
    practice_set_gap(positions,150.f);
    assert(positions[1][0]==100.f && positions[1][2]==140.f && positions[1][1]==9.f);
    practice_set_gap(positions,520.f);
    assert(fabsf(positions[1][0]-322.f)<0.001f && fabsf(positions[1][2]-436.f)<0.001f);
    assert(mp_back() && mp_back() && mp.screen==MP_VERSUS);
    select_row(1);
    for(int i=0;i<3;i++) select_row(2);
    assert(mp.arena==3 && mp_back());
    mp.fighter=MP_RIKU;
    assert(select_row(2)==-1 && mp.screen==MP_SETUP && mp.fighter==0 && mp.arena==STATION_PLAZA);
    select_row(0); select_row(1);
    assert(mp_back() && mp.fighter==MP_RIKU && mp.arena==3);
    select_row(2); select_row(0); select_row(1);
    mp_cleanup();
    assert(mp.fighter==MP_RIKU && mp.arena==3);
    mp.screen=MP_VERSUS;
    assert(select_row(2)==-1 && mp.screen==MP_SETUP && mp.arena==STATION_PLAZA);
    select_row(2);select_row(0);select_row(1);select_row(2);
    unsigned char random[8]={0};
    mp_invite(random);
    assert(mp_decode() && mp.rounds==1 && mp.time==0 && mp.hp==0);
    for(unsigned code=0;code<648;code++){
        snprintf(mp.code+13,4,"%03x",code);
        assert(mp_decode());
        unsigned decoded=((mp.fighter*3+mp.arena)*3+mp.rounds);
        if(code<486){
            assert(mp.hp<3);
            decoded=(decoded*3+mp.hp)*6+mp.time*2+mp.coop;
        }else{
            assert(mp.hp==3);
            decoded=486+decoded*6+mp.time*2+mp.coop;
        }
        assert(decoded==code);
        mp_invite(random);
        assert(strtoul(mp.code+13,NULL,16)==code);
    }
    strcpy(mp.code+13,"288");assert(!mp_decode());
    strcpy(mp.code+13,"fff");assert(!mp_decode());
    for(unsigned code=KAIRI_INVITES;code<KAIRI_INVITES+FIGHTER_RULES;code++){
        snprintf(mp.code+13,4,"%03x",code);
        assert(mp_decode() && mp.fighter==MP_KAIRI && !mp.coop && mp.arena<LEGACY_NETWORK_ARENAS);
        mp_invite(random);
        assert(strtoul(mp.code+13,NULL,16)==code);
    }
    snprintf(mp.code+13,4,"%03x",KAIRI_INVITES+FIGHTER_RULES);
    assert(!mp_decode());
    for(int look=0;look<4;look++)
        for(int arena=0;arena<LEGACY_NETWORK_ARENAS;arena++)
            for(int rounds=0;rounds<3;rounds++)
                for(int hp=0;hp<NETWORK_HP_LIMITS;hp++)
                    for(int time=0;time<3;time++){
                        mp=(typeof(mp)){.fighter=MP_RIKU,.arena=arena,.rounds=rounds,
                            .hp=hp,.time=time,.riku_look={look,2}};
                        mp_invite(random);
                        unsigned rules=((arena*3+rounds)*NETWORK_HP_LIMITS+hp)*3+time;
                        assert(strtoul(mp.code+13,NULL,16)==0xc00+look*FIGHTER_RULES+rules);
                        mp.fighter=0;mp.riku_look[0]=mp.arena=mp.rounds=mp.hp=mp.time=-1;
                        assert(mp_decode() && mp.fighter==MP_RIKU && !mp.coop);
                        assert(mp.riku_look[0]==look && mp.riku_look[1]==2);
                        assert(mp.arena==arena && mp.rounds==rounds && mp.hp==hp && mp.time==time);
                    }
    strcpy(mp.code+13,"bff");assert(!mp_decode());
    strcpy(mp.code+13,"db0");assert(!mp_decode());
    for(unsigned rules=0;rules<FIGHTER_RULES;rules++){
        snprintf(mp.code+13,4,"%03x",0xb80+rules);
        assert(mp_decode() && mp.fighter==MP_LARXENE && !mp.coop);
        mp_invite(random);
        assert(strtoul(mp.code+13,NULL,16)==0xb80+rules);
    }
    strcpy(mp.code+13,"b7f");assert(!mp_decode());
    strcpy(mp.code+13,"bec");assert(!mp_decode());
    for(unsigned rules=0;rules<FIGHTER_RULES;rules++){
        snprintf(mp.code+13,4,"%03x",0xb00+rules);
        assert(mp_decode() && mp.fighter==MP_SORA && !mp.coop);
        mp_invite(random);
        assert(strtoul(mp.code+13,NULL,16)==0xb00+rules);
    }
    strcpy(mp.code+13,"aff");assert(!mp_decode());
    strcpy(mp.code+13,"b6c");assert(!mp_decode());
    mp=(typeof(mp)){.screen=MP_RULES,.hp=2};
    for(int limit=200;limit<=240;limit+=40){
        mp_select(1);
        char label[32],expected[32];
        mp_label(1,label,sizeof label);
        snprintf(expected,sizeof expected,"HP  %d",limit);
        assert(!strcmp(label,expected));
        int hp=mp.hp;
        const int picks[]={0,1,2,MP_KAIRI,MP_LARXENE,MP_SORA,MP_RIKU};
        for(unsigned pick=0;pick<sizeof picks/sizeof *picks;pick++)
            for(int look=0;look<(picks[pick]==MP_RIKU?RIKU_LOOKS:1);look++)
                for(int arena=0;arena<LEGACY_NETWORK_ARENAS;arena++)
                    for(int rounds=0;rounds<3;rounds++)
                        for(int time=0;time<3;time++){
                            mp=(typeof(mp)){.fighter=picks[pick],.arena=arena,.rounds=rounds,
                                .hp=hp,.time=time,.riku_look={look,2}};
                            mp_invite(random);
                            assert(!strcmp(mp.code+12,"fffd"));
                            mp.coop=1;mp.fighter=mp.arena=mp.rounds=mp.hp=mp.time=mp.riku_look[0]=-1;
                            assert(mp_decode() && !mp.coop && mp.fighter==picks[pick]);
                            assert(mp.arena==arena && mp.rounds==rounds && mp.hp==hp && mp.time==time);
                            if(picks[pick]==MP_RIKU) assert(mp.riku_look[0]==look && mp.riku_look[1]==2);
                        }
        mp.screen=MP_RULES;
    }
    mp_select(1);
    assert(mp.hp==LONG_DUEL_HP_INDEX);
    strcpy(mp.code+9,"ffffffd");
    assert(!mp_decode());
    snprintf(mp.code+9,8,"%03xfffd",MP_RIKU*EXTENDED_HP_RULES);
    assert(!mp_decode());
    mp=(typeof(mp)){.screen=MP_RULES};
    char critical_label[64];
    mp_select(3);
    mp_label(0,critical_label,sizeof critical_label);
    assert(!strcmp(critical_label,"Critical + Once More  Off"));
    mp_select(0);
    mp_label(0,critical_label,sizeof critical_label);
    assert(!strcmp(critical_label,"Critical + Once More  On"));
    mp_select(1);
    assert(mp.screen==MP_SETUP);
    const int critical_picks[]={0,1,2,MP_KAIRI,MP_LARXENE,MP_SORA,MP_RIKU};
    for(int hp=0;hp<HP_PRESETS;hp++)
        for(unsigned pick=0;pick<sizeof critical_picks/sizeof *critical_picks;pick++){
            int fighter=critical_picks[pick];
            for(int look=0;look<(fighter==MP_RIKU?RIKU_LOOKS:1);look++){
                mp=(typeof(mp)){.fighter=fighter,.riku_look={look,2},
                    .arena=2,.rounds=1,.hp=hp,.time=2,.critical=1};
                mp_invite(random);
                assert(!strcmp(mp.code+12,"fffc"));
                mp.coop=1;mp.critical=mp.fighter=mp.arena=mp.rounds=mp.hp=mp.time=mp.riku_look[0]=-1;
                assert(mp_decode() && mp.critical==1 && !mp.coop && mp.fighter==fighter);
                assert(mp.arena==2 && mp.rounds==1 && mp.hp==hp && mp.time==2 && mp_max_hp()==mp_hp[hp]/2);
                if(fighter==MP_RIKU) assert(mp.riku_look[0]==look && mp.riku_look[1]==2);
            }
        }
    strcpy(mp.code+8,"fffffffc");
    assert(!mp_decode());
    strcpy(mp.code+13,"000");
    assert(mp_decode() && !mp.critical);
    mp=(typeof(mp)){.screen=MP_SETUP,.fighter=2};
    mp_kairi_ready=1;
    mp_kairi_companion_ready=0;
    assert(mp_browse_fighter(0,1) && mp.fighter==0);
    mp_partner=-1;
    mp_pc_lobby(KAIRI_PICK);
    assert(mp_partner==-1);
    mp_kairi_companion_ready=1;
    assert(mp_browse_fighter(0,-1) && mp.fighter==MP_KAIRI);
    mp_local=MP_KAIRI;
    assert(mp_pc_pick()==KAIRI_PICK);
    mp_pc_lobby(KAIRI_PICK);
    assert(mp_partner==MP_KAIRI);
    mp_pc_lobby('2');
    assert(mp_partner==MP_KAIRI);
    {
        int previous_session=pc_session,previous_arena=pc_arena,previous_joined=mp_joined,previous_room=mp_room;
        pc_session=pc_arena=mp_joined=1;
        mp_room=0;
        assert(!mp_pc_snapshot(16+2,0,0,0) && !mp_room);
        assert(!mp_pc_snapshot(16+MP_KAIRI,0,0,0) && mp_room==mp_places[mp.arena]);
        pc_session=previous_session; pc_arena=previous_arena; mp_joined=previous_joined; mp_room=previous_room;
    }
    {
        int previous_session=pc_session,previous_arena=pc_arena,previous_joined=mp_joined,previous_room=mp_room;
        pc_session=pc_arena=mp_joined=1;
        mp_local=MP_RIKU;
        for(int look=0;look<RIKU_LOOKS;look++){
            mp.riku_look[1]=look;
            mp_room=0;
            assert(mp_pc_pick()=='r'+look);
            assert(!mp_pc_snapshot(16+MP_RIKU,0,0,0) && !mp_room);
            assert(!mp_pc_snapshot(64+(look+1)%RIKU_LOOKS,0,0,0) && !mp_room);
            assert(!mp_pc_snapshot(64+look,0,0,0) && mp_room==mp_places[mp.arena]);
        }
        pc_session=previous_session; pc_arena=previous_arena; mp_joined=previous_joined; mp_room=previous_room;
    }
    for(int look=0;look<RIKU_LOOKS;look++){
        mp_partner=-1;
        mp_riku_ready=0;
        mp_pc_lobby('r'+look);
        assert(mp_partner==-1 && !mp_pc_lobby_state());
        mp_riku_ready=1u<<look;
        mp_pc_lobby('r'+RIKU_LOOKS);
        assert(mp_partner==-1);
        mp_pc_lobby('r'+look);
        assert(mp_partner==MP_RIKU && mp.riku_look[1]==look && mp_pc_lobby_state()==64+look);
        mp_pc_lobby('r'+(look+1)%RIKU_LOOKS);
        assert(mp.riku_look[1]==look);
    }
    mp_riku_ready=(1u<<0)|(1u<<2);
    mp=(typeof(mp)){.screen=MP_VERSUS,.fighter=MP_RIKU,.riku_look={1,3}};
    mp_select(2);
    assert(mp.screen==MP_SETUP && mp.fighter==MP_RIKU);
    mp_select(3);
    assert(mp_count()==2);
    char riku_label[32];
    mp_label(0,riku_label,sizeof riku_label);
    assert(!strcmp(riku_label,"Player  Hooded"));
    mp_select(0);
    mp_label(0,riku_label,sizeof riku_label);
    assert(!strcmp(riku_label,"Player  KH2"));
    mp_select(1);
    assert(mp.screen==MP_ROLE && mp_back());
    assert(mp_back() && mp.screen==MP_SETUP && mp_back());
    assert(mp.fighter==MP_RIKU && mp.riku_look[0]==1 && mp.riku_look[1]==3);
    mp_riku_ready=0;
    {
        struct mp_settings saved=mp;
        mp_riku_shared_profile=1;
        mp_riku_practice_ready[0]=(1u<<0)|(1u<<2);
        mp_riku_practice_ready[1]=1u<<3;
        mp=(typeof(mp)){.screen=MP_PRACTICE,.fighter=MP_RIKU,.cpu=MP_RIKU,.riku_look={1,0}};
        mp_select(3);
        assert(mp.screen==MP_APPEARANCE && mp.riku_look[0]==0 && mp.riku_look[1]==3);
        mp_select(0);
        assert(mp.riku_look[0]==2 && mp.riku_look[1]==3);
        mp_select(1);
        assert(mp.riku_look[0]==2 && mp.riku_look[1]==3);
        mp_select(0);
        assert(mp.riku_look[0]==0);
        assert(mp_riku_practice_models_ready());
        mp_riku_practice_ready[1]=0;
        mp_label(1,riku_label,sizeof riku_label);
        assert(!strcmp(riku_label,"CPU  Data missing"));
        mp_select(2);
        assert(mp.screen==MP_OPTIONS && !mp_riku_practice_models_ready());
        mp.cpu=0;
        assert(mp_riku_practice_models_ready());
        mp_riku_practice_ready[1]=1u<<3;
        mp=(typeof(mp)){.screen=MP_PRACTICE,.cpu=MP_RIKU};
        mp_select(3);
        mp_label(0,riku_label,sizeof riku_label);
        assert(mp.screen==MP_APPEARANCE && !strcmp(riku_label,"CPU  Dark"));
        mp_riku_shared_profile=0;
        mp_riku_practice_ready[0]=mp_riku_practice_ready[1]=0;
        mp=saved;
    }
    mp_partner=-1;
    mp_local=MP_LARXENE;
    mp=(typeof(mp)){.screen=MP_SETUP,.fighter=2};
    mp_larxene_ready=0;
    mp_pc_lobby('l');
    assert(mp_partner==-1);
    mp_larxene_ready=1;
    mp.coop=1;
    mp_pc_lobby('l');
    assert(mp_partner==-1);
    mp.coop=0;
    mp_pc_lobby('l');
    assert(mp_partner==MP_LARXENE && mp_pc_pick()=='l' && mp_pc_lobby_state()==16+MP_LARXENE);
    assert(mp_browse_fighter(0,1) && mp_browse_fighter(0,1) && mp.fighter==MP_LARXENE);
    for(int side=0;side<2;side++){
        unsigned char row[96]={0};
        mp_boss_bank((uintptr_t)row,MP_LARXENE,side);
        assert(!strcmp((char *)row+8,side?"AG_B_EX400":"AR_B_EX400"));
        assert(!strcmp((char *)row+40,"AR_B_EX400.mset"));
    }
    mp_larxene_ready=0;
    mp=(typeof(mp)){.screen=MP_VERSUS,.fighter=MP_SORA};
    mp_partner=-1;
    mp_local=MP_SORA;
    mp_pc_lobby(SORA_PICK);
    assert(mp_partner==-1 && !mp_load_network_fighter(0,MP_SORA,0));
    mp_sora_ready=1;
    assert(mp_select(2)==MP_STAY && mp.screen==MP_SETUP && mp.fighter==MP_SORA);
    assert(mp_browse_fighter(0,1) && mp.fighter==0);
    mp.coop=1;
    mp_pc_lobby(SORA_PICK);
    assert(mp_partner==-1);
    mp.coop=0;
    assert(mp_browse_fighter(0,-1) && mp.fighter==MP_SORA);
    mp_pc_lobby(SORA_PICK);
    assert(mp_partner==MP_SORA && mp_pc_pick()==SORA_PICK && mp_pc_lobby_state()==16+MP_SORA);
    {
        int previous_session=pc_session,previous_arena=pc_arena,previous_joined=mp_joined,previous_room=mp_room;
        pc_session=pc_arena=mp_joined=1;
        mp_room=0;
        assert(mp_pc_sora_guest());
        assert(!mp_pc_snapshot(16+2,0,0,0) && !mp_room);
        assert(!mp_pc_snapshot(16+MP_SORA,0,0,0) && mp_room==mp_places[mp.arena]);
        pc_session=previous_session; pc_arena=previous_arena; mp_joined=previous_joined; mp_room=previous_room;
    }
    unsigned char guest_sora[96]={1,2,3,4,1,0,0,6}, stock_sora[96]={0};
    stock_sora[7]=1;
    mp_sora_guest_bank((uintptr_t)guest_sora,(uintptr_t)stock_sora);
    assert(guest_sora[4]==1 && guest_sora[7]==1 && !strcmp((char *)guest_sora+8,"AR_SORA") &&
           !strcmp((char *)guest_sora+40,"AR_SORA.mset"));
    mp_sora_ready=0;
    unsigned char kairi_row[96]={0};
    mp_kairi_guest_bank((uintptr_t)kairi_row);
    assert(!strcmp((char *)kairi_row+8,"MP_KAIRI_RTN"));
    assert(!strcmp((char *)kairi_row+40,"MP_KAIRI_RTN.mset"));
    for(int look=0;look<RIKU_LOOKS;look++){
        unsigned char host_row[96]={0},guest_row[96]={0};
        mp.riku_look[0]=mp.riku_look[1]=look;
        mp_riku_bank((uintptr_t)host_row,0);
        mp_riku_bank((uintptr_t)guest_row,1);
        assert(!strcmp((char *)host_row+8,riku_looks[look].body[0]));
        assert(!strcmp((char *)guest_row+8,riku_looks[look].body[1]));
        assert(!strcmp((char *)host_row+40,"AR_RIKU_KIT.mset"));
        assert(!strcmp((char *)guest_row+40,"AR_RIKU_KIT.mset"));
    }
    mp_partner=-1;
    mp_local=mp_kairi_ready=mp_kairi_companion_ready=0;
    mp=(typeof(mp)){0};
    puts("Arena title opens Practice, Combo Dummy and Network Versus directly; rules and invite encoding passed");
    ready=title_count=4;
    new_layout=1;
    title_cursor=2; title(0,0,0,0); assert(page==MULTIPLAYER);
    title_cursor=3; title(0,0,0,0); assert(page==CHEATS && extras);
    assert(switch_extras_tab(1) && page==GUIDE);
    assert(switch_extras_tab(1) && page==HOME && rd16(active+4)==2);
    select_row(0); assert(page==CONTROLLER);
    return_to_parent(); assert(page==HOME);
    assert(switch_extras_tab(0) && page==GUIDE);
    mapped=0; buttons=0x100; title(0,0,0,0); assert(page==GUIDE && extras);
    puts("Extras layout: Multiplayer, Cheats, Guide, Settings, controller settings and direct Guide passed");
    buttons=0; title(0,0,0,0);
    new_layout=0;
    title_rows(0,0,0,0);
    assert(theater==1);
    mapped=4;
    title_cursor=2; title(0,0,0,0);
    assert(page==CHEATS && direct_cheats && menu_selection(0)==-2 && menu_selection(-2)==0);
    assert(last_sound==8 && strstr(hint(),"Cancel selects, Confirm goes back"));
    title_cursor=3; title(0,0,0,0);
    assert(page==GUIDE && direct_guide && menu_selection(1)==-2 && menu_selection(-2)==0);
    select_row(menu_selection(-2));
    assert(last_sound==2 && reader.depth==1 && menu_selection(-1)==-1);
    select_row(menu_selection(0));
    assert(last_sound==3 && !reader.depth && select_row(menu_selection(0))==-2);
    enter(MULTIPLIERS,0);
    assert(!strcmp(hint(),"Cancel selects, Confirm goes back"));
    assert(menu_selection(2)==-2 && menu_selection(-2)==0);
    enter(HOME,0);
    assert(menu_selection(2)==2 && menu_selection(-2)==-2);
    assert(strstr(hint(),"Confirm to select"));
    puts("RC4 CHEATS/GUIDE routes, swapped save-list actions/hints, title/select/back sound IDs 8/2/3 and stock Home actions passed");
    mapped=0;
}
static void roxas_menu_path(void) {
    active = active_list = (u64)menu;
    wr64(active + 0x28, (u64)slots);
    orig_build = native_build;
    orig_open = native_open;
    int prior_hd_install = hd_installed;
    hd_installed = 1;
    unsigned char expected[32];
    menu_encode(expected, "Roxas costume");
    for (int native_rows = 2; native_rows <= 3; ++native_rows) {
        original_rows = native_rows;
        assert(open_menu(1, 0, 0, 0) == 7 && page == STOCK && !standalone);
        assert(built_rows == 4 - native_rows && select_row(native_rows - 1) == native_rows - 1);
        u64 costume_widget = (u64)widgets[native_rows] + 0x1f8;
        assert(!strcmp((char *)rd64(costume_widget), (char *)expected));
        assert(select_row(native_rows) == -1 && page == ROXAS_COSTUME && rd16(active + 4) == 3);
        appearance = 0;
        requested = -1;
        point = 0;
        feedback = NULL;
        assert(select_row(1) == -1 && requested == -1 && appearance == 0 &&
               feedback && !strcmp(feedback, "Left save point"));
        point = 1;
        assert(select_row(1) == -1 && requested == 4 && appearance == 4);
        assert(select_row(-2) == -1 && page == STOCK && rd64(costume_widget) == saved[native_rows]);
    }
    opening = 1;
    assert(open_menu(1, 0, 0, 0) == 7 && standalone && page == HOME);
    assert(select_row(0) == -1 && page == ROXAS_COSTUME);
    point = 0;
    requested = -1;
    appearance = 0;
    assert(select_row(1) == -1 && requested == 4 && appearance == 4);
    assert(select_row(0) == -1 && requested == 0 && appearance == 0);
    assert(select_row(2) == -1 && page == HOME);
    assert(select_row(1) == -1 && page == CHEATS);
    int initial_drive = rmc_int("cheats", "cheat_infinite_drive");
    fail_write = 1;
    assert(select_row(2) == -1 && feedback && rmc_int("cheats", "cheat_infinite_drive") == initial_drive);
    fail_write = 0;
    assert(select_row(2) == -1 && !feedback && rmc_int("cheats", "cheat_infinite_drive") == !initial_drive);
    rmc_config_publish("cheats", "cheat_infinite_drive", initial_drive);
    hd_installed = prior_hd_install;
    puts("Roxas costume and return paths passed with both save-menu layouts and in standalone Settings");
}
static void menu_path(void) {
    active = (u64)menu;
    wr64(active + 0x28, (u64)slots);
    orig_title = stub;
    orig_build = native_build;
    orig_open = native_open;
    /* R3 alone cycles the title screen once per press (held: no repeat); without the Axel pack XION <-> ROXAS */
    buttons=0x80;
    title(0,0,0,0);title(0,0,0,0);
    assert(rmc_int("display","title_screen")==1);
    buttons=0; title(0,0,0,0);buttons=0x80; title(0,0,0,0);
    assert(rmc_int("display","title_screen")==0);
    buttons=0x80|0x1000; title(0,0,0,0);              /* R3 with another button: nothing */
    assert(rmc_int("display","title_screen")==0);
    buttons=0; title(0,0,0,0); f7=1; title(0,0,0,0); f7=0; title(0,0,0,0);   /* F7 does the same */
    assert(rmc_int("display","title_screen")==1);
    rmc_config_publish("display","title_screen",0);
    buttons=0; stores=0;
    keys = 1;
    original_rows = 2;
    title(0, 0, 0, 0);
    assert(standalone && from_title && page == HOME && built_rows == 2);
    assert(rd16(active+4)==3);
    select_row(0);
    assert(page==CHEATS);
    assert(requested == -1);
    assert(open_menu(1, 0, 0, 0) == 7 && !standalone && !from_title && page == STOCK && stock_rows == 2);
    assert(select_row(3) == -1 && page == HOME);
    point = 0;
    original_rows = 3;
    assert(open_menu(1, 0, 0, 0) == 7 && page == STOCK && built_rows == 1);
    assert(select_row(0) == 0 && select_row(3) == -1 && page == CHARACTER);
    point=0;
    select_row(1);
    assert(requested == -1);
    point = 1;
    mode = 2;
    select_row(1);
    assert(requested == 1);
    requested=-1;
    mode = 0;
    select_row(2);
    assert(requested == -1);
    select_row(1);
    assert(requested == 1);
    select_row(-2);
    assert(page == STOCK && rd64((u64)widgets[2] + 0x1f8) == saved[2]);
    standalone = 1;
    point = 0;
    enter(HOME, 0);
    select_row(0);select_row(0);assert(requested==0 && appearance==0);select_row(-2);
    select_row(1);
    assert(page == CHEATS);
    select_row(2);
    assert(rmc_int("cheats","cheat_infinite_drive"));
    select_row(3);
    assert(page == MULTIPLIERS);
    select_row(1);
    assert(rmc_int("cheats", "cheat_drop_mult") == 2);
    fail_write = 1;
    select_row(1);
    assert(feedback && stores == 2);
    select_row(2);
    assert(page == CHEATS);
    fail_write = 0;
    select_row(-4);
    select_row(3);
    select_row(0);
    assert(page == DISPLAY && rd16(active + 4) == 4);
    select_row(1);
    assert(rmc_int("display", "title_screen") == 1);
    select_row(2);                                         /* Axel Won't Cry without the Axel pack: not taken */
    assert(rmc_int("display", "title_screen") == 1 && feedback && !strcmp(feedback, "Missing character pack"));
    select_row(0);
    assert(rmc_int("display", "title_screen") == 0);
    select_row(-2);
    select_row(1);
    assert(page == GAMEPLAY);
    select_row(0);
    assert(!rmc_int("gameplay", "tutorial_fight"));
    select_row(-2);
    select_row(2);
    assert(page == ABOUT);
    select_row(3);
    select_row(3);
    select_row(2);
    assert(page == CONTROLLER);
    select_row(3);
    assert(page == HOME && select_row(-2) == -2);
    /* The Character page with the Axel pack installed: the fourth row is Axel (it was "Settings"). */
    unsigned char expect[70];
    enter(HOME, 0);
    select_row(0);
    menu_encode(expect, "Settings");
    assert(page == CHARACTER && !strcmp((char *)rows[3] + 2, (char *)expect));
    axel_installed = 1;
    enter(CHARACTER, 0);
    menu_encode(expect, "Axel");
    assert(!strcmp((char *)rows[3] + 2, (char *)expect) && rows[3][0] == 0x0b);
    requested = -1;
    assert(select_row(3) == -1 && page == CHARACTER && requested == 3 && appearance == 3);
    menu_encode(expect, "Axel (current)");
    assert(!strcmp((char *)rows[3] + 2, (char *)expect));
    menu_encode(expect, "Roxas");
    assert(!strcmp((char *)rows[0] + 2, (char *)expect));
    hd_installed=1;
    assert(select_row(0)==-1 && page==ROXAS_COSTUME);
    assert(select_row(1)==-1 && requested==4 && appearance==4);
    menu_encode(expect, "Roxas (HD) (current)");
    assert(!strcmp((char *)rows[1] + 2, (char *)expect));
    assert(select_row(-2)==-1 && page==CHARACTER);
    menu_encode(expect, "Roxas (current)");
    assert(!strcmp((char *)rows[0] + 2, (char *)expect));
    assert(select_row(0)==-1 && page==ROXAS_COSTUME);
    assert(!strcmp(hint(), "Confirm to change Roxas costume"));
    assert(select_row(0)==-1 && requested==0 && appearance==0);
    assert(select_row(-2)==-1 && page==CHARACTER);
    assert(select_row(3)==-1 && requested==3);
    hd_installed=0;
    /* With the chakram set the Axel row names his weapon, and confirming it while he is current switches the weapon. */
    chakram_set = 1;
    draw_page();
    menu_encode(expect, "Axel: Keyblade (current)");
    assert(!strcmp((char *)rows[3] + 2, (char *)expect));
    requested = -1;
    assert(select_row(3) == -1 && weapon_sets == 1 && weapon_value == 1 && requested == -1 && appearance == 3);
    menu_encode(expect, "Axel: Chakrams (current)");
    assert(!strcmp((char *)rows[3] + 2, (char *)expect));
    assert(select_row(3) == -1 && weapon_sets == 2 && weapon_value == 0);
    appearance = 1;                                        /* another look current: the row picks Axel, as before */
    draw_page();
    menu_encode(expect, "Axel: Keyblade");
    assert(!strcmp((char *)rows[3] + 2, (char *)expect));
    assert(select_row(3) == -1 && weapon_sets == 2 && requested == 3 && appearance == 3);
    chakram_set = 0;
    draw_page();
    menu_encode(expect, "Axel (current)");
    assert(!strcmp((char *)rows[3] + 2, (char *)expect));
    /* With the Axel pack R3 visits all three title screens, whatever the current look */
    rmc_config_publish("display", "title_screen", 0);
    wr8(data_at(0x9006b0), 0);
    wr32(data_at(0xb1d5ec), 0);
    wr64(data_at(0xb1d5d8), 1);
    for (int want = 1; want <= 3; ++want) {
        appearance = want & 3;
        buttons = 0; title(0, 0, 0, 0); buttons = 0x80; title(0, 0, 0, 0);
        assert(rmc_int("display", "title_screen") == want % 3);
    }
    title_cursor=2;
    title_count=3;
    ready=3; theater=1;
    mapped=0;
    title_rows(0,0,0,0);
    title(0,0,0,0);
    assert(title_count==3 && theater==0);
    active = (u64)menu;                       /* the menu mock the open path draws through */
    wr64(active + 0x28, (u64)slots);
    original_rows = 2;                        /* two native rows: the two mod rows fill the widget list */
    opened_via_cheats = 0;
    mapped = 4;
    title(0, 0, 0, 0);                        /* A on row 3 -> native_open(1, 0) -> CHEATS */
    assert(opened_via_cheats == 1 && back_sounds==1 && standalone && from_title && page == CHEATS);
    mapped=0;
    select_row(3);
    select_row(3);
    assert(page == GUIDE && reader.depth == 0);
    select_row(0);
    select_row(0);
    assert(reader.depth == 2 && guide_count(&reader) > 2);
    assert(!strcmp(hint(), guide_label(&reader,0)));
    for (int entry=0; entry<GUIDE_ENTRIES; ++entry) {
        unsigned char encoded[64];
        menu_encode(encoded,guide_entries[entry].text);
        assert(strlen((char *)encoded)==strlen(guide_entries[entry].text));
    }
    select_row(3);
    assert(reader.pos[2] == 2);
    select_row(2);
    assert(reader.pos[2] == 0);
    select_row(-2); select_row(-2); select_row(-2);
    assert(page == MULTIPLIERS);
    for (int use_key=0; use_key<2; ++use_key) {
        buttons=0; f1=0; title(0,0,0,0);
        buttons=use_key ? 0 : 0x100; f1=use_key;
        title(0,0,0,0);
        assert(title_count==3 && title_cursor==2 && page==GUIDE && direct_guide);
        assert(select_row(-2)==-2);
    }
    f1=0; buttons=0;
    test_four_rows();
    title_cursor = 0;
    title_count = 0;
    active = 1;                               /* back to the title-menu mock for the checks below */
    {
        enter(DISPLAY, 0);
        menu_encode(expect, "Axel Won't Cry");
        assert(!strcmp((char *)rows[2] + 2, (char *)expect));
        menu_encode(expect, "Roxas May Cry (current)");
        assert(!strcmp((char *)rows[0] + 2, (char *)expect));
        enter(CHARACTER, 0);
    }
    appearance = 2;
    buttons = 0; title(0, 0, 0, 0);
    wr64(data_at(0xb1d5d8), 0);
    select_row(0);
    assert(requested == 0 && appearance == 0);
    select_row(-2);
    axel_installed = 0;
    standalone = 1;
    enter(HOME, 0);
    assert(select_row(-2) == -2);
}
static void test_names(void) {
    const unsigned char original[] = {7,    0x3f, 0xa8, 0xb1, 0,    0x3f, 0xa8, 0xb1, 0x9a,
                                      0xac, 1,    0x3f, 0xa8, 0xb1, 0x9a, 0xac, 0};
    orig_message = mock_message;
    stock_text = (unsigned char *)original;
    const unsigned char *p = (void *)message(104, 0, 0, 0);
    assert(p != original && !memcmp(p, original, sizeof original));
    appearance = 1;
    names_refresh();
    assert(!memcmp(p, original, 5) && p[5] == 0x45 && p[10] == 0x45);
    assert((void *)message(104, 0, 0, 0) == p && (void *)message(0xc91a, 0, 0, 0) == original);
    unsigned char destination[40];
    menu_encode(destination,"Switch to Roxas");
    assert(names_display(0x8000 | 30210,destination)==destination);
    appearance=3; names_refresh();
    assert(names_display(30210,destination)==destination);
    appearance=1; names_refresh();
    puts("Friends target label stays Switch to Roxas while playing Xion or Axel with all names enabled");
    rmc_config_publish("gameplay", "names_in_text", 0);
    names_refresh();
    assert(!memcmp(p, original, sizeof original));
    const unsigned char label[] = {0x3f, 0xa8, 0xb1, 0x9a, 0xac, 0};
    p = names_display(0x851f, label);
    assert(p[0] == 0x45 && !p[4]);
    appearance = 3; /* Axel: four glyphs, like Xion */
    names_refresh();
    assert(p[0] == 0x2e && p[1] == 0xb1 && p[2] == 0x9e && p[3] == 0xa5 && !p[4]);
    appearance = 2;
    names_refresh();
    assert(p[0] == 0x45 && !p[4]);
    appearance = 3;
    names_refresh();
    assert(p[0] == 0x2e && !p[4]);
    appearance = 4;
    names_refresh();
    assert(!memcmp(p, label, sizeof label));
    appearance = 0;
    names_refresh();
    assert(!memcmp(p, label, 6));
}
static void test_tutorial(void) {
    u32 args[] = {1, 0, 130};
    orig_tutorial = mock_tutorial;
    wr16((u64)room, 0x312);
    wr16((u64)room + 6, 0x1301);
    wr32((u64)&ref + 4, 2);
    wr64((u64)actor + 0x5c0, (u64)status);
    wr16((u64)enemy, 135);
    wr16((u64)enemy + 4, 151);
    wr16((u64)level, 11);
    rmc_config_publish("gameplay", "tutorial_fight", 0);
    assert(tutorial((u64)args, 0, 0, 0) == 42 && rd32((u64)status) == 2);
    rmc_config_publish("gameplay", "tutorial_fight", 1);
    assert(tutorial((u64)args, 0, 0, 0) == 42 && rd32((u64)status) == 17 && rd32((u64)status + 4) == 17);
    /* A different ENMP request in the same duel must keep its native sheet. */
    args[2] = 135;
    wr32((u64)status + 4, 60);
    tutorial((u64)args, 0, 0, 0);
    assert(rd32((u64)status) == 2 && rd32((u64)status + 4) == 60);
    args[2] = 130;
    room[1]++;
    tutorial((u64)args, 0, 0, 0);
    assert(rd32((u64)status) == 2);
}
static void test_camp_draw(void) {
    u8 task[32]={0},manager[40]={0};
    const u32 groups[]={1,3,2,0};
    for (int i=0;i<4;i++) {
        wr32((u64)draw_nodes[i]+0x14,groups[i]);
        wr32((u64)draw_nodes[i]+0xc,i==3?0:i+2);
    }
    wr64((u64)task+0x18,(u64)manager);
    wr64((u64)manager+0x18,(u64)draw_nodes[0]);
    orig_draw_pass=stub;
    draw_pass((u64)task,0,0,0);
    assert(rd64((u64)manager+0x18)==(u64)draw_nodes[0] && rd32((u64)draw_nodes[1]+0xc)==3);
    clean_camp_frame=1;
    draw_pass((u64)task,0,0,0);
    clean_camp_frame=0;
    assert(rd64((u64)manager+0x18)==(u64)draw_nodes[1] && rd32((u64)draw_nodes[1]+0xc)==4);
}
static u64 seen[8]; static int nseen;
static u64 watch_pass(u64 task, u64 b, u64 c, u64 d) {
    (void)b; (void)c; (void)d; nseen=0;
    for (u64 o=rd64(rd64(task+0x18)+0x18);o && nseen<8;) {
        seen[nseen++]=o; u32 next=rd32(o+0xc); if (!next) break;
        o=mock_decode(next,0,0,0);
    }
    return 0;
}
/* owner 2026-11-25: the HP gauge and its ring above Axel's HUD portrait: the face is drawn before the bar and the ring
 * for the Axel look only, and the list is left as it was */
static void test_hud_order(void) {
    u8 task[32]={0},manager[40]={0};
    u8 *head=draw_nodes[0],*g=draw_more[0],*circle=draw_more[1],*face=draw_more[2],*party=draw_more[3];
    wr64((u64)head, RMC_VT(0x5b1a40u)); wr32((u64)head+0x14,0);              /* dk::SpriteImage: first in the pass */
    wr64((u64)g,     RMC_VT_GAUGE);  wr32((u64)g+0x14,3);
    wr64((u64)circle,RMC_VT_CIRCLE); wr32((u64)circle+0x14,3);
    wr64((u64)face,  RMC_VT_FACE);   wr32((u64)face+0x14,3);
    wr64((u64)party, RMC_VT_FACE);   wr32((u64)party+0x14,4);                /* a party gauge's face */
    wr64((u64)task+0x18,(u64)manager); wr64((u64)manager+0x18,(u64)head);
    wr32((u64)head+0xc,5); wr32((u64)g+0xc,6); wr32((u64)circle+0xc,7); wr32((u64)face+0xc,8); wr32((u64)party+0xc,0);
    orig_draw_pass=watch_pass;
    appearance=0; draw_pass((u64)task,0,0,0);                                /* Roxas: the list is not read */
    assert(nseen==5 && seen[0]==(u64)head && seen[1]==(u64)g && seen[2]==(u64)circle && seen[3]==(u64)face && seen[4]==(u64)party);
    assert(rd32((u64)head+0xc)==5 && rd32((u64)g+0xc)==6 && rd32((u64)circle+0xc)==7 && rd32((u64)face+0xc)==8);
    appearance=3; draw_pass((u64)task,0,0,0);                                /* Axel: the face before the bar and the ring */
    assert(nseen==5 && seen[0]==(u64)head && seen[1]==(u64)face && seen[2]==(u64)g && seen[3]==(u64)circle && seen[4]==(u64)party);
    assert(rd32((u64)head+0xc)==5 && rd32((u64)g+0xc)==6 && rd32((u64)circle+0xc)==7 && rd32((u64)face+0xc)==8);
    wr32((u64)circle+0xc,8); wr32((u64)face+0xc,0);                         /* only the party gauge's face is left */
    appearance=3; draw_pass((u64)task,0,0,0);
    assert(nseen==4 && seen[0]==(u64)head && seen[1]==(u64)g && seen[2]==(u64)circle && seen[3]==(u64)party);
    appearance=0;
}
static void test_gauntlet(int with_kairi){
    mp_kairi_ready=kairi_installed=with_kairi;
    struct mp_settings saved=mp;
    unsigned char fighters[3][0xd70]={0},weapon[0x920]={0},seed[0x10fc0]={0};
    unsigned status[3][2]={{20,20},{24,24},{28,28}};
    for(int i=0;i<3;i++) wr64((uintptr_t)fighters[i]+0x5c0,(uintptr_t)status[i]);
    arena_host=(uintptr_t)fighters[0]; page=MULTIPLAYER;
    mp.screen=MP_VERSUS;mp.fighter=15;mp.cpu=12;mp.level=3;mp.arena=3;
    mp.practice_time=2;mp.unlimited=4;
    assert(mp_select(3)==MP_STAY && mp_select(0)==MP_STAY && mp_select(0)==MP_STAY && mp_back() && mp_back());
    assert(mp.fighter==15 && mp.screen==MP_VERSUS);
    assert(mp_select(3)==MP_STAY && mp.screen==MP_CHALLENGES && mp_select(0)==MP_STAY && mp.screen==MP_GAUNTLET);
    assert(mp_select(0)==MP_STAY);
    assert(mp_browse_fighter(0,-1) && mp.gauntlet_fighter==0);
    assert(mp_browse_fighter(0,-1) && mp.gauntlet_fighter==(with_kairi?MP_KAIRI:2));
    assert(mp_browse_fighter(0,1) && mp_browse_fighter(0,1) && mp.gauntlet_fighter==1);
    char fighter_label[64];mp_label(0,fighter_label,sizeof fighter_label);
    assert(!strcmp(fighter_label,"Player  Xion"));
    mp_label(1,fighter_label,sizeof fighter_label);
    assert(!strcmp(fighter_label,"Start (90 sec per fight)"));
    assert(mp_select(0)==MP_STAY && mp.gauntlet_fighter==2);
    assert(mp_select(0)==MP_STAY && mp.gauntlet_fighter==(with_kairi?MP_KAIRI:0));
    if(with_kairi){
        mp_label(0,fighter_label,sizeof fighter_label);
        assert(!strcmp(fighter_label,"Player  Kairi"));
    }else assert(mp_select(0)==MP_STAY && mp.gauntlet_fighter==1);
    assert(mp_select(1)==MP_CONNECT);
    pre_gauntlet=mp;gauntlet_start(1,20);
    for(int stage=1;stage<=3;stage++){
        assert(mp.fighter==(with_kairi?MP_KAIRI:1) && gauntlet_stage==stage && mp_departure && mp.arena==(stage==2?3:0));
        wr16((uintptr_t)seed+0x32a,2);
        gauntlet_seed((uintptr_t)seed);
        assert(seed[0x24ff]==1 && rd32((uintptr_t)seed+0x36e0)==0);
        assert(rd16((uintptr_t)seed+0x32a)==(stage==3?126:2));
        mp_departure=0;practice_cpu=(uintptr_t)fighters[1];
        mp_pc_round(100);
        assert(mp_life[0]==(stage==3?13:20));
        assert(mp_life[1]==(stage==1?24:36));
        if(stage==1) assert(mp_pc_hit(practice_cpu,(uintptr_t)status[0],0,27,0)==5 && mp_life[0]==15);
        if(stage==2) assert(mp_pc_hit(practice_cpu,(uintptr_t)status[0],0,31,0)==12 && mp_life[0]==8);
        if(stage==3){
            gauntlet_partner=(uintptr_t)fighters[2];
            host_defense.actor=arena_host;
            assert(mp_stock_defense_active(arena_host));
            assert(!mp_stock_pad_filter(0x8000,1));
            host_defense.guard=ARENA_GUARD_FRAMES;
            assert(!mp_pc_hit(practice_cpu,(uintptr_t)status[0],0,4,0));
            assert(!mp_pc_hit(gauntlet_partner,(uintptr_t)status[0],0,4,0));
            assert(mp_life[0]==13);
            float far=400;
            memcpy(fighters[2]+0x670,&far,sizeof far);
            assert(mp_pc_hit(gauntlet_partner,(uintptr_t)status[0],0,2,0)==2 && mp_life[0]==11);
            host_defense.guard=0;
            host_defense.reversal=ARENA_REVERSAL_FRAMES;
            assert(!mp_pc_hit(gauntlet_partner,(uintptr_t)status[0],0,4,0) && mp_life[0]==11);
            mp_reset_host_defense();
            assert(mp_pc_hit(gauntlet_partner,(uintptr_t)status[0],0,50,0)==5);
        }
        uintptr_t w=(uintptr_t)weapon;
        uintptr_t hand=arena_host+(stage==2?0xd68:0xd60);
        wr64(hand,w);
        wr32(w+0x6a0,1);
        assert(mp_pc_hit(w,(uintptr_t)status[1],0,4,0)==0);
        wr32(w+0x6a0,0x80001234);
        assert(mp_pc_hit(w,(uintptr_t)status[1],0,4,0)==4);
        assert(mp_life[1]==gauntlet_fights[stage-1].hp-4);
        wr64(hand,0);
        assert(mp_pc_hit(w,(uintptr_t)status[1],0,4,0)==0);
        assert(mp_pc_hit(arena_host,(uintptr_t)status[1],0,40,0)==(int)status[1][0]);
        int hp_at_ko=mp_life[0];
        assert(!mp_outcome && !mp_life[1]);
        assert(!mp_pc_hit(practice_cpu,(uintptr_t)status[0],0,20,0) && mp_life[0]==hp_at_ko);
        mp_pc_round(101);
        if(stage==3){
            assert(!mp_outcome && !mp_life[1] && gauntlet_partner_hp==28);
            assert(mp_pc_hit(practice_cpu,(uintptr_t)status[0],0,4,0)==0);
            wr64(hand,w);
            assert(mp_pc_hit(w,(uintptr_t)status[2],0,28,0)==28);
            wr64(hand,0);
            mp_pc_round(102);
        }
        assert(mp_outcome==2 && select_row(1)==-2 && soft_reset);
        int result_hp=mp_life[0];
        assert(!mp_pc_hit(practice_cpu,(uintptr_t)status[0],0,6,0));
        mp_pc_item_heal((uintptr_t)status[0],4);
        assert(mp_life[0]==result_hp && !mp_life[1]);
        soft_reset=0;
        mp_return_to_title();
    }
    assert(!gauntlet_stage && !pc_session && mp.fighter==15 && mp.cpu==12);
    assert(mp.level==3 && mp.arena==3 && mp.practice_time==2 && mp.unlimited==4);
    pre_gauntlet=mp;gauntlet_start(2,8);mp_departure=0;mp_pc_round(100);
    mp_life[0]=0;mp_pc_round(101);
    assert(mp_outcome==3 && select_row(1)==-2);
    mp_return_to_title();
    assert(gauntlet_stage==1 && gauntlet_carry==20);
    mp_cleanup();
    pre_gauntlet=mp;gauntlet_start(3,20);
    mp_departure=0; practice_cpu=(uintptr_t)fighters[1];gauntlet_partner=(uintptr_t)fighters[2];
    assert(!mp_pc_hit(arena_host,(uintptr_t)status[2],0,28,0));
    mp_pc_round(100);
    assert(mp_pc_hit(arena_host,(uintptr_t)status[2],0,28,0)==28);
    mp_pc_round(101);
    assert(!mp_outcome && mp_life[1]==36);
    assert(mp_pc_hit(gauntlet_partner,(uintptr_t)status[0],0,5,0)==0);
    assert(mp_pc_hit(arena_host,(uintptr_t)status[1],0,36,0)==(int)status[1][0]);
    mp_pc_round(102);assert(mp_outcome==2);
    mp_cleanup();
    pre_gauntlet=mp;
    gauntlet_start(3,20);
    mp_departure=0;
    practice_cpu=(uintptr_t)fighters[1];
    gauntlet_partner=(uintptr_t)fighters[2];
    mp_round_clock(100,0);
    assert(!mp_until);
    mp_round_clock(1000,1);
    assert(mp_until==91000);
    assert(mp_pc_hit(arena_host,(uintptr_t)status[1],0,36,0)>0);
    gauntlet_warnings=0;
    mp_round_clock(80999,1);
    assert(!gauntlet_warnings);
    mp_round_clock(80999,0);
    mp_round_clock(200000,0);
    assert(!mp_pc_hit(arena_host,(uintptr_t)status[2],0,28,0) && gauntlet_partner_hp==28);
    mp_round_clock(200000,1);
    assert(!gauntlet_warnings && !mp_outcome);
    mp_round_clock(200001,1);
    mp_round_clock(210000,1);
    assert(gauntlet_warnings==1 && !mp_outcome);
    mp_round_clock(210001,1);
    assert(mp_outcome==3 && mp_life[0]==20 && !mp_life[1] && gauntlet_partner_hp==28);
    unsigned char result_list[64]={0},expected[40];
    u64 previous_list=active_list, result_slots[4];
    active_list=(u64)result_list;
    for(int i=0;i<4;i++) result_slots[i]=(u64)widgets[i];
    wr64(active_list+0x28,(u64)result_slots);
    draw_page();
    menu_encode(expected,"Time up");
    assert(!strcmp((const char *)rows[0]+2,(const char *)expected));
    menu_encode(expected,"Retry gauntlet");
    assert(!strcmp((const char *)rows[1]+2,(const char *)expected));
    active_list=previous_list;
    assert(select_row(1)==-2);
    mp_return_to_title();
    assert(gauntlet_stage==1 && gauntlet_carry==20);
    mp_departure=0;
    practice_cpu=(uintptr_t)fighters[1];
    mp_round_clock(300000,1);
    assert(mp_until==390000);
    mp_round_clock(380000,1);
    assert(gauntlet_warnings==2);
    assert(mp_pc_hit(arena_host,(uintptr_t)status[1],0,24,0)>0);
    mp_round_clock(390000,1);
    assert(mp_outcome==2 && gauntlet_warnings==2);
    mp_cleanup();arena_host=0;soft_reset=0;mp=saved;
    mp_kairi_ready=kairi_installed=0;
}
static void test_solo_riku(void){
    struct mp_settings saved=mp;
    u8 seed[0x10fc0]={0},fighters[2][0xd70]={0};
    unsigned sheets[2][2]={{40,40},{24,24}};
    for(int i=0;i<2;i++) wr64((uintptr_t)fighters[i]+0x5c0,(uintptr_t)sheets[i]);
    arena_host=(uintptr_t)fighters[0];
    page=MULTIPLAYER;
    mp=(struct mp_settings){.fighter=2,.cpu=MP_LARXENE,.riku_look={3,2}};
    unsigned looks=mp_riku_practice_ready[0];
    mp_riku_practice_ready[0]=0xa;
    assert(mp_select(3)==MP_STAY && mp_select(1)==MP_STAY && mp.screen==MP_SOLO);
    assert(mp.solo_look==1 && mp_select(0)==MP_STAY && mp.solo_look==3);
    assert(mp_back() && mp.screen==MP_CHALLENGES && mp_select(1)==MP_STAY);
    assert(mp_count()==2 && mp_select(1)==MP_CONNECT);
    pre_gauntlet=mp;
    gauntlet_start(1,SOLO_RIKU_HP);
    for(int stage=1;stage<=3;stage++){
        assert(gauntlet_stage==stage && mp.fighter==MP_RIKU && mp.riku_look[0]==3);
        assert(mp.cpu==(stage==1?3:stage==2?MP_LARXENE:SOLO_ROXAS));
        assert(mp.level==(stage==3?PRACTICE_EXPERT:2));
        assert(mp.arena==(stage==2?3:0) && !gauntlet_partner_hp);
        gauntlet_seed((uintptr_t)seed);
        assert(seed[0x24ff]==1 && !rd32((uintptr_t)seed+0x36e0) && !rd16((uintptr_t)seed+0x32a));
        mp_departure=0;
        practice_cpu=(uintptr_t)fighters[1];
        mp_pc_round(100);
        assert(mp_life[0]==(stage==1?40:stage==2?33:40));
        assert(mp_life[1]==(stage==1?24:stage==2?36:40) && mp_until==90100);
        if(stage==1){
            assert(mp_pc_hit(practice_cpu,(uintptr_t)sheets[0],0,27,0)==12 && mp_life[0]==28);
        }else if(stage==2){
            mp_pc_round(mp_until);
            assert(mp_outcome==3 && select_row(1)==-2);
            mp_return_to_title();
            assert(gauntlet_stage==2 && gauntlet_carry==33);
            mp_departure=0;
            practice_cpu=(uintptr_t)fighters[1];
            mp_pc_round(100);
            assert(mp_life[0]==33 && mp_life[1]==36);
            mp_pc_hit(practice_cpu,(uintptr_t)sheets[0],0,20,0);
            assert(mp_life[0]==13);
            assert(mp_restore_health(0,80)==27 && mp_life[0]==40);
        }
        mp_life[1]=0;
        mp_pc_round(101);
        assert(mp_outcome==2 && select_row(1)==-2);
        mp_return_to_title();
    }
    assert(!pc_session && !solo_riku && !gauntlet_stage && mp.fighter==2 && mp.cpu==MP_LARXENE);
    assert(mp.riku_look[0]==3 && mp.riku_look[1]==2);
    mp_riku_practice_ready[0]=looks;
    mp=saved; arena_host=0; soft_reset=0;
}
static void test_arena_item_healing(void){
    struct mp_settings saved=mp;
    unsigned char fighters[2][0x680]={{0}};
    unsigned sheets[3][2]={{0}};
    uintptr_t hero=(uintptr_t)sheets[0],opponent=(uintptr_t)sheets[1];
    arena_host=(uintptr_t)fighters[0];arena_partner=(uintptr_t)fighters[1];
    wr64(arena_host+0x5c0,hero);
    wr64(arena_partner+0x5c0,opponent);
    pc_session=pc_arena=1;
    mp=(struct mp_settings){.hp=LONG_DUEL_HP_INDEX,.critical=1};
    mp_pc_round(100);
    mp_life[0]=170;mp_life[1]=166;
    mp_pc_item_heal(opponent,30);
    assert(mp_life[0]==170 && mp_life[1]==180);
    mp_pc_item_heal((uintptr_t)sheets[2],40);
    mp_round_clock(150,0);
    mp_pc_item_heal(hero,30);
    assert(mp_life[0]==170);
    mp_round_clock(200,1);
    mp_joined=1;
    mp_pc_item_heal(hero,30);
    assert(mp_life[0]==170);
    mp_joined=0;
    mp_pc_item_heal(hero,4);
    assert(mp_life[0]==174 && mp_pc_wire_hp(0)==((180u<<16)|174u));
    mp_life[0]=0;
    mp_pc_item_heal(hero,30);
    assert(mp_life[0]==0);
    mp_cleanup();

    practice=pc_session=pc_arena=1;
    practice_cpu=arena_partner;
    arena_partner=0;
    mp_pc_round(250);
    mp_life[1]=300;
    mp_pc_item_heal(opponent,11);
    assert(mp_life[1]==311);
    mp_cleanup();

    pre_gauntlet=mp;
    gauntlet_start(1,11);
    practice_cpu=(uintptr_t)fighters[1];
    mp_departure=0;
    mp_pc_round(300);
    mp_life[1]=18;
    mp_pc_item_heal(hero,60);
    mp_pc_item_heal(opponent,60);
    assert(mp_life[0]==20 && mp_life[1]==18);
    mp_cleanup();
    mp=saved;
    arena_host=arena_partner=0;
}
static void test_versus_rematch_mp(void){
    unsigned char fighters[2][0x680]={{0}},sheets[2][0x278]={{0}};
    int saved_partner=mp_partner,saved_outcome=mp_outcome,saved_arena=pc_arena,saved_practice=practice;
    u64 saved_host=arena_host,saved_guest=arena_partner;
    arena_host=(uintptr_t)fighters[0];
    arena_partner=(uintptr_t)fighters[1];
    wr64(arena_host+0x5c0,(uintptr_t)sheets[0]);
    wr64(arena_partner+0x5c0,(uintptr_t)sheets[1]);
    pc_arena=1;
    practice=0;
    mp_partner=MP_KAIRI;
    mp_outcome=2;
    round_mp_fixture=1;
    for(int i=0;i<2;i++){
        wr32((uintptr_t)sheets[i]+0x184,80+i*20);
        wr32((uintptr_t)sheets[i]+0x1bc,0x42a00000);
        wr32((uintptr_t)sheets[i]+0x1c0,0x42a00000);
    }
    mp_next_round();
    for(int i=0;i<2;i++){
        assert(rd32((uintptr_t)sheets[i]+0x180)==(unsigned)(80+i*20));
        assert(!rd64((uintptr_t)sheets[i]+0x1bc));
    }
    round_mp_fixture=0;
    arena_host=saved_host;
    arena_partner=saved_guest;
    mp_partner=saved_partner;
    mp_outcome=saved_outcome;
    pc_arena=saved_arena;
    practice=saved_practice;
}
static void test_critical_round(void){
    unsigned char fighters[2][0x680]={{0}},cure[6]={[4]=6,[5]=1};
    unsigned sheets[2][2]={{0}};
    uintptr_t actors[]={(uintptr_t)fighters[0],(uintptr_t)fighters[1]};
    arena_host=actors[0]; arena_partner=actors[1];
    for(int side=0;side<2;side++) wr64(actors[side]+0x5c0,(uintptr_t)sheets[side]);
    practice=gauntlet_stage=mp_departure=mp_joined=0;
    pc_session=pc_arena=1;
    for(int target=0;target<2;target++){
        int rule=target?LONG_DUEL_HP_INDEX:0,maximum=target?180:20;
        mp=(typeof(mp)){.hp=rule,.critical=1};
        mp_room=mp_places[0];
        mp_round=1;
        mp_next_round();
        mp_pc_round(100);
        assert(mp_life[0]==maximum && mp_life[1]==maximum && mp_until==30100);
        mp_pc_host_gauges((uintptr_t)sheets[0],(uintptr_t)sheets[1]);
        assert(sheets[0][1]==(unsigned)maximum && sheets[1][1]==(unsigned)maximum);
        uintptr_t victim=(uintptr_t)sheets[target],attacker=actors[1-target];
        mp_life[target]-=5;
        assert(mp_pc_hit(actors[target],victim,(uintptr_t)cure,30,0)==5 && mp_life[target]==maximum);
        wr32(actors[target]+0x18c,0);
        assert(mp_pc_hit(attacker,victim,0,maximum,0)==maximum-1 && mp_life[target]==1);
        mp_pc_host_gauges((uintptr_t)sheets[0],(uintptr_t)sheets[1]);
        assert(mp_pc_hit(attacker,victim,0,8,0)==0 && mp_life[target]==1);
        wr32(actors[target]+0x18c,0x40);
        for(int frame=0;frame<170;frame++) mp_pc_combat_tick(actors[0],actors[1]);
        assert(mp_pc_hit(attacker,victim,0,8,0)==0 && mp_life[target]==1);
        wr32(actors[target]+0x18c,4);
        mp_round_clock(200,0);
        for(int frame=0;frame<170;frame++) mp_pc_combat_tick(actors[0],actors[1]);
        assert(mp_pc_hit(attacker,victim,0,8,0)==0 && mp_life[target]==1);
        mp_round_clock(400,1);
        mp_pc_combat_tick(actors[0],actors[1]);
        assert(mp_pc_hit(attacker,victim,0,8,0)==0 && mp_life[target]==0);
        mp_pc_round(410);
        assert(mp_outcome==(target?2:3) && mp_wins[1-target]==1);
        unsigned result=mp_outcome,finished[]={mp_pc_wire_hp(0),mp_pc_wire_hp(1)};
        unsigned open=((unsigned)maximum<<16)|maximum;
        mp_joined=1; guest_round_hp=0;
        assert(!mp_pc_snapshot(result,mp_room,finished[0],finished[1]));
        assert(!mp_pc_snapshot(1,mp_room,maximum,maximum));
        assert(mp_pc_snapshot(1,mp_room,open,open));
        assert(mp_pc_snapshot(result,mp_room,finished[0],finished[1]));
        mp_pc_guest_gauges((uintptr_t)sheets[0],(uintptr_t)sheets[1]);
        assert(sheets[target][0]==1 && sheets[target][1]==(unsigned)maximum);
        mp_joined=0;
        mp_next_round();
        mp_pc_round(500);
        assert(mp_life[0]==maximum && mp_life[1]==maximum && !mp_outcome && !mp_wins[0] && !mp_wins[1]);
        /* An actor without a ready motion still loses protection after staying grounded. */
        wr32(actors[target]+0x18c,0);
        mp_life[target]=2;
        mp_pc_hit(attacker,victim,0,3,0);
        assert(mp_life[target]==1);
        for(int frame=0;frame<150;frame++) mp_pc_combat_tick(actors[0],actors[1]);
        mp_pc_hit(attacker,victim,0,3,0);
        assert(!mp_life[target]);
    }
    mp_next_round();
    mp_pc_round(1000);
    mp_pc_round(30999);
    assert(!mp_outcome);
    mp_pc_round(31000);
    assert(mp_outcome==4 && mp_life[0]==180 && mp_life[1]==180 && !mp_wins[0] && !mp_wins[1]);
    puts("Windows Critical round fixture passed both seats, healing, recovery, KO, timeout and rematch");
}
static void test_station_versus(void){
    mp=(typeof(mp)){.screen=MP_SETUP,.arena=2};
    mp_select(1);
    char label[32];
    mp_label(1,label,sizeof label);
    assert(!strcmp(label,"Station Plaza"));
    int station=mp.arena;
    mp_select(1);
    assert(mp.arena==0);
    const unsigned char nonce[8]={0x12,0x34,0x56,0x78,0x9a,0xbc,0xde,0xf0};
    const int fighters[]={0,1,2,MP_KAIRI,MP_LARXENE,MP_SORA,MP_RIKU};
    for(unsigned i=0;i<sizeof fighters/sizeof *fighters;i++)
        for(int look=0;look<(fighters[i]==MP_RIKU?RIKU_LOOKS:1);look++)
            for(int hp=0;hp<HP_PRESETS;hp++)
                for(int critical=0;critical<2;critical++)
                    for(int rounds=0;rounds<3;rounds++)
                        for(int time=0;time<3;time++){
                            mp=(typeof(mp)){.arena=station,.fighter=fighters[i],.riku_look={look,2},
                                .hp=hp,.critical=critical,.rounds=rounds,.time=time};
                            mp_invite(nonce);
                            assert(!strncmp(mp.code,"123456789",9) && !strcmp(mp.code+12,"fffb"));
                            mp.arena=mp.fighter=mp.hp=mp.critical=mp.rounds=mp.time=mp.riku_look[0]=-1;
                            assert(mp_decode() && !mp.coop && mp.arena==station && mp.fighter==fighters[i]);
                            assert(mp.hp==hp && mp.critical==critical && mp.rounds==rounds && mp.time==time);
                            if(fighters[i]==MP_RIKU) assert(mp.riku_look[0]==look && mp.riku_look[1]==2);
                        }
    strcpy(mp.code+9,"ffffffb");
    assert(!mp_decode());
    unsigned char actors[2][0x680]={{0}};
    arena_host=(uintptr_t)actors[0]; arena_partner=(uintptr_t)actors[1];
    float start[2][3];
    const float expected[2][3]={{-1500,-12,100},{-300,-12,100}};
    for(int host=1;host<=2;host++){
        mp=(typeof(mp)){.arena=station,.fighter=host,.hp=LONG_DUEL_HP_INDEX,.time=2};
        practice=gauntlet_stage=mp_departure=mp_joined=0;
        pc_session=pc_arena=1;
        mp_round=1;
        mp_next_round();
        mp_round_clock(100,1);
        assert(mp_life[0]==360 && mp_life[1]==360 && mp_until==120100);
        for(int side=0;side<2;side++) memcpy(start[side],actors[side]+0x670,sizeof start[side]);
        assert(!memcmp(start,expected,sizeof start));
        wr32(arena_host+0x670,0);
        mp_round_clock(101,1);
        assert(!rd32(arena_host+0x670));
        mp_next_round();
        mp_round_clock(102,1);
        memcpy(start[0],actors[0]+0x670,sizeof start[0]);
        assert(!memcmp(start[0],expected[0],sizeof start[0]));
        mp_joined=1; mp_room=0; mp_local=3-host;
        assert(!mp_pc_snapshot(16+host,0,0,0) && !mp_room);
        assert(!mp_pc_snapshot(16+mp_local,0,0,0) && mp_room==0x0802);
        assert(!mp_pc_snapshot(1,0x0402,360,360));
        assert(mp_pc_snapshot(1,0x0802,360,360));
    }
    puts("Windows Station Plaza Versus fixture passed invites, both seats and rematch spawn");
}
static void test_drive_access(void){
    int old_save=friends_save, old_look=appearance;
    int old_arena=pc_arena, old_joined=mp_joined, old_local=mp_local, old_fighter=mp.fighter;
    pc_arena=0;
    friends_save=0; appearance=LOOK_KAIRI;
    assert(!rmc_player_blocks_drive());
    friends_save=1;
    assert(rmc_player_blocks_drive());
    appearance=1;
    assert(!rmc_player_blocks_drive());
    pc_arena=1;
    const int fighters[]={0,1,2,MP_SORA,MP_KAIRI,MP_RIKU,MP_LARXENE};
    for(unsigned i=0;i<sizeof fighters/sizeof *fighters;i++){
        int fighter=fighters[i], blocked=fighter==MP_KAIRI || fighter==MP_RIKU;
        mp.fighter=fighter; mp_local=blocked?0:MP_KAIRI;
        mp_joined=0;
        assert(rmc_player_blocks_drive()==blocked);
        mp_joined=1;
        assert(rmc_player_blocks_drive()==!blocked);
    }
    pc_arena=old_arena; mp_joined=old_joined; mp_local=old_local; mp.fighter=old_fighter;
    friends_save=old_save; appearance=old_look;
}
static void test_axel_weapon_modes(void){
    pc_arena=practice=gauntlet_stage=0;
    assert(rmc_player_weapon_allowed());
    pc_arena=1;
    assert(!rmc_player_weapon_allowed());
    practice=1;
    assert(rmc_player_weapon_allowed());
    gauntlet_stage=1;
    assert(!rmc_player_weapon_allowed());
    practice=gauntlet_stage=0;
    for(int arena=0;arena<PRACTICE_ARENAS;arena++) for(int hp=0;hp<HP_PRESETS;hp++)
        for(int rule=0;rule<18;rule++){
            mp=(typeof(mp)){.fighter=2,.axel_host_chakrams=1,.arena=arena,.hp=hp,
                            .rounds=rule/6,.time=rule/2%3,.critical=rule%2};
            mp_invite((const unsigned char[8]){0});
            assert(!strcmp(mp.code+12,"fffa"));
            mp.axel_host_chakrams=0;
            assert(mp_decode() && rmc_versus_axel_chakrams() && !mp.coop);
            assert(mp.arena==arena && mp.hp==hp && mp.rounds==rule/6 &&
                   mp.time==rule/2%3 && mp.critical==rule%2);
        }
    strcpy(mp.code+9,"ffffffa");
    assert(!mp_decode());
    strcpy(mp.code,"0000000000000000");
    assert(mp_decode() && !mp.axel_host_chakrams && !rmc_versus_axel_chakrams());
}

static void test_native_versus_damage(void){
    unsigned char fighters[2][0xe00]={{0}},attack[48]={0};
    unsigned sheets[2][2]={{360,360},{360,360}};
    typeof(mp) saved=mp;
    uintptr_t saved_host=arena_host,saved_partner=arena_partner,saved_cpu=practice_cpu;
    int saved_pick=mp_partner,saved_hp[2]={mp_life[0],mp_life[1]};
    int saved_arena=pc_arena,saved_practice=practice;
    unsigned long long saved_until=mp_until;
    unsigned saved_guard=guard_window;

    arena_host=(uintptr_t)fighters[0];
    arena_partner=(uintptr_t)fighters[1];
    uintptr_t actors[]={arena_host,arena_partner};
    uintptr_t gauges[]={(uintptr_t)sheets[0],(uintptr_t)sheets[1]};
    for(int side=0;side<2;side++) wr64(actors[side]+0x5c0,gauges[side]);
    mp=(typeof(mp)){.hp=LONG_DUEL_HP_INDEX};
    pc_arena=1;
    practice=0;
    mp_until=1000;
    const int picks[]={0,1,2,MP_KAIRI,MP_SORA};
    const struct { u16 attack; s16 power; int damage; u8 kind,subtype; } hits[]={
        {128,65,4,0,0},{147,33,2,0,0},{129,250,12,0,0},{158,0,6,0,0},
        {206,100,6,1,0},{248,150,9,1,1},{248,300,18,1,4}
    };
    for(int side=0;side<2;side++){
        int target=1-side;
        for(size_t n=0;n<sizeof picks/sizeof *picks;n++){
            mp.fighter=side?2:picks[n];
            mp_partner=side?picks[n]:2;
            mp_life[target]=360;
            int hp=360;
            for(size_t hit=0;hit<sizeof hits/sizeof *hits;hit++){
                wr16((uintptr_t)attack+2,hits[hit].attack);
                attack[4]=hits[hit].subtype;
                attack[5]=hits[hit].kind;
                wr16((uintptr_t)attack+6,(u16)hits[hit].power);
                assert(mp_pc_hit(actors[side],gauges[target],(uintptr_t)attack,side?17:29,0)==hits[hit].damage);
                hp-=hits[hit].damage;
                assert(mp_pc_wire_hp(target)==(unsigned)hp);
            }
        }
    }
    const int scripted[]={MP_RIKU,MP_LARXENE};
    for(int side=0;side<2;side++){
        int target=1-side;
        for(size_t n=0;n<sizeof scripted/sizeof *scripted;n++){
            mp.fighter=side?scripted[n]:MP_KAIRI;
            mp_partner=side?MP_KAIRI:scripted[n];
            mp_life[target]=360;
            attack[5]=1;
            attack[4]=5;
            wr16((uintptr_t)attack+6,150);
            assert(mp_pc_hit(actors[side],gauges[target],(uintptr_t)attack,17,0)==4);
            attack[4]=3;
            wr16((uintptr_t)attack+6,0);
            assert(mp_pc_hit(actors[side],gauges[target],(uintptr_t)attack,17,0)==4);
            wr16((uintptr_t)attack+6,(u16)-40);
            assert(mp_pc_hit(actors[side],gauges[target],(uintptr_t)attack,17,0)==4);
            assert(mp_pc_hit(actors[side],gauges[target],0,17,0)==4);
            wr16((uintptr_t)attack+6,150);
            assert(mp_pc_hit(actors[side],gauges[target],(uintptr_t)attack,17,0)==9);
            attack[5]=0;
            wr16((uintptr_t)attack+6,0);
            assert(mp_pc_hit(actors[side],gauges[target],(uintptr_t)attack,17,0)==6);
            attack[4]=6;
            attack[5]=1;
            assert(!mp_pc_hit(actors[side],gauges[target],(uintptr_t)attack,17,0));
            assert(mp_pc_wire_hp(target)==329);
        }
    }
    mp.fighter=2; mp_partner=1;
    attack[4]=attack[5]=0;
    wr16((uintptr_t)attack+2,147);
    wr16((uintptr_t)attack+6,33);
    mp_life[0]=360;
    assert(!mp_pc_hit(actors[1],gauges[0],(uintptr_t)attack,0,0) && mp_life[0]==360);
    assert(mp_pc_hit(actors[1],gauges[0],(uintptr_t)attack,17,1)==17 && mp_life[0]==360);
    mp_life[1]=360;
    guard_window=ARENA_GUARD_FRAMES;
    assert(!mp_pc_hit(actors[0],gauges[1],(uintptr_t)attack,17,0) && mp_life[1]==360);
    for(int frame=0;frame<ARENA_GUARD_RECOIL;frame++) mp_pc_combat_tick(actors[0],actors[1]);
    /* Guard can block a standard spell beyond melee range. */
    guard_window=ARENA_GUARD_FRAMES;
    memcpy(fighters[1]+0x670,(float[]){300.f},sizeof(float));
    attack[4]=5;
    attack[5]=1;
    assert(mp_pc_hit(actors[0],gauges[1],(uintptr_t)attack,17,0)==17 && mp_life[1]==343);
    assert(guard_window==ARENA_GUARD_FRAMES);
    mp_life[1]=360;
    attack[4]=1;
    wr16((uintptr_t)attack+6,150);
    assert(!mp_pc_hit(actors[0],gauges[1],(uintptr_t)attack,17,0) && mp_life[1]==360);
    assert(guard_window==1);
    memset(fighters[1]+0x670,0,sizeof(float));
    guard_window=saved_guard;
    attack[4]=5;
    assert(mp_pc_hit(actors[1],gauges[0],(uintptr_t)attack,17,0)==17 && mp_life[0]==343);
    attack[4]=3;
    wr16((uintptr_t)attack+6,0);
    mp_life[0]=360;
    assert(mp_pc_hit(actors[1],gauges[0],(uintptr_t)attack,17,0)==17 && mp_life[0]==343);
    attack[4]=6;
    wr16((uintptr_t)attack+6,150);
    assert(!mp_pc_hit(actors[1],gauges[0],(uintptr_t)attack,17,0) && mp_life[0]==343);
    mp_life[1]=355;
    assert(mp_pc_hit(actors[1],gauges[1],(uintptr_t)attack,17,0)==5 && mp_life[1]==360);
    attack[4]=attack[5]=0;
    wr16((uintptr_t)attack+6,33);
    pc_arena=0;
    assert(mp_pc_hit(actors[1],gauges[0],(uintptr_t)attack,17,0)==17 && mp_life[0]==343);
    pc_arena=1;
    practice=1;
    practice_cpu=arena_partner;
    mp.fighter=1;
    mp_life[1]=360;
    assert(mp_pc_hit(actors[0],gauges[1],(uintptr_t)attack,17,0)==17 && mp_life[1]==343);
    mp.fighter=MP_SORA;
    mp_life[1]=360;
    assert(mp_pc_hit(actors[0],gauges[1],(uintptr_t)attack,17,0)==2 && mp_life[1]==358);
    attack[4]=1;
    attack[5]=1;
    wr16((uintptr_t)attack+6,150);
    assert(mp_pc_hit(actors[0],gauges[1],(uintptr_t)attack,17,0)==17 && mp_life[1]==341);

    mp=saved;
    arena_host=saved_host; arena_partner=saved_partner; practice_cpu=saved_cpu;
    mp_partner=saved_pick; mp_life[0]=saved_hp[0]; mp_life[1]=saved_hp[1];
    pc_arena=saved_arena; practice=saved_practice; mp_until=saved_until;
    puts("Windows native Versus fighters score authored melee and standard spell power in both seats. Guard, Cure, special spells, Practice, campaign and non-HP lane controls passed.");
    puts("The four-HP scripted defender fallback passed for both seats with the melee, spell, and Cure controls.");
}

static void test_sora_host_aerial_facing(void){
    unsigned char fighters[2][0xe00]={{0}};
    u32 lock[]={2,0x8000abcd};
    float away=-atan2f(80.f,0.f),toward=-away,phase=22.f,yaw;
    int previous_fighter=mp.fighter;
    arena_host=(uintptr_t)fighters[0];
    arena_partner=(uintptr_t)fighters[1];
    memcpy(fighters[1]+0x670,(float[]){80.f},4);
    wr64(arena_host+0xdc8,(uintptr_t)lock);
    wr32(arena_host+0x184,724);
    memcpy(fighters[0]+0x68c,&away,4);
    pc_arena=sora_facing_fixture=1;
    mp_until=1000;
    mp.fighter=MP_SORA;
    host_defense.actor=arena_host;
    u32 previous_room=rd16((uintptr_t)room);
    wr16((uintptr_t)room,mp_places[mp.arena]);

    memcpy(fighters[0]+0x19c,&phase,4);
    assert(mp_stock_pad_filter(0x2000,1)==0x2000);
    memcpy(&yaw,fighters[0]+0x68c,4);
    assert(yaw==away);
    phase=23.f;
    memcpy(fighters[0]+0x19c,&phase,4);
    assert(mp_stock_pad_filter(0x2000,1)==0x2000);
    memcpy(&yaw,fighters[0]+0x68c,4);
    assert(yaw==away);
    assert(mp_stock_pad_filter(0,1)==0);
    assert(mp_stock_pad_filter(0x2000,1)==0x2000);
    memcpy(&yaw,fighters[0]+0x68c,4);
    assert(fabsf(yaw-toward)<0.001f);

    memcpy(fighters[0]+0x68c,&away,4);
    assert(mp_stock_pad_filter(0,1)==0);
    assert(mp_stock_pad_filter(0x2400,1)==0x2400);
    memcpy(&yaw,fighters[0]+0x68c,4);
    assert(yaw==away);
    assert(mp_stock_pad_filter(0,1)==0);
    assert(mp_stock_pad_filter(0x2100,1)==0);
    memcpy(&yaw,fighters[0]+0x68c,4);
    assert(yaw==away);

    wr32(arena_host+0x184,728);
    phase=12.f;
    memcpy(fighters[0]+0x19c,&phase,4);
    mp_pc_sora_host_facing(arena_host,0);
    memcpy(&yaw,fighters[0]+0x68c,4);
    assert(yaw==away);
    phase=0.f;
    memcpy(fighters[0]+0x19c,&phase,4);
    lock[1]=0x80001234;
    mp_pc_sora_host_facing(arena_host,0);
    memcpy(&yaw,fighters[0]+0x68c,4);
    assert(yaw==away);
    lock[1]=0x8000abcd;
    practice=1;
    mp_pc_sora_host_facing(arena_host,0);
    memcpy(&yaw,fighters[0]+0x68c,4);
    assert(yaw==away);
    practice=0;
    mp_pc_sora_host_facing(arena_host,0);
    memcpy(&yaw,fighters[0]+0x68c,4);
    assert(fabsf(yaw-toward)<0.001f);

    wr16((uintptr_t)room,previous_room);
    mp_reset_host_defense();
    pc_arena=sora_facing_fixture=0;
    arena_host=arena_partner=mp_until=0;
    mp.fighter=previous_fighter;
}

static void test_axel_guest_air_link_row(void){
    unsigned char owner[0x920]={0},blade[0x920]={0},table[8+2*48]={0};
    u32 blade_type=0x872;
    int previous_partner=mp_partner;
    arena_partner=(uintptr_t)owner;
    uintptr_t source=(uintptr_t)blade;
    wr64(arena_partner+0x8b8,source+0x7b0);
    wr32(arena_partner+0x184,205);
    wr64(source+0x918,(uintptr_t)&blade_type);
    wr32(source+0x6a0,0x8000abcd);
    test_attack_table=(uintptr_t)table;
    wr32(test_attack_table+4,2);
    uintptr_t row=test_attack_table+8,alternate=row+48;
    wr16(row+2,431);
    wr8(row+37,1);
    wr16(alternate+2,431);
    wr8(alternate+37,2);
    wr16(alternate+6,100);
    pc_arena=1;
    mp_until=1000;
    mp_partner=2;
    mp_update_guest_blade(arena_partner);
    assert(mp_pc_axel_air_link_row(source,row)==alternate);

    assert(mp_pc_axel_air_link_row(arena_partner,row)==row);
    assert(mp_pc_axel_air_link_row(source,alternate)==alternate);
    wr32(arena_partner+0x184,202);
    assert(mp_pc_axel_air_link_row(source,row)==row);
    wr32(arena_partner+0x184,205);
    wr32(test_attack_table+4,1);
    assert(mp_pc_axel_air_link_row(source,row)==row);
    wr32(test_attack_table+4,2);
    practice=1;
    assert(mp_pc_axel_air_link_row(source,row)==row);
    practice=0;
    mp_joined=1;
    assert(mp_pc_axel_air_link_row(source,row)==row);
    mp_joined=0;

    mp_release_guest_blade();
    arena_partner=mp_until=test_attack_table=0;
    pc_arena=0;
    mp_partner=previous_partner;
}

static void test_roxas_aerial_grounded_row(void){
    _Alignas(16) unsigned char player[0xd70]={0},right[16],left[16],opponent[0x190]={0},cpu[0x190]={0};
    _Alignas(16) unsigned char table[8+4*48]={0},shared[4*48],outside[48];
    u32 entry=0x54;
    typeof(mp) previous=mp;
    int previous_look=appearance;
    arena_host=(uintptr_t)player;
    arena_partner=(uintptr_t)opponent;
    wr64(arena_host+0x918,(uintptr_t)&entry);
    wr64(arena_host+0xd60,(uintptr_t)right);
    wr64(arena_host+0xd68,(uintptr_t)left);
    test_attack_table=(uintptr_t)table;
    wr32(test_attack_table+4,4);
    uintptr_t rows=test_attack_table+8,row133=rows,row199=rows+48,row201=rows+96,row202=rows+144;
    for(int i=0;i<4*48;i++) table[8+i]=(unsigned char)(i*7+1);
    const unsigned ids[]={133,199,201,202};
    for(int i=0;i<4;i++){
        uintptr_t row=rows+48*i;
        wr16(row+2,ids[i]);
        /* Effect 0 here (the shipped rows have 1), so the copies must set it themselves. */
        wr8(row+10,4); wr8(row+11,0); wr16(row+12,10); wr16(row+14,0);
    }
    memcpy(outside,(void *)row201,48);
    memcpy(shared,(void *)rows,sizeof shared);
    pc_arena=1; mp_until=1000; mp.fighter=0; appearance=0;
#define SAME_EXCEPT_REACTION(copy,row) (!memcmp((void *)(copy),(void *)(row),10) && \
        !memcmp((void *)((copy)+14),(void *)((row)+14),34))
#define REACTS(copy,reaction,knockback) (rd8((copy)+10)==(reaction) && rd8((copy)+11)==1 && rd16((copy)+12)==(knockback))

    /* With every handle slot taken, 4ad240 would give the block slot 0's segment: the block is
     * refused once and 199 and 201 keep the shared rows, with no second try. */
    assert(!roxas_aerial_block && !roxas_aerial_refused);
    handle_table_full=1;
    unsigned encodes=handle_encodes;
    assert(mp_pc_roxas_aerial_row(arena_host,row201)==row201 && !roxas_aerial_block && roxas_aerial_refused);
    assert(handle_encodes>encodes);
    encodes=handle_encodes;
    assert(mp_pc_roxas_aerial_row(arena_host,row199)==row199 && handle_encodes==encodes);
    assert(!memcmp((void *)rows,shared,sizeof shared));
    handle_table_full=0; roxas_aerial_refused=0;
    /* A block across a 32 MiB boundary needs both segments: a refused handle for either its
     * first or its last byte refuses the block. */
    for(unsigned end=1;end<=2;end++){
        handle_refused_encode=handle_encodes+end;
        assert(mp_pc_roxas_aerial_row(arena_host,row201)==row201 && !roxas_aerial_block && roxas_aerial_refused);
        roxas_aerial_refused=0;
    }
    handle_refused_encode=0;
    /* With no block, no row is a private copy, so party_ctor leaves every attack group alone. */
    assert(!mp_pc_roxas_aerial_copy(row201) && !mp_pc_roxas_aerial_copy(row199) && !mp_pc_roxas_aerial_copy(0));

    /* Grounded opponent: the story's Donald values, on a private copy. */
    uintptr_t ground=mp_pc_roxas_aerial_row(arena_host,row201);
    assert(ground!=row201 && REACTS(ground,3,50) && SAME_EXCEPT_REACTION(ground,row201));
    /* The four copies share one heap block, and a hit's handle for them decodes back. */
    uintptr_t block=roxas_aerial_block;
    assert(block && ground==block+96 && call4(0x4ad270,call4(0x4ad240,ground,0,0,0),0,0,0)==ground);
    /* Airborne opponent: the table's own values, still private so each contact can pick again. */
    wr32(arena_partner+0x18c,0x40);
    uintptr_t air=mp_pc_roxas_aerial_row(arena_host,row201);
    assert(air!=row201 && air!=ground && REACTS(air,4,10) && SAME_EXCEPT_REACTION(air,row201));
    /* The weapons' contacts count; 199 gets its own pair. */
    wr32(arena_partner+0x18c,0);
    uintptr_t ground199=mp_pc_roxas_aerial_row((uintptr_t)right,row199);
    assert(ground199!=row199 && ground199!=ground && REACTS(ground199,3,50) && SAME_EXCEPT_REACTION(ground199,row199));
    wr32(arena_partner+0x18c,0x40);
    uintptr_t air199=mp_pc_roxas_aerial_row((uintptr_t)left,row199);
    assert(air199!=row199 && air199!=ground199 && REACTS(air199,4,10) && SAME_EXCEPT_REACTION(air199,row199));
    wr32(arena_partner+0x18c,0);
    assert(!memcmp((void *)rows,shared,sizeof shared));
    assert(roxas_aerial_block==block && air==block+144 && ground199==block && air199==block+48);
    /* The four copies, and only they, are private copies: an attack built on one gets group 0xff (look.c party_ctor). */
    assert(mp_pc_roxas_aerial_copy(ground) && mp_pc_roxas_aerial_copy(air) &&
           mp_pc_roxas_aerial_copy(ground199) && mp_pc_roxas_aerial_copy(air199));
    assert(!mp_pc_roxas_aerial_copy(row201) && !mp_pc_roxas_aerial_copy(row199) && !mp_pc_roxas_aerial_copy(row133) &&
           !mp_pc_roxas_aerial_copy((uintptr_t)outside) && !mp_pc_roxas_aerial_copy(0) &&
           !mp_pc_roxas_aerial_copy(ground+4) && !mp_pc_roxas_aerial_copy(block-48) &&
           !mp_pc_roxas_aerial_copy(block+4*48));

    /* Each contact picks by the opponent's state at that moment. */
    assert(mp_pc_roxas_aerial_contact(ground)==ground && mp_pc_roxas_aerial_contact(air)==ground);
    wr32(arena_partner+0x18c,0x40);
    assert(mp_pc_roxas_aerial_contact(ground)==air && mp_pc_roxas_aerial_contact(air)==air);
    assert(mp_pc_roxas_aerial_contact(ground199)==air199);
    wr32(arena_partner+0x18c,0);
    assert(mp_pc_roxas_aerial_contact(air199)==ground199);
    assert(!mp_pc_roxas_aerial_contact(row201) && !mp_pc_roxas_aerial_contact(row199) &&
           !mp_pc_roxas_aerial_contact(row133) && !mp_pc_roxas_aerial_contact(0));
    assert(!mp_pc_roxas_aerial_contact(ground+4) && !mp_pc_roxas_aerial_contact(block-48) &&
           !mp_pc_roxas_aerial_contact(block+4*48));
    /* On Windows the engine's airborne test (3ba9a0) also counts, as practice_airborne reads it. */
    unsigned queries=airborne_queries;
    airborne_fighter=arena_partner;
    assert(mp_pc_roxas_aerial_row(arena_host,row201)==air && airborne_queries>queries);
    assert(mp_pc_roxas_aerial_contact(ground199)==air199);
    airborne_fighter=0;
    assert(mp_pc_roxas_aerial_contact(air)==ground && mp_pc_roxas_aerial_contact(air199)==ground199);

    /* Only 199 and 201, only shared table rows, only single rows. */
    assert(mp_pc_roxas_aerial_row(arena_host,row133)==row133);
    assert(mp_pc_roxas_aerial_row(arena_host,row202)==row202);
    assert(mp_pc_roxas_aerial_row(arena_host,(uintptr_t)outside)==(uintptr_t)outside);
    assert(mp_pc_roxas_aerial_row(arena_host,ground)==ground && mp_pc_roxas_aerial_row(arena_host,air)==air);
    assert(mp_pc_roxas_aerial_row(arena_host,row201+4)==row201+4);
    wr16(row201+6,201);            /* even where the misaligned id field reads 201 */
    assert(mp_pc_roxas_aerial_row(arena_host,row201+4)==row201+4);
    memcpy((void *)row201,shared+96,48);
    wr32(test_attack_table+4,2);   /* 201 past the table's end, as the form half is */
    assert(mp_pc_roxas_aerial_row(arena_host,row201)==row201);
    wr32(test_attack_table+4,4);
    wr16(row202+2,201);            /* a following 201 variant keeps the game's walk */
    assert(mp_pc_roxas_aerial_row(arena_host,row201)!=row201);   /* another SubId is not a variant */
    wr8(row202+1,rd8(row201+1));
    assert(mp_pc_roxas_aerial_row(arena_host,row201)==row201);
    memcpy((void *)row202,shared+144,48);

    /* The CPU, the guest and its companion rig keep the shared rows; so does any other object. */
    assert(mp_pc_roxas_aerial_row(arena_partner,row201)==row201);
    assert(mp_pc_roxas_aerial_row((uintptr_t)cpu,row199)==row199);
    assert(mp_pc_roxas_aerial_row(0,row201)==row201);
    /* Other fighters on the player rig, Sora first, and the other looks. The fighter gate holds under the
     * Roxas HD look (4) too: those fighters get the shared rows (so no group 0xff), and a copy picked at
     * contact goes back to the shared row. */
    int fighters[]={MP_SORA,1,2,MP_KAIRI,MP_RIKU,SOLO_ROXAS};
    const int fighter_looks[]={0,4};
    for(unsigned l=0;l<sizeof fighter_looks/sizeof *fighter_looks;l++){
        appearance=fighter_looks[l];
        for(unsigned i=0;i<sizeof fighters/sizeof *fighters;i++){
            mp.fighter=fighters[i];
            uintptr_t built201=mp_pc_roxas_aerial_row(arena_host,row201),built199=mp_pc_roxas_aerial_row(arena_host,row199);
            assert(built201==row201 && built199==row199);
            assert(!mp_pc_roxas_aerial_copy(built201) && !mp_pc_roxas_aerial_copy(built199));
            assert(mp_pc_roxas_aerial_contact(air)==row201 && mp_pc_roxas_aerial_contact(ground199)==row199);
        }
        mp.fighter=0;
        assert(mp_pc_roxas_aerial_copy(mp_pc_roxas_aerial_row(arena_host,row201)));
    }
    appearance=0;
    mp.fighter=0;
    /* The Roxas HD look (4) is Roxas too, as native accepts it; Xion, Hooded, Axel and Kairi are not. */
    for(int look=1;look<6;look++){
        appearance=look;
        uintptr_t expected=look==4?ground:row201;
        assert(mp_pc_roxas_aerial_row(arena_host,row201)==expected && mp_pc_roxas_aerial_contact(air)==expected);
    }
    appearance=0;
    /* Drive forms read the form half instead. */
    entry=0xa10;
    assert(mp_pc_roxas_aerial_row(arena_host,row201)==row201);
    entry=0xa1d;
    assert(mp_pc_roxas_aerial_row(arena_host,row201)==row201);
    entry=0x54;

    /* Outside an authoritative Arena round nothing changes, and a copy already made goes back
     * to the shared row instead of to the variant walk. */
    int *gates[]={&pc_arena,&mp_joined,&mp_departure,&mp_outcome};
    int closed[]={0,1,1,2};
    for(unsigned i=0;i<sizeof gates/sizeof *gates;i++){
        int open=*gates[i];
        *gates[i]=closed[i];
        assert(mp_pc_roxas_aerial_row(arena_host,row201)==row201);
        assert(mp_pc_roxas_aerial_contact(ground)==row201 && mp_pc_roxas_aerial_contact(air199)==row199);
        *gates[i]=open;
    }
    mp_until=0;
    assert(mp_pc_roxas_aerial_row(arena_host,row201)==row201 && mp_pc_roxas_aerial_contact(air)==row201);
    test_attack_table=0;
    assert(mp_pc_roxas_aerial_contact(air)==air);   /* no table: the copy itself, never 0 */
    test_attack_table=(uintptr_t)table;
    mp_until=1000;

    /* A shared row left with the story's values (Donald writes 03 01 32 00 at +10) is forced back
     * for an airborne opponent; the copies follow the row's other bytes and the row is not written. */
    wr8(row201+10,3); wr8(row201+11,1); wr16(row201+12,50);
    wr16(row201+6,77);
    unsigned char stale[48];
    memcpy(stale,(void *)row201,48);
    wr32(arena_partner+0x18c,0x40);
    assert(mp_pc_roxas_aerial_row(arena_host,row201)==air && REACTS(air,4,10) && rd16(air+6)==77);
    wr32(arena_partner+0x18c,0);
    assert(mp_pc_roxas_aerial_row(arena_host,row201)==ground && REACTS(ground,3,50) && rd16(ground+6)==77);
    assert(!memcmp((void *)row201,stale,48));
    memcpy((void *)row201,shared+96,48);

    /* No opponent loaded: the grounded copy, as the story's AI does with no target. */
    arena_partner=0;
    assert(mp_pc_roxas_aerial_row(arena_host,row201)==ground);
    /* Practice, the Combo Dummy, Air Reset and the Gauntlet read the practice CPU, then the
     * Gauntlet partner when the CPU is gone. */
    arena_partner=(uintptr_t)opponent;
    wr32(arena_partner+0x18c,0x40);
    practice=1; practice_cpu=(uintptr_t)cpu;
    assert(mp_pc_roxas_aerial_row(arena_host,row201)==ground);
    wr32((uintptr_t)cpu+0x18c,0x40);
    assert(mp_pc_roxas_aerial_contact(ground)==air);
    /* A practice CPU that stopped being live keeps its old pointer. Neither its state word nor
     * 3ba9a0 is read (airborne_query asserts a live fighter); it counts as no opponent. */
    stale_fighter=(uintptr_t)cpu;
    assert(mp_pc_roxas_aerial_row(arena_host,row201)==ground && mp_pc_roxas_aerial_contact(air)==ground);
    wr32((uintptr_t)cpu+0x18c,0);
    airborne_fighter=(uintptr_t)cpu;
    queries=airborne_queries;
    assert(mp_pc_roxas_aerial_contact(air)==ground && airborne_queries==queries);
    stale_fighter=0;
    assert(mp_pc_roxas_aerial_contact(ground)==air && airborne_queries>queries);
    airborne_fighter=0;
    wr32((uintptr_t)cpu+0x18c,0x40);
    /* The Gauntlet finale with both bosses standing: the first boss's state picks every contact,
     * including one on the airborne second boss (BUILD.md). */
    gauntlet_stage=3; gauntlet_partner=(uintptr_t)opponent;
    wr32((uintptr_t)cpu+0x18c,0);
    assert(mp_pc_roxas_aerial_contact(air)==ground);
    wr32(gauntlet_partner+0x18c,0);
    wr32((uintptr_t)cpu+0x18c,0x40);
    assert(mp_pc_roxas_aerial_contact(ground)==air);
    /* Once the first boss falls, the second boss picks. A fallen partner is not read either. */
    wr32(arena_partner+0x18c,0x40);
    practice_cpu=0;
    assert(mp_pc_roxas_aerial_row(arena_host,row199)==air199);
    wr32(arena_partner+0x18c,0);
    assert(mp_pc_roxas_aerial_contact(air199)==ground199);
    wr32(arena_partner+0x18c,0x40);
    stale_fighter=gauntlet_partner;
    assert(mp_pc_roxas_aerial_contact(air199)==ground199);
    stale_fighter=0;
    wr32(arena_partner+0x18c,0);
    gauntlet_stage=0; gauntlet_partner=0; practice=0;
    assert(!memcmp((void *)rows,shared,sizeof shared));
#undef SAME_EXCEPT_REACTION
#undef REACTS

    arena_host=arena_partner=mp_until=test_attack_table=0;
    pc_arena=0;
    mp=previous;
    appearance=previous_look;
    puts("Arena Roxas 199/201 on a grounded opponent: private reaction 3, knockback 50 per contact; airborne 4, 10 "
         "by the state flag or 3ba9a0 on a live opponent; one heap block with a working handle, refused when the "
         "table is full; Roxas and Roxas HD looks; only the four copies count for group 0xff; shared rows, other attacks, "
         "fighters (also under the HD look), looks, rigs and seats unchanged");
}

static void test_combo_dummy_guard_response(void){
    unsigned char body[2][0xe00]={{0}};
    unsigned sheets[2][2]={{360,360},{360,360}};
    uintptr_t actors[]={(uintptr_t)body[0],(uintptr_t)body[1]};
    uintptr_t gauges[]={(uintptr_t)sheets[0],(uintptr_t)sheets[1]};
    typeof(mp) previous=mp;
    for(int i=0;i<2;i++) wr64(actors[i]+0x5c0,gauges[i]);
    arena_host=actors[0]; arena_partner=practice_cpu=actors[1];
    pc_arena=practice=1;
    mp=(typeof(mp)){.screen=MP_OPTIONS,.fighter=1,.cpu=2};
    char label[32];
    mp_label(0,label,sizeof label);
    assert(!strcmp(label,"CPU  Combo Dummy"));
    mp_select(0);
    mp_label(0,label,sizeof label);
    assert(!mp.level && !strcmp(label,"CPU  Dummy Guard"));
    mp_pc_round(1000);

    assert(mp_pc_hit(actors[0],gauges[1],0,6,0)==6);
    ++combat_tick;
    wr32(actors[1]+0x18c,0x40);
    assert(mp_pc_hit(actors[0],gauges[1],0,5,0)==5);
    ++combat_tick;
    wr32(actors[1]+0x18c,4);
    wr32(actors[1]+0x184,13);
    assert(mp_pc_hit(actors[0],gauges[1],0,12,0)==12);
    assert(mp_life[1]==337);
    wr32(actors[1]+0x184,0);
    ++combat_tick;
    assert(mp_pc_hit(actors[0],gauges[1],0,7,0)==0);
    assert(mp_pc_hit(actors[0],gauges[1],0,7,0)==0 && mp_life[1]==360);
    combat_tick+=7;
    assert(mp_pc_hit(actors[0],gauges[1],0,7,0)==0);
    ++combat_tick;
    assert(mp_pc_hit(actors[0],gauges[1],0,7,0)==7 && mp_life[1]==353);

    mp_next_round();
    mp_pc_round(2000);
    assert(mp_pc_hit(actors[0],gauges[1],0,7,0)==7);
    mp=previous;
    mp_next_round();
    arena_host=arena_partner=practice_cpu=pc_arena=practice=0;
    puts("Combo Dummy Guard allowed the combo, blocked after recovery and reset for the next attempt.");
}

static void test_combo_dummy_reversal_response(void){
    unsigned char body[2][0xe00]={{0}};
    unsigned sheets[2][2]={{360,360},{360,360}};
    uintptr_t actors[]={(uintptr_t)body[0],(uintptr_t)body[1]};
    uintptr_t gauges[]={(uintptr_t)sheets[0],(uintptr_t)sheets[1]};
    typeof(mp) previous=mp;
    for(int i=0;i<2;i++) wr64(actors[i]+0x5c0,gauges[i]);
    arena_host=actors[0]; arena_partner=practice_cpu=actors[1];
    pc_arena=practice=1;
    mp=(typeof(mp)){.screen=MP_OPTIONS,.fighter=1,.cpu=2};
    mp_select(0);
    mp_select(0);
    assert(!mp.level && mp.dummy_response==DUMMY_REVERSAL);
    mp_pc_round(1000);
    memcpy(body[1]+0x670,(float[]){100.f},sizeof(float));
    assert(mp_pc_hit(actors[0],gauges[1],0,6,0)==6);
    ++combat_tick;
    wr32(actors[1]+0x18c,4);
    assert(!mp_pc_hit(actors[0],gauges[1],0,6,0));
    float delta[3]={0,4,0};
    assert(mp_pc_defense_delta(actors[1],(uintptr_t)delta));
    assert(fabsf(delta[0])<0.01f && delta[1]==4 && delta[2]<-8.9f);
    mp.dummy_response=DUMMY_PASSIVE;
    assert(!mp_pc_defense_delta(actors[1],(uintptr_t)delta));
    mp.dummy_response=DUMMY_REVERSAL;
    memcpy(body[1]+0x678,(float[]){-9.f},sizeof(float));
    assert(mp_pc_defense_delta(actors[1],(uintptr_t)delta) && fabsf(delta[2])<0.01f);
    combat_tick+=11;
    assert(!mp_pc_hit(actors[0],gauges[1],0,6,0));
    ++combat_tick;
    assert(!mp_pc_defense_delta(actors[1],(uintptr_t)delta));
    assert(mp_pc_hit(actors[0],gauges[1],0,6,0)==6);
    ++combat_tick;
    memcpy(body[0]+0x670,(float[]){INFINITY},sizeof(float));
    assert(mp_pc_hit(actors[0],gauges[1],0,6,0)==6);
    assert(!mp_pc_defense_delta(actors[1],(uintptr_t)delta));
    memset(body[0]+0x670,0,sizeof(float));
    puts("Combo Dummy Reversal sidestepped for 12 frames and stopped at expiry.");

    mp_select(0);
    assert(!mp.level && mp.dummy_response==DUMMY_MIXED);
    mp_next_round();
    mp_pc_round(2000);
    int reversals=0;
    for(int repeat=0;repeat<2;repeat++){
        assert(mp_pc_hit(actors[0],gauges[1],0,6,0)==6);
        ++combat_tick;
        assert(!mp_pc_hit(actors[0],gauges[1],0,6,0));
        reversals+=dummy_defense.reversing;
        combat_tick+=ARENA_REVERSAL_FRAMES;
        dummy_defense.reversing=0; /* The active-frame hook releases the expired pose. */
    }
    assert(reversals==1 && !dummy_mixed_next);

    mp_select(0);
    assert(!mp.level && mp.dummy_response==DUMMY_RECOVERY_GUARD);
    mp_next_round();
    mp_pc_round(3000);
    assert(mp_pc_hit(actors[0],gauges[1],0,6,0)==6);
    ++combat_tick;
    practice_dummy_recovery(actors[1]);
    assert(dummy_defense.until==combat_tick+ARENA_GUARD_FRAMES);
    assert(!mp_pc_hit(actors[0],gauges[1],0,6,0));
    assert(!mp_pc_hit(actors[0],gauges[1],0,6,0));
    ++combat_tick;
    assert(mp_pc_hit(actors[0],gauges[1],0,6,0)==6);
    ++combat_tick;
    practice_dummy_recovery(actors[1]);
    combat_tick+=ARENA_GUARD_FRAMES;
    assert(mp_pc_hit(actors[0],gauges[1],0,6,0)==6);

    mp_select(0);
    assert(mp.level==1 && mp.dummy_response==DUMMY_PASSIVE);
    mp_next_round();
    mp=previous;
    arena_host=arena_partner=practice_cpu=pc_arena=practice=0;
    puts("Combo Dummy Mixed covered both responses and Recovery Guard expired from the recovery frame.");
}

static void test_versus_close_guard_recoil(void){
    unsigned char body[2][0xe00]={{0}};
    unsigned sheets[2][2]={{360,360},{360,360}};
    uintptr_t actors[]={(uintptr_t)body[0],(uintptr_t)body[1]};
    uintptr_t gauges[]={(uintptr_t)sheets[0],(uintptr_t)sheets[1]};
    typeof(mp) previous=mp;
    arena_host=actors[0]; arena_partner=actors[1];
    for(int i=0;i<2;i++) wr64(actors[i]+0x5c0,gauges[i]);
    pc_arena=1;
    mp=(typeof(mp)){.hp=LONG_DUEL_HP_INDEX,.fighter=0};
    mp_partner=1;
    unsigned char spell[16]={0};
    spell[5]=1;
    for(int attacker=0;attacker<2;attacker++){
        int defender=1-attacker;
        unsigned *guard=defender?&guard_window:&host_defense.guard;
        mp_until=0;
        mp_pc_round(500);
        host_defense.actor=actors[0];
        memcpy(body[1]+0x670,(float[]){300.f},sizeof(float));
        *guard=8;
        assert(!mp_pc_hit(actors[attacker],gauges[defender],(uintptr_t)spell,17,0));
        *guard=0;
        assert(mp_pc_hit(actors[attacker],gauges[defender],0,17,0)==17);
        memcpy(body[1]+0x670,(float[]){240.f},sizeof(float));
        unsigned *reversal=defender?&reversal_window:&host_defense.reversal;
        *reversal=8;
        assert(!mp_pc_hit(actors[attacker],gauges[defender],0,17,0));
        assert(!mp_pc_guard_recoiling(attacker));
        *reversal=0;
        *guard=8;
        assert(!mp_pc_hit(actors[attacker],gauges[defender],0,17,0));
        *guard=0;
        assert(!mp_pc_hit(actors[attacker],gauges[defender],0,17,0));
        if(!attacker){
            assert(!mp_stock_pad_filter(0x2000,1));
            assert(!mp_stock_pad_filter(0,1));
        }
        for(unsigned i=0;i<11;i++) mp_pc_combat_tick(actors[0],actors[1]);
        mp_round_clock(600,0);
        for(unsigned i=0;i<30;i++) mp_pc_combat_tick(actors[0],actors[1]);
        mp_round_clock(900,1);
        assert(!mp_pc_hit(actors[attacker],gauges[defender],0,17,0));
        if(!attacker){
            assert(!mp_stock_pad_filter(0,1)); /* The pause dropped the first tap. */
            assert(!mp_stock_pad_filter(0xa000,1)); /* Square plus a fresh Attack. */
            assert(!mp_stock_pad_filter(0,1));
        }
        mp_pc_combat_tick(actors[0],actors[1]);
        if(!attacker){
            wr32(actors[0]+0x184,612);
            assert(!mp_stock_pad_filter(0,1));
            mp_pc_combat_tick(actors[0],actors[1]);
            wr32(actors[0]+0x184,13);
            assert(!mp_stock_pad_filter(0,1));
            mp_pc_combat_tick(actors[0],actors[1]);
            wr32(actors[0]+0x184,0);
            assert(mp_stock_pad_filter(0,1)==0x2000);
            mp_pc_combat_tick(actors[0],actors[1]);
            assert(mp_stock_pad_filter(0,1)==0x2000);
            mp_pc_combat_tick(actors[0],actors[1]);
            assert(!mp_stock_pad_filter(0,1));
        }
        assert(mp_pc_hit(actors[attacker],gauges[defender],0,17,0)==17);
        assert(mp_pc_wire_hp(defender)==326);
    }
    mp=previous; mp_partner=-1;
    arena_host=arena_partner=pc_arena=mp_until=mp_round=0;
    mp_reset_host_defense();
    puts("Close Guard prevented new contacts for 12 active Versus frames in both seats, including a relay pause.");
}

static void test_advanced_practice_damage(void){
    unsigned char body[2][0xe00]={{0}},attack[48]={0};
    unsigned sheets[2][2]={{360,360},{360,360}};
    uintptr_t actors[]={(uintptr_t)body[0],(uintptr_t)body[1]};
    uintptr_t gauges[]={(uintptr_t)sheets[0],(uintptr_t)sheets[1]};
    typeof(mp) previous=mp;
    for(int i=0;i<2;i++) wr64(actors[i]+0x5c0,gauges[i]);
    arena_host=actors[0]; arena_partner=practice_cpu=actors[1];
    pc_arena=practice=1;
    mp=(typeof(mp)){.fighter=1,.cpu=2,.level=PRACTICE_EXPERT};
    mp_pc_round(1000);
    for(int level=PRACTICE_EXPERT;level<=PRACTICE_MASTER;level++){
        mp.level=level;
        for(int side=0;side<2;side++){
            int other=1-side, hp=mp_life[other];
            attack[5]=0;
            wr16((uintptr_t)attack+6,60);
            assert(mp_pc_hit(actors[side],gauges[other],(uintptr_t)attack,21,0)==4);
            assert(mp_life[other]==hp-4);
            assert(!mp_pc_hit(actors[side],gauges[other],(uintptr_t)attack,0,0));
            wr16((uintptr_t)attack+6,300);
            assert(mp_pc_hit(actors[side],gauges[other],(uintptr_t)attack,30,0)==12);
            attack[5]=1;
            assert(mp_pc_hit(actors[side],gauges[other],(uintptr_t)attack,30,0)==18);
            assert(mp_pc_hit(actors[side],gauges[other],(uintptr_t)attack,30,1)==30);
            assert(mp_life[other]==hp-34);
        }
    }
    mp.level=PRACTICE_HARD;
    attack[5]=0;
    wr16((uintptr_t)attack+6,60);
    assert(mp_pc_hit(actors[0],gauges[1],(uintptr_t)attack,21,0)==21);
    mp=previous;
    mp_next_round();
    arena_host=arena_partner=practice_cpu=pc_arena=practice=0;
    puts("Advanced Practice used shared Arena damage in both directions and kept the legacy Hard score.");
}

static void test_advanced_practice_guard_recoil(void){
    unsigned char body[2][0xe00]={{0}},spell[16]={0};
    unsigned sheets[2][2]={{360,360},{360,360}};
    uintptr_t actors[]={(uintptr_t)body[0],(uintptr_t)body[1]};
    uintptr_t gauges[]={(uintptr_t)sheets[0],(uintptr_t)sheets[1]};
    typeof(mp) previous=mp;
    for(int i=0;i<2;i++) wr64(actors[i]+0x5c0,gauges[i]);
    arena_host=actors[0]; arena_partner=practice_cpu=actors[1];
    pc_arena=practice=1;
    mp=(typeof(mp)){.fighter=1,.cpu=2,.practice_time=1};
    spell[5]=1;
    for(int level=PRACTICE_HARD;level<=PRACTICE_MASTER;level++){
        mp.level=level;
        for(int side=0;side<2;side++){
            int other=1-side;
            mp_until=0;
            mp_pc_round(500);
            host_defense.actor=actors[0];
            unsigned *guard=other?&guard_window:&host_defense.guard;
            unsigned *reversal=other?&reversal_window:&host_defense.reversal;
            memcpy(body[1]+0x670,(float[]){300.f},sizeof(float));
            *guard=8;
            assert(!mp_pc_hit(actors[side],gauges[other],(uintptr_t)spell,17,0));
            assert(!mp_pc_guard_recoiling(side));
            memcpy(body[1]+0x670,(float[]){240.f},sizeof(float));
            *guard=0;
            *reversal=8;
            assert(!mp_pc_hit(actors[side],gauges[other],0,17,0));
            assert(!mp_pc_guard_recoiling(side));
            *reversal=0;
            *guard=8;
            assert(!mp_pc_hit(actors[side],gauges[other],0,17,0));
            if(level==PRACTICE_HARD){
                assert(!mp_pc_guard_recoiling(side));
                continue;
            }
            assert(mp_pc_guard_recoiling(side));
            *guard=0;
            for(int tick=0;tick<11;tick++) mp_pc_combat_tick(actors[0],actors[1]);
            mp_round_clock(600,0);
            mp_pc_combat_tick(actors[0],actors[1]);
            mp_round_clock(900,1);
            assert(!mp_pc_hit(actors[side],gauges[other],0,17,0) && mp_life[other]==360);
            if(!side){
                assert(!mp_stock_pad_filter(0x2000,1));
                assert(!mp_stock_pad_filter(0,1));
            }
            mp_pc_combat_tick(actors[0],actors[1]);
            assert(!mp_pc_guard_recoiling(side));
            assert(mp_pc_hit(actors[side],gauges[other],0,17,0)==17);
            if(!side) assert(mp_stock_pad_filter(0,1)==0x2000);
        }
    }
    mp=previous;
    mp_next_round();
    arena_host=arena_partner=practice_cpu=pc_arena=practice=0;
    puts("Expert and Master close Guard locked both attackers for 12 active frames and released the buffered stock Attack.");
}

int main(void) {
    test_advanced_practice_damage();
    test_advanced_practice_guard_recoil();
    test_combo_dummy_guard_response();
    test_combo_dummy_reversal_response();
    test_versus_close_guard_recoil();
    test_native_versus_damage();
    test_sora_host_aerial_facing();
    test_axel_guest_air_link_row();
    test_roxas_aerial_grounded_row();
    char err[128];
    assert(rmc_config_load(NULL, err, sizeof err));
    if (getenv("RMC_EDITION_TEST")) {
        active=active_list=(u64)menu;
        wr64(active+0x28,(u64)slots);
        for (int i=0;i<4;i++) slots[i]=widgets[i];
        friends_save=1;
        enter(MORE,0);
        select_row(3);
        if (RMC_ROXAS_ONLY) {
            assert(page==HOME);
            select_row(0);
            assert(page==ROXAS_COSTUME && rd16(active+4)==3);
            enter(DISPLAY,0);
            assert(rd16(active+4)==1);
            enter(GAMEPLAY,0);
            assert(rd16(active+4)==3);
            roxas_menu_path();
        } else {
            assert(page==NETWORK);
            select_row(2);
            assert(friends_network_mode==2);
            select_row(0);
            assert(!friends_network_mode);
            select_row(1);
            assert(friends_network_mode==1);
        }
        test_four_rows();
        puts("Settings edition routes passed");
        return 0;
    }
    test_gauntlet(0);
    test_gauntlet(1);
    test_solo_riku();
    test_arena_item_healing();
    if(RMC_ROXAS_ONLY){
        roxas_menu_path();
        test_four_rows();
    }else menu_path();
    test_names();
    test_tutorial();
    test_camp_draw();
    test_hud_order();
    test_versus_rematch_mp();
    test_critical_round();
    test_station_versus();
    test_drive_access();
    test_axel_weapon_modes();
    if(RMC_ROXAS_ONLY) puts("Roxas settings routes, shared combat, message control codes and tutorial HP passed");
    else {
        puts("Native settings routes, field and save-point pickers, persistence errors, message control codes and tutorial HP passed");
        puts("Axel: the Character page's fourth row, its Keyblade / Chakrams switch, the title artwork rule and the name in texts passed");
    }
}
