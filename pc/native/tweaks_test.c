/* Host tests execute native C against synthetic records. */
#include "tweaks_game.h"
#include <assert.h>

static u8 layout_name[32];
static u8 (*predicate)(u32);
static u32 (*mask)(void), (*header_icon)(void);
/* The motion hooks take (record, context) plus the game's xmm2, in the game's calling convention (GAME_ABI). */
typedef u64(GAME_ABI *Motion)(u64 record, u64 context, float game_xmm2);
static Motion range_hook, frame_hook;
static u64(GAME_ABI *map_event)(u64, u64, u64, u64);
static unsigned forwards;
static u64 forward_record, forward_context;
static float forward_xmm2;
static u64 GAME_ABI motion_forward(u64 record, u64 context, float game_xmm2) {
    assert(record == forward_record && context == forward_context);
    forward_xmm2 = game_xmm2;
    return ++forwards;
}
/* Engine 0x409b00 stand-in, in assembly so it records the registers the engine reads (rdx = actor, xmm2 = height) and the
 * unused xmm0, whatever prototype the caller used. */
unsigned jump_count;
u64 jump_rdx, jump_xmm0;
u32 jump_xmm2;
void jump_registers(void);
__asm__(".pushsection .text\n"
        ".globl jump_registers\n"
        "jump_registers:\n"
        "endbr64\n"
        "mov %rdx,jump_rdx(%rip)\n"
        "movq %xmm0,jump_xmm0(%rip)\n"
        "movss %xmm2,jump_xmm2(%rip)\n"
        "incl jump_count(%rip)\n"
        "ret\n"
        ".popsection\n");
/* Calls a GAME_ABI f(a, b, c, d) the way the game calls a hook, with xmm2 already holding game_xmm2.  System V entry:
 * rdi = f, rsi = a, rdx = b, rcx = c, r8 = d, xmm0 = game_xmm2. */
u64 call_with_xmm2(void *f, u64 a, u64 b, u64 c, u64 d, float game_xmm2);
__asm__(".pushsection .text\n"
        ".globl call_with_xmm2\n"
        "call_with_xmm2:\n"
        "endbr64\n"
        "push %rbp\n"
        "mov %rsp,%rbp\n"
        "sub $32,%rsp\n"
        "mov %rdi,%rax\n"
        "mov %r8,%r9\n"
        "mov %rcx,%r8\n"
        "mov %rsi,%rcx\n"
        "movaps %xmm0,%xmm2\n"
        "call *%rax\n"
        "leave\n"
        "ret\n"
        ".popsection\n");
