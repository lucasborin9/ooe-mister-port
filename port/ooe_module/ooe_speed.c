// ooe-mister: game functions that run as the module's C because the MiSTer needs the time (docs/decomp-notes.md).
//
// - The fixed-point divisions and roots (FX_, VEC_). The DS has a divider that the game reaches through its registers, and
//   here each of those accesses goes out to the host: ~3,500 a frame in the warp rooms and Kalidus Channel's water, a fifth of
//   the game's thread. Now the A9 works the result out, to the bit as the DS's divider gives it.
// The tile's and the sprite's quads, the other large cost, are the host's (TakeQuad, port/nsp_mister/gx_ports.c).
//
// Each patch goes in only where the function's code has the sum it had when it was read. OOE_NATIVE=0 leaves all of them
// out.

#include "ooe_module.h"

#include <stdio.h>

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef int s32;
typedef unsigned long long u64;
typedef long long s64;

// Put there by the host (port/nsp_mister/nsp_mister.c)
#define SETTING_NATIVE 0x01FF1FA8u // OOE_NATIVE
#define HOST_STEPS 0x01FF1FACu     // pc_lcd_steps
#define HOST(type, at) (*(type volatile *)(PcAddress)(at))
typedef void (*Steps)(unsigned int n);

// ---- Divisions and roots ---------------------------------------------------------------------------------------
// The DS's clock moves on a little at each register access, and the replays and tests rely on that: the function's
// accesses are counted here as the game's code made them
static inline void Accesses(unsigned int n) {
    HOST(Steps, HOST_STEPS)(n);
}

// The operands stay in the divider's registers as the game's code left them, in their plain storage: other code of the
// game counts on what is there (without it the water's vertices differed). The host works a result out when it is read
#define REG(type, at) (*(volatile type *)(PcAddress)(at))
static inline void LeaveDivision(s32 num, s32 den) {
    REG(u16, 0x04000280u) = 1; // 64 by 32 bits
    REG(u32, 0x04000290u) = 0;
    REG(u32, 0x04000294u) = (u32)num;
    REG(u32, 0x04000298u) = (u32)den;
    REG(u32, 0x0400029Cu) = 0;
}

static inline void LeaveRoot(u64 v) {
    REG(u16, 0x040002B0u) = 1; // of 64 bits
    REG(u32, 0x040002B8u) = (u32)v;
    REG(u32, 0x040002BCu) = (u32)(v >> 32);
}

// num / den for den != 0, cut to a whole number, and what is left: doubles hold any 32-bit quotient's whole part exactly
static inline u32 Divide32(u32 num, u32 den, u32 *rest) {
    u32 q = (u32)((double)num / (double)den);
    *rest = num - q * den;
    return q;
}

// (num << 32) / den as the divider gives it: cut towards zero, and by zero 1 against the sign of num
static s64 DivideShifted(s32 num, s32 den) {
    if (den == 0) {
        return num < 0 ? 1 : -1;
    }
    const u32 n = num < 0 ? 0u - (u32)num : (u32)num, d = den < 0 ? 0u - (u32)den : (u32)den;
    u32 rest = n;
    const u32 high = n >= d ? Divide32(n, d, &rest) : 0;
    // rest < d, so this quotient has 32 bits. The double can be one off, which the remainder tells
    u32 low = 0;
    if (rest != 0) {
        const double estimate = (double)rest * 4294967296.0 / (double)d;
        low = estimate >= 4294967295.0 ? 0xffffffffu : (u32)estimate;
        s64 left = (s64)(((u64)rest << 32) - (u64)low * d);
        if (left < 0) {
            low--;
        } else if (left >= (s64)d) {
            low++;
        }
    }
    const u64 q = (u64)high << 32 | low;
    return (num < 0) != (den < 0) ? (s64)(0 - q) : (s64)q;
}

// The whole part of a 64-bit number's root
static u32 Root(u64 v) {
    double d = (double)(u32)(v >> 32) * 4294967296.0 + (double)(u32)v;
    __asm__("vsqrt.f64 %P0, %P0" : "+w"(d));
    u32 r = d >= 4294967295.0 ? 0xffffffffu : (u32)d;
    if ((u64)r * r > v) {
        r--;
    } else if (r != 0xffffffffu && (u64)(r + 1u) * (r + 1u) <= v) {
        r++;
    }
    return r;
}

static inline s32 RoundQuotient(s64 q) {
    return (s32)((q + 0x80000) >> 20);
}

s32 ooe_fx_div(s32 num, s32 den) { // FX_Div
    Accesses(8);
    LeaveDivision(num, den);
    return RoundQuotient(DivideShifted(num, den));
}

s64 ooe_fx_div_fx64c(s32 num, s32 den) { // FX_DivFx64c
    Accesses(8);
    LeaveDivision(num, den);
    return DivideShifted(num, den);
}

s32 ooe_fx_sqrt(s32 x) { // FX_Sqrt
    if (x <= 0) {
        return 0;
    }
    Accesses(5);
    LeaveRoot((u64)(u32)x << 32);
    return (s32)((Root((u64)(u32)x << 32) + 0x200u) >> 10);
}

s32 ooe_vec_mag(const s32 *v) { // VEC_Mag
    const u64 sum = (u64)((s64)v[0] * v[0]) + (u64)((s64)v[1] * v[1]) + (u64)((s64)v[2] * v[2]);
    Accesses(5);
    LeaveRoot(sum << 2);
    return (s32)(Root(sum << 2) + 1u) >> 1;
}

// ---- The patches -----------------------------------------------------------------------------------------------
void ooe_patch_speed(void) {
    static const struct {
        u32 bit, at, words, sum; // the code's words, without its constants
        const void *fn;
        const char *name;
    } patches[] = {
        {1, 0x02002340u, 4, 0x053CAF64u, (const void *)ooe_fx_div, "FX_Div"},
        {1, 0x02002350u, 9, 0xEC742FD4u, (const void *)ooe_fx_div_fx64c, "FX_DivFx64c"},
        {1, 0x0200238Cu, 12, 0x12F3C039u, (const void *)ooe_fx_sqrt, "FX_Sqrt"},
        {1, 0x020026B8u, 22, 0xBC8CF2ADu, (const void *)ooe_vec_mag, "VEC_Mag"},
    };
    const u32 wanted = *(volatile u32 *)(PcAddress)SETTING_NATIVE;
    if (HOST(Steps, HOST_STEPS) == 0) {
        return;
    }
    for (u32 i = 0; i < sizeof patches / sizeof patches[0]; i++) {
        volatile u32 *code = (volatile u32 *)(PcAddress)patches[i].at;
        u32 sum = 2166136261u;
        for (u32 w = 0; w < patches[i].words; w++) {
            sum = (sum ^ code[w]) * 16777619u;
        }
        if (sum != patches[i].sum) {
            char line[128];
            snprintf(line, sizeof line, "ooe: %s at %08x isn't as expected (sum %08x); it stays the game's", patches[i].name,
                     patches[i].at, sum);
            pc_host->log(line);
        } else if (wanted & patches[i].bit) {
            code[0] = 0xe51ff004u; // ldr pc, [pc, #-4]
            code[1] = (u32)(PcAddress)patches[i].fn;
        }
    }
}
