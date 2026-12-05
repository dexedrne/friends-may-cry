#pragma once
#include "rmc.h"
#include "config.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef uint64_t u64;
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;
typedef int64_t s64;
typedef int32_t s32;
typedef int16_t s16;
typedef int8_t s8;
typedef u64 (*Fn4)(u64, u64, u64, u64);
typedef u64 (*Fn5)(u64, u64, u64, u64, u64);
#define call4(id, a, b, c, d) ((Fn4)rmc_site(id))((u64)(a), (u64)(b), (u64)(c), (u64)(d))
#define call5(id, a, b, c, d, e) ((Fn5)rmc_site(id))((u64)(a), (u64)(b), (u64)(c), (u64)(d), (u64)(e))
#define DEFINE_ACCESS(width)                                                                                 \
    static inline u##width rd##width(uintptr_t address) {                                                    \
        u##width v;                                                                                          \
        memcpy(&v, (const void *)address, sizeof v);                                                         \
        return v;                                                                                            \
    }                                                                                                        \
    static inline void wr##width(uintptr_t address, u##width v) { memcpy((void *)address, &v, sizeof v); }
DEFINE_ACCESS(8)
DEFINE_ACCESS(16)
DEFINE_ACCESS(32)
DEFINE_ACCESS(64)
#undef DEFINE_ACCESS
static inline uintptr_t data_at(unsigned id) { return (uintptr_t)rmc_site(id); }
/* The game's calling convention (Windows x64).  It is the default in the DLL build; the host fixtures spell it out so the
 * registers they check are the ones the game sees. */
#ifdef _WIN32
#define GAME_ABI
#else
#define GAME_ABI __attribute__((ms_abi))
#endif
/* Engine 0x409b00 is slot 4 of the motion-state vtables, (this, actor, height).  It reads only the actor (rdx) and the height
 * (xmm2): the height goes to the jump start 0x3cbc30, then the actor enters state 1.  KH2Tweaks_Refactor.dll calls it as
 * (double 30.0, actor).  The 30.0 lands in xmm0, which the engine never reads, and the DLL never sets xmm2, so the height is
 * the value the game left in xmm2.  The native port relays the same value (fl/runtime/mod_params.c mp_call409b00 and
 * fl/runtime/mod_hooks_a.c f_405440).  Windows keeps the DLL's call: xmm0 = 30.0 (unused), rdx = actor, and xmm2 is either
 * left as the game had it (TweaksJump) or set back to the value a hook captured from the game on entry (TweaksJumpRelay). */
typedef void(GAME_ABI *TweaksJump)(double unused_xmm0, u64 actor);
typedef void(GAME_ABI *TweaksJumpRelay)(double unused_xmm0, u64 actor, float game_xmm2);