static u64 gate_value, event_calls, event_args[4];
static u64 gate(u64 actor, u64 b, u64 c, u64 d) {
    (void)actor, (void)b, (void)c, (void)d;
    return gate_value;
}
static u64 encode(u64 actor, u64 b, u64 c, u64 d) {
    (void)b, (void)c, (void)d;
    return actor & 0xffff;
}
static u64 motion_a[4], motion_b[5];
static void play_a(u64 motion, u32 id, float a, float b) {
    motion_a[0] = motion, motion_a[1] = id, motion_a[2] = a == 0.0f, motion_a[3] = b == 0.0f;
}
static void play_b(u64 motion, u32 op, float a, float b, u32 e) {
    motion_b[0] = motion, motion_b[1] = op, motion_b[2] = a == 0.0f, motion_b[3] = b == 0.0f, motion_b[4] = e;
}
static u64 event_forward(u64 self, u64 ev, u64 c, u64 d) {
    event_calls++;
    event_args[0] = self, event_args[1] = ev, event_args[2] = c, event_args[3] = d;
    return 0x99;
}
unsigned char *rmc_site(unsigned id) {
    switch (id) {
    case 0x9babb0:
        return layout_name;
    case 0x409b00:
        return (unsigned char *)jump_registers;
    case 0x3ba9a0:
        return (unsigned char *)gate;
    case 0x4ad240:
        return (unsigned char *)encode;
    case 0x3c6dc0:
        return (unsigned char *)play_a;
    case 0x3c8310:
        return (unsigned char *)play_b;
    }
    assert(id == 0x3c40bf || id == 0x3c41a5 || id == 0x360a6d || id == 0x360ba5);
    return NULL;
}
void rmc_hook(unsigned id, void *fn, void **original) {
    switch (id) {
    case 0x2fc860:
        predicate = fn;
        break;
    case 0x2fc4e0:
        mask = fn;
        break;
    case 0x153850:
        header_icon = fn;
        break;
    case 0x40d810:
        range_hook = fn;
        *original = (void *)motion_forward;
        break;
    case 0x40dd70:
        frame_hook = fn;
        *original = (void *)motion_forward;
        break;
    case 0x405440:
        map_event = fn;
        *original = (void *)event_forward;
        break;
    }
}
void tweaks_actor_plan(void), tweaks_menu_plan(void), tweaks_motion_plan(void);
int main(void) {
    char error[256];
    assert(rmc_config_load(NULL, error, sizeof error));
    tweaks_actor_plan();
    tweaks_menu_plan();
    tweaks_motion_plan();
    assert(mask() == 0x2d);
    for (unsigned i = 0; i < 32; i++)
        assert(predicate(i) == !!((0x2du >> i) & 1));
    strcpy((char *)layout_name, "bb0command.2dd");
    assert(header_icon() == (u32)(s32)(s8)0xec);
    strcpy((char *)layout_name, "nomatch");
    assert(header_icon() == (u32)(s32)(s8)0xe2);

    u8 record[16] = {0}, context[0x158] = {0}, actor[0x800] = {0}, sheet[0x200] = {0};
    wr64((u64)context + 0x10, (u64)actor);
    wr64((u64)actor + 0x5c0, (u64)sheet);
    wr32((u64)sheet + 8, 123);
    record[2] = 10;
    record[4] = 64;
    wr16((u64)record + 6, 0xfffe);
    forward_record = (u64)record, forward_context = (u64)context;
    assert(range_hook((u64)record, (u64)context, 0.25f) == 1 && (s32)rd32((u64)sheet + 8) == -2);
    assert(forward_xmm2 == 0.25f);
    wr32((u64)context + 0x44, 0x41200000); /* frame 10 restores the saved minimum */
    assert(range_hook((u64)record, (u64)context, 0.25f) == 2 && rd32((u64)sheet + 8) == 123);
    record[2] = 52;
    assert(frame_hook((u64)record, (u64)context, 0.25f) == 3 && rd32((u64)actor + 0x134) == 0x42c60000);
    assert(forward_xmm2 == 0.25f && jump_count == 0);

    /* Frame op 70 calls 0x409b00 as the DLL and native do: rdx = actor and xmm2 = the xmm2 the game called the frame hook
     * with (here 5.5, a previous animation time), plus the unused double 30.0 in xmm0.  The original gets xmm2 back. */
    record[2] = 70;
    assert(frame_hook((u64)record, (u64)context, 5.5f) == 4 && jump_count == 1);
    assert(jump_rdx == (u64)actor);
    assert(jump_xmm2 == 0x40b00000u);
    assert(jump_xmm0 == 0x403e000000000000ull);
    assert(forward_xmm2 == 5.5f);

    /* Map event 0x3e8 with the gate open: a jump, then motion arg + 1 and op 4.  The jump sets no height: xmm2 is still
     * the value the game called the hook with (here 0x41234567, the value the native frame op 70 selftest uses). */
    u8 ev[0x30] = {0};
    wr16((u64)ev + 2, 0x3e8);
    wr16((u64)ev + 4, 7);
    actor[0x18c] = 4;
    gate_value = 1;
    float game_xmm2;
    memcpy(&game_xmm2, &(u32){0x41234567}, 4);
    assert(call_with_xmm2((void *)map_event, (u64)actor, (u64)ev, 0x33, 0x44, game_xmm2) == 0x99 && event_calls == 1);
    assert(event_args[0] == (u64)actor && event_args[1] == (u64)ev && event_args[2] == 0x33 && event_args[3] == 0x44);
    assert(jump_count == 2 && jump_rdx == (u64)actor);
    assert(jump_xmm2 == 0x41234567u);
    assert(jump_xmm0 == 0x403e000000000000ull);
    assert(motion_a[0] == (u64)actor + 0x158 && motion_a[1] == 8 && motion_a[2] && motion_a[3]);
    assert(motion_b[0] == (u64)actor + 0x158 && motion_b[1] == 4 && motion_b[2] && motion_b[3] && !motion_b[4]);
    /* 0x3ba9a0's false path with bit 31 of [actor+0x120] set: AL is 0 but RAX is 0x100.  The DLL tests the whole RAX,
     * so it still jumps. */
    gate_value = 0x100;
    assert(call_with_xmm2((void *)map_event, (u64)actor, (u64)ev, 0x33, 0x44, 2.0f) == 0x99 && event_calls == 2);
    assert(jump_count == 3 && jump_rdx == (u64)actor && jump_xmm2 == 0x40000000u);
    assert(motion_a[1] == 8 && motion_b[1] == 4);
    gate_value = 0;
    assert(map_event((u64)actor, (u64)ev, 0x33, 0x44) == 0x99 && event_calls == 3 && jump_count == 3);
    assert(motion_a[1] == 7 && motion_b[1] == 0);
    puts("dual-wield forms, layout icons, motion override/restore, frame dispatch and the 0x409b00 xmm2 relays passed");
    return 0;
}

void campaign_command_done(uint64_t controller,uint64_t actor) { (void)controller; (void)actor; }

void look_shopface(char *path, size_t capacity) { (void)path; (void)capacity; }

int rmc_player_blocks_drive(void) { return 0; }
int campaign_friends(void) { return 0; }
int look_current(void) { return 0; }
int look_available(int look) { return look==0; }
const char *look_request(int target,int save) { (void)target;(void)save;abort(); }
const char *look_reason(int save) { (void)save;return NULL; }
void menu_encode(unsigned char *out,const char *text) { (void)out;(void)text;abort(); }
