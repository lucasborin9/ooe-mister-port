// ooe-mister: game functions that run as the module's C because the MiSTer needs the time (docs/decomp-notes.md).
//
// - The fixed-point divisions and roots (FX_, VEC_). The DS has a divider that the game reaches through its registers, and
//   here each of those accesses goes out to the host: ~3,500 a frame in the warp rooms and Kalidus Channel's water, a fifth of
//   the game's thread. Now the A9 works the result out, to the bit as the DS's divider gives it.
// - The two quads that nearly all the picture is made of: a background's 16 x 16 tile and a sprite's part. Each of their 18
//   and 22 stores went to the 3D ports through a stub (port/nsp_mister/gx_ports.c). Now whole commands go to the host.
//
// Each patch goes in only where the function's code has the sum it had when it was read. OOE_NATIVE=0 leaves all of them
// out, or its bits choose: 1 the divisions, 2 the tile's quad, 4 the sprite's.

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
#define HOST_COMMAND 0x01FF1FB0u   // pc_gpu3d_command
#define HOST_DMA 0x01FF1FBCu       // pc_dma_run_pending
#define HOST(type, at) (*(type volatile *)(PcAddress)(at))
typedef void (*Steps)(unsigned int n);
typedef void (*Command)(unsigned int command, unsigned int p0, unsigned int p1);
typedef void (*Dma)(void);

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

// ---- The quads -------------------------------------------------------------------------------------------------
#define BEGIN_VTXS 0x40u
#define COLOR 0x20u
#define NORMAL 0x21u
#define TEXCOORD 0x22u
#define VTX_16 0x23u
#define END_VTXS 0x41u
#define TILE_COLOR 0x0213A520u
#define SPRITE_COLORS 0x021011F6u // four, a corner each

static inline u32 Pair(int x, int y) {
    return ((u32)x & 0xffffu) | (u32)y << 16;
}

// A tile of a background: x and y its centre, attr its place in the texture (bits 0-11: column in bits 0-2, row above) and its
// flips (bit 17 horizontal, bit 18 vertical)
void ooe_tile_quad(int x, int y, u32 attr) {
    const Command command = HOST(Command, HOST_COMMAND);
    int s0 = (int)(attr & 7u) << 8, t0 = (int)((attr & 0xfffu) >> 3) << 8, dx = 8, dy = 8;
    int s1 = s0 + 0x100, t1 = t0 + 0x100; // texture coordinates, 12.4
    if (attr & (1u << 17)) {
        s0 -= 4, s1 -= 4, dx = -8;
    }
    if (attr & (1u << 18)) {
        t0 -= 4, t1 -= 4, dy = -8;
    }
    const u32 color = *(volatile u16 *)(PcAddress)TILE_COLOR;
    HOST(Dma, HOST_DMA)(); // a transfer to the FIFO started before comes before; none starts during the quad
    command(BEGIN_VTXS, 1, 0);
    command(TEXCOORD, Pair(s0, t0), 0);
    command(COLOR, color, 0);
    command(VTX_16, Pair(x - dx, y - dy), 0);
    command(TEXCOORD, Pair(s0, t1), 0);
    command(COLOR, color, 0);
    command(VTX_16, Pair(x - dx, y + dy), 0);
    command(TEXCOORD, Pair(s1, t1), 0);
    command(COLOR, color, 0);
    command(VTX_16, Pair(x + dx, y + dy), 0);
    command(TEXCOORD, Pair(s1, t0), 0);
    command(COLOR, color, 0);
    command(VTX_16, Pair(x + dx, y - dy), 0);
    command(END_VTXS, 0, 0);
}

// A part of a sprite: +0 its place from the object's (at +0xA0), +4 its place in the texture, +8 its size, +13 its flips.
// The object's flags at +0x74: 7 and 8 its own flips, 9 no depth, 11 half a texel left out at the edges
void ooe_sprite_quad(const u8 *object, const u8 *part, int depth) {
    const Command command = HOST(Command, HOST_COMMAND);
    const u32 flags = *(const u32 *)(object + 0x74), flips = part[13];
    const s32 w = *(const u16 *)(part + 8), h = *(const u16 *)(part + 10);
    s32 s0 = *(const short *)(part + 4) * 4096, t0 = *(const short *)(part + 6) * 4096; // 16.12, cut to 12.4 below
    s32 s1 = s0 + w * 4096, t1 = t0 + h * 4096;
    if (flags & 0x800u) {
        s0 += 16, t0 += 16, s1 -= 16, t1 -= 16;
    }
    const u32 z = (flags & 0x200u) ? 0 : (u32)(depth * -6) & 0xffffu;
    const s32 cx = (short)(*(const short *)(object + 0xa0) + *(const short *)part + (w >> 1));
    const s32 cy = (short)(*(const short *)(object + 0xa2) + *(const short *)(part + 2) + (h >> 1));
    s32 left = (short)(cx - (w >> 1)), top = (short)(cy - (h >> 1));
    s32 right = (short)(w + left), bottom = (short)(h + top);
    if (flips & 2u) {
        const s32 was = left;
        left = right, right = was;
    }
    if (((flips >> 1) & 1u) != ((flags >> 7) & 1u)) {
        s0--, s1--;
    }
    if (flips & 1u) {
        const s32 was = top;
        top = bottom, bottom = was;
    }
    if ((flips & 1u) != ((flags >> 8) & 1u)) {
        t0--, t1--;
    }
    s0 >>= 8, s1 >>= 8, t0 >>= 8, t1 >>= 8;
    const volatile u16 *colors = (const volatile u16 *)(PcAddress)SPRITE_COLORS;
    const u32 normal = 0x1ff00000u;
    HOST(Dma, HOST_DMA)();
    command(BEGIN_VTXS, 1, 0);
    command(TEXCOORD, Pair(s0, t0), 0);
    command(NORMAL, normal, 0);
    command(COLOR, colors[0], 0);
    command(VTX_16, Pair(left, top), z);
    command(TEXCOORD, Pair(s0, t1), 0);
    command(NORMAL, normal, 0);
    command(COLOR, colors[1], 0);
    command(VTX_16, Pair(left, bottom), z);
    command(TEXCOORD, Pair(s1, t1), 0);
    command(NORMAL, normal, 0);
    command(COLOR, colors[2], 0);
    command(VTX_16, Pair(right, bottom), z);
    command(TEXCOORD, Pair(s1, t0), 0);
    command(NORMAL, normal, 0);
    command(COLOR, colors[3], 0);
    command(VTX_16, Pair(right, top), z);
    command(END_VTXS, 0, 0);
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
        {2, 0x020346E8u, 102, 0xFE1CD529u, (const void *)ooe_tile_quad, "the tile's quad"},
        {4, 0x02029808u, 148, 0x8F7CD06Bu, (const void *)ooe_sprite_quad, "the sprite's quad"},
    };
    const u32 wanted = *(volatile u32 *)(PcAddress)SETTING_NATIVE;
    if (HOST(Steps, HOST_STEPS) == 0 || HOST(Command, HOST_COMMAND) == 0 || HOST(Dma, HOST_DMA) == 0) {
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
