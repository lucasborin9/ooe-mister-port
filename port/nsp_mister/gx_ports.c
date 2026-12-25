// dos-mister: the 3D engine's command ports for the game's own ARM code (docs/native-port-plan.md, M5).
//
// On the DS every store to 0x04000400-0x040005ff is a geometry command, so the host has to see each one, in order.
// NitroSDK-PC's layer reaches them through HW_REG; the game's ARM code stores to them directly. The module moves the
// ports' addresses in the code's literal pools up by DOS_GX_ALIAS (port/ooe_module/ooe_boot.c), to memory that is
// never accessible. The first time an instruction reaches the alias it faults, and is replaced by a branch to a stub
// of its own, which carries the access out through the host's registers. It faults once; from then on it is a call.
//
// The timers, VRAM banks, divider and square root are reached the same way: their accesses act at once too.
//
// The stubs are kept by address and instruction, so an overlay loaded again finds the ones it had.
//
// ooe-mister: nearly all of the accesses, some 20,000 a frame, are plain stores of a word to a command port. Those have
// a stub of their own kind, made for the instruction: it works out address and value itself and calls the host as any
// function is called, saving only what a call may change. It leaves the flags changed, so it is used only where the
// code after the store plainly doesn't need them. DOS_GX_FAST turns the short ways off, to compare: a sum of 1
// (these stubs), 2 (the commands' own functions, gpu3d.c), 4 (polygons inside the view, gpu3d.c) and 8 (the two
// functions of the game under Quads below), 0 for none.
#include "gx_ports.h"

#if defined(__arm__)
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <ucontext.h>

void *pc_reg_storage(uintptr_t addr);
void pc_gpu3d_flush(void);
void pc_gpu3d_port_write(uintptr_t addr, uint32_t word);
void pc_gpu3d_alias_store(uint32_t address, uint32_t word);
void pc_gpu3d_quad(const int16_t x[2], const int16_t y[2], int16_t z, const int16_t s[2], const int16_t t[2],
                   const uint16_t colors[4], const uint32_t *normal);
void pc_dma_run_pending(void);
void pc_vram_sync(void);
void pc_timer_note_write(uintptr_t addr);

#define ALIAS_FIRST (0x04000000u + DOS_GX_ALIAS)
#define ALIAS_END (ALIAS_FIRST + 0x1000u)
// The upper part of the jump page (nsp_mister.c); the module's own slots are below it. A stub fills a cache line
#define STUBS 0x01ff2000u
#define STUBS_END 0x01ff8000u
#define STUB_WORDS 8u
#define CALL STUBS // the first is the way to the host for the short stubs
#define FIRST_STUB (STUBS + STUB_WORDS * 4u)
#define SITES ((STUBS_END - FIRST_STUB) / (STUB_WORDS * 4u))
#define HASH 4096u

typedef struct Site {
    uint32_t pc;
    uint32_t instruction;
    bool shortStub;
    bool unset; // see Unset
} Site;

static Site sSites[SITES];
static uint32_t sSiteCount;
static uint16_t sHash[HASH]; // site number + 1

__attribute__((constructor)) static void MapAlias(void) {
    void *want = (void *)(uintptr_t)ALIAS_FIRST;
    if (mmap(want, 0x1000, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != want) {
        fprintf(stderr, "dos-mister: keeping the 3D ports' alias at %p free failed\n", want);
    }
}

int dos_gx_fast(void) {
    static int fast = -1;
    if (fast < 0) {
        const char *want = getenv("DOS_GX_FAST");
        fast = want != NULL ? atoi(want) : 0xff;
    }
    return fast;
}

static uint32_t Load(uint32_t address, int size) {
    if (address - ALIAS_FIRST >= ALIAS_END - ALIAS_FIRST) {
        return size == 4 ? *(volatile uint32_t *)address : size == 2 ? *(volatile uint16_t *)address
                                                                     : *(volatile uint8_t *)address;
    }
    volatile uint8_t *from = pc_reg_storage((address & ~3u) - DOS_GX_ALIAS);
    from += address & 3u;
    return size == 4 ? *(volatile uint32_t *)from : size == 2 ? *(volatile uint16_t *)from : *from;
}

static void Store(uint32_t address, uint32_t value, int size) {
    if (address - ALIAS_FIRST < ALIAS_END - ALIAS_FIRST) {
        uint32_t reg = address - DOS_GX_ALIAS;
        if (size == 4 && reg >= 0x04000400u && reg < 0x040005ccu) {
            pc_gpu3d_port_write(reg, value);
            return;
        }
        const bool vram = reg >= 0x04000240u && reg < 0x0400024au;
        if (vram) {
            // Stored and taken in at once, so VRAM needs no closing until the new banks are in place, as the storage
            // pc_reg_storage gives for these registers does. Another register's access brings the display to now
            pc_reg_storage(0x04000208u);
            if (size == 4) {
                *(volatile uint32_t *)(uintptr_t)reg = value;
            } else if (size == 2) {
                *(volatile uint16_t *)(uintptr_t)reg = (uint16_t)value;
            } else {
                *(volatile uint8_t *)(uintptr_t)reg = (uint8_t)value;
            }
            pc_vram_sync();
            return;
        }
        // The banks' registers and the divider's are plain storage, by byte
        address = (uint32_t)(uintptr_t)pc_reg_storage(reg);
        // A timer's storage holds its counter: the host is told that this is a write, so that a reload equal to the
        // counter is taken too
        if (reg >= 0x04000100u && reg < 0x04000110u) {
            pc_timer_note_write(reg);
        }
    }
    if (size == 4) {
        *(volatile uint32_t *)address = value;
    } else if (size == 2) {
        *(volatile uint16_t *)address = (uint16_t)value;
    } else {
        *(volatile uint8_t *)address = (uint8_t)value;
    }
    pc_gpu3d_flush();
}

// Whether Run can carry the instruction out: LDR/STR(B), LDRH/STRH/LDRSB/LDRSH, LDM/STM, without PC or a changed SP
static bool Known(uint32_t i) {
    uint32_t rn = (i >> 16) & 15, rd = (i >> 12) & 15;
    if ((i >> 28) == 15) {
        return false;
    }
    if ((i & 0x0e000000u) == 0x08000000u) {
        return !(i & 0x00400000u) && rn != 13 && rn != 15 && !(i & 0xa000u);
    }
    if (rn == 13 || rn == 15 || rd == 13 || rd == 15) {
        return false;
    }
    if ((i & 0x0c000000u) == 0x04000000u) {
        // A register offset only unshifted or shifted left
        return !(i & 0x02000000u) || (!(i & 0x70u) && (i & 15) != 13 && (i & 15) != 15);
    }
    // Halfwords and signed loads; bit 20 clear with the S bit is LDRD/STRD
    return (i & 0x0e000090u) == 0x00000090u && (i & 0x60u) && ((i & 0x00100000u) || (i & 0x60u) == 0x20u) &&
           ((i & 0x00400000u) || ((i & 15) != 13 && (i & 15) != 15));
}

// r: r0 to r12, then LR
static void Run(uint32_t i, uint32_t *r) {
#define REG(n) r[(n) == 14 ? 13 : (n)]
    uint32_t *base = &REG((i >> 16) & 15);
    bool pre = i & 0x01000000u, up = i & 0x00800000u, write = i & 0x00200000u, load = i & 0x00100000u;
    // A transfer to the FIFO that was started before this access comes before it
    pc_dma_run_pending();
    if ((i & 0x0e000000u) == 0x08000000u) {
        uint32_t count = (uint32_t)__builtin_popcount(i & 0xffffu), start = *base;
        uint32_t address = up ? start + (pre ? 4 : 0) : start - count * 4 + (pre ? 0 : 4);
        uint32_t end = up ? start + count * 4 : start - count * 4;
        bool baseLoaded = load && (i & (1u << ((i >> 16) & 15)));
        for (int n = 0; n < 15; n++) {
            if (i & (1u << n)) {
                if (load) {
                    REG(n) = Load(address, 4);
                } else {
                    Store(address, REG(n), 4);
                }
                address += 4;
            }
        }
        if (write && !baseLoaded) {
            *base = end;
        }
        return;
    }
    uint32_t *data = &REG((i >> 12) & 15);
    uint32_t offset;
    int size;
    bool sign = false;
    if ((i & 0x0c000000u) == 0x04000000u) {
        offset = (i & 0x02000000u) ? REG(i & 15) << ((i >> 7) & 31) : (i & 0xfffu);
        size = (i & 0x00400000u) ? 1 : 4;
    } else {
        offset = (i & 0x00400000u) ? (((i >> 4) & 0xf0u) | (i & 15u)) : REG(i & 15);
        size = (i & 0x20u) ? 2 : 1;
        sign = i & 0x40u;
    }
    uint32_t moved = up ? *base + offset : *base - offset, address = pre ? moved : *base;
    if (load) {
        uint32_t v = Load(address, size);
        if (!pre || write) {
            *base = moved;
        }
        *data = !sign ? v : size == 2 ? (uint32_t)(int32_t)(int16_t)v : (uint32_t)(int32_t)(int8_t)v;
    } else {
        Store(address, *data, size);
        if (!pre || write) {
            *base = moved;
        }
    }
#undef REG
}

// frame: r0 to r12, LR, and where to go on
__attribute__((used)) void dos_gx_port_access(const Site *site, uint32_t *frame) {
    const uint32_t i = site->instruction;
    frame[14] = site->pc + 4;
    if (site->unset && frame[6] == 1) {
        const uint32_t rd = (i >> 12) & 15, held = frame[rd];
        frame[rd] = 0;
        Run(i, frame);
        frame[rd] = held;
        return;
    }
    // The usual store of a word to a command port, STR with an immediate offset
    if ((i & 0x0f700000u) == 0x05000000u) {
        const uint32_t base = (i >> 16) & 15, data = (i >> 12) & 15, offset = i & 0xfffu;
        const uint32_t from = frame[base == 14 ? 13 : base], reg = ((i & 0x00800000u) ? from + offset : from - offset) - DOS_GX_ALIAS;
        if (reg >= 0x04000400u && reg < 0x040005ccu) {
            pc_dma_run_pending();
            pc_gpu3d_port_write(reg, frame[data == 14 ? 13 : data]);
            return;
        }
    }
    Run(site->instruction, frame);
}

// From a stub, with its site in r0 and frame on the stack. The C runs on a stack aligned to 8, and the flags are kept
void dos_gx_port_common(void);
__asm__("    .text\n"
        "    .arm\n"
        "    .p2align 2\n"
        "    .type dos_gx_port_common, %function\n"
        "dos_gx_port_common:\n"
        "    mov r1, sp\n"
        "    mov r4, sp\n"
        "    mrs r5, cpsr\n"
        "    bic sp, sp, #7\n"
        "    bl dos_gx_port_access\n"
        "    msr cpsr_f, r5\n"
        "    mov sp, r4\n"
        "    pop {r0-r12, lr}\n"
        "    ldr pc, [sp], #4\n"
        "    .size dos_gx_port_common, . - dos_gx_port_common\n");

// ooe-mister: pc_gpu3d_alias_store's long way
void dos_gx_store_slow(uint32_t address, uint32_t word) {
    pc_dma_run_pending();
    Store(address, word, 4);
}

static uint32_t Branch(uint32_t from, uint32_t to) {
    return 0xea000000u | (((to - from - 8u) >> 2) & 0x00ffffffu);
}

// The way from the game's code to a function of the host, which lies too far for a branch: with the stack aligned to 8
// for its C, whatever the game's code left it at
static void MakeCall(uint32_t at, uintptr_t function) {
    uint32_t *call = (uint32_t *)(uintptr_t)at;
    call[0] = 0xe31d0004u; // tst sp, #4
    call[1] = 0x059ff00cu; // ldreq pc, [pc, #12]
    call[2] = 0xe52de004u; // push {lr}
    call[3] = 0xe59fc004u; // ldr r12, [pc, #4]
    call[4] = 0xe12fff3cu; // blx r12
    call[5] = 0xe49df004u; // pop {pc}
    call[6] = (uint32_t)function;
    __builtin___clear_cache((char *)call, (char *)(call + 7));
}

// Whether the code from pc on sets the flags anew, or leaves the function, before it uses them. What isn't plainly so
// counts as a use
static bool FlagsUnused(uint32_t pc) {
    for (int n = 0; n < 64; n++, pc += 4) {
        const uint32_t i = *(const volatile uint32_t *)(uintptr_t)pc;
        if (i >> 28 != 14) {
            return false;
        }
        const bool rrx = (i & 0xff0u) == 0x060u; // a register rotated through the carry
        if ((i & 0x0f000000u) == 0x0a000000u) {
            const uint32_t to = pc + 8 + (uint32_t)((int32_t)(i << 8) >> 6);
            if (to < STUBS || to >= STUBS_END) {
                return false;
            }
            continue; // another store that got its stub
        }
        if ((i & 0x0f000000u) == 0x0b000000u || (i & 0x0ffffff0u) == 0x012fff10u ||
            (i & 0x0fff8000u) == 0x08bd8000u) {
            return true; // a call, BX, POP with PC: no function hands flags over
        }
        if ((i & 0x0e000000u) == 0x08000000u || (i & 0x0c000000u) == 0x04000000u) {
            // Loads and stores. One that loads PC, or an undefined one, is left alone
            if ((i & 0x0e000000u) == 0x08000000u ? (i & 0x00108000u) == 0x00108000u
                                                 : (i & 0x0010f000u) == 0x0010f000u || (i & 0x02000010u) == 0x02000010u ||
                                                       ((i & 0x02000000u) && rrx)) {
                return false;
            }
            continue;
        }
        if ((i & 0x0c000000u) != 0) {
            return false; // coprocessors, SWI
        }
        if ((i & 0x02000090u) == 0x00000090u) {
            // Multiplications without S, halfword loads and stores
            if ((i & 0x60u) == 0 && ((i & 0x01000000u) || (i & 0x00100000u))) {
                return false;
            }
            continue;
        }
        const uint32_t op = (i >> 21) & 15;
        if ((!(i & 0x02000000u) && rrx) || (i & 0xf000u) == 0xf000u) {
            return false; // the carry read, PC written
        }
        if ((i & 0x00100000u) == 0) {
            if (op >= 5 && op <= 11) {
                return false; // ADC, SBC, RSC; MRS, MSR, BLX, CLZ, signed halfword multiplications
            }
            continue;
        }
        // CMP, CMN and the additions set all four flags; a logical one leaves V, and perhaps C, as it was
        return op == 10 || op == 11 || op == 2 || op == 3 || op == 4;
    }
    return false;
}

// The strip drawer func_02052270 hands on two texture coordinates that its caller never set: they are what the last calls
// left on the stack, so a picture with one differs between any two builds. DOS_GX_UNSET_ZERO=1 makes them 0, for the gate
static bool Unset(uint32_t pc, uint32_t i) {
    static int on = -1;
    if (on < 0) {
        on = getenv("DOS_GX_UNSET_ZERO") != NULL;
    }
    return on && pc >= 0x02052430u && pc < 0x020524d8u && (i & 0x0f700fffu) == 0x05000000u;
}

// STR of a word with an immediate offset and nothing written back, which the short stub can work out
static bool Short(uint32_t pc, uint32_t i) {
    return (dos_gx_fast() & 1) && !Unset(pc, i) && (i & 0x0f700000u) == 0x05000000u && (i & 0xfffu) < 0x100u && FlagsUnused(pc + 4);
}

static void MakeShortStub(uint32_t at, uint32_t pc, uint32_t i) {
    uint32_t *stub = (uint32_t *)(uintptr_t)at;
    const uint32_t rn = (i >> 16) & 15, rd = (i >> 12) & 15;
    // r0 = rn + or - offset; r1 = rd
    const uint32_t address = ((i & 0x00800000u) ? 0xe2800000u : 0xe2400000u) | rn << 16 | (i & 0xffu);
    uint32_t n = 0;
    stub[n++] = 0xe92d500fu; // push {r0-r3, r12, lr}
    if (rd != 0) {
        stub[n++] = address;
        stub[n++] = 0xe1a01000u | rd; // mov r1, rd
    } else if (rn != 1) {
        stub[n++] = 0xe1a01000u; // mov r1, r0
        stub[n++] = address;
    } else {
        stub[n++] = 0xe1a0c000u; // mov r12, r0
        stub[n++] = address;
        stub[n++] = 0xe1a0100cu; // mov r1, r12
    }
    stub[n] = 0x01000000u | Branch(at + n * 4, CALL); // bl
    n++;
    stub[n++] = 0xe8bd500fu; // pop {r0-r3, r12, lr}
    stub[n] = Branch(at + n * 4, pc + 4);
    n++;
    __builtin___clear_cache((char *)stub, (char *)(stub + n));
}

// The site for an instruction, made if new, or -1 when there is no room
static int FindSite(uint32_t pc, uint32_t instruction) {
    // The code after it is part of what a stub is made for
    const bool shortStub = Short(pc, instruction);
    uint32_t h = ((pc >> 2) * 2654435761u ^ instruction) % HASH;
    while (sHash[h] != 0) {
        const Site *s = &sSites[sHash[h] - 1];
        if (s->pc == pc && s->instruction == instruction && s->shortStub == shortStub) {
            return sHash[h] - 1;
        }
        h = (h + 1) % HASH;
    }
    if (sSiteCount == SITES) {
        return -1;
    }
    uint32_t n = sSiteCount++;
    sSites[n] = (Site){pc, instruction, shortStub, Unset(pc, instruction)};
    sHash[h] = (uint16_t)(n + 1);
    if (shortStub) {
        if (*(const uint32_t *)(uintptr_t)CALL == 0) {
            MakeCall(CALL, (uintptr_t)pc_gpu3d_alias_store);
        }
        MakeShortStub(FIRST_STUB + n * STUB_WORDS * 4u, pc, instruction);
        return (int)n;
    }
    uint32_t *stub = (uint32_t *)(uintptr_t)(FIRST_STUB + n * STUB_WORDS * 4u);
    stub[0] = 0xe24dd004u; // sub sp, sp, #4
    stub[1] = 0xe92d5fffu; // push {r0-r12, lr}
    stub[2] = 0xe59f0000u; // ldr r0, [pc, #0]
    stub[3] = 0xe59ff000u; // ldr pc, [pc, #0]
    stub[4] = (uint32_t)(uintptr_t)&sSites[n];
    stub[5] = (uint32_t)(uintptr_t)dos_gx_port_common;
    __builtin___clear_cache((char *)stub, (char *)(stub + 6));
    return (int)n;
}

// ---- Quads: two functions of the game that draw one textured rectangle each, by some 20 stores to the ports ----------
// Together they are two thirds and more of all the stores (6:0:15: 830 tiles and 140 sprites a frame). They are done here
// as one call to the host each. What they work out is theirs, step by step, 16-bit wraps included

#define S16(a) (*(const volatile int16_t *)(uintptr_t)(a))
#define U16(a) (*(const volatile uint16_t *)(uintptr_t)(a))
#define U8(a) (*(const volatile uint8_t *)(uintptr_t)(a))
#define U32(a) (*(const volatile uint32_t *)(uintptr_t)(a))

// A texture coordinate from 12.12 to the port's 12.4
static int16_t Texel(uint32_t v) {
    return (int16_t)(v >> 8);
}

// func_020346e8: a tile of 16 by 16 around x, y. tile: its place in the texture, bits 17 and 18 mirroring it
static void TileQuad(uint32_t x, uint32_t y, uint32_t tile) {
    uint32_t u = (tile & 7u) << 16, v = ((tile & 0xfffu) >> 3) << 16, right = u + 0x10000u, bottom = v + 0x10000u;
    uint32_t w = 8, h = 8;
    if (tile & 0x20000u) {
        w = -w, u -= 0x400u, right -= 0x400u;
    }
    if (tile & 0x40000u) {
        h = -h, v -= 0x400u, bottom -= 0x400u;
    }
    const uint16_t color = U16(U32(0x02034888u));
    pc_gpu3d_quad((int16_t[2]){(int16_t)(x - w), (int16_t)(x + w)}, (int16_t[2]){(int16_t)(y - h), (int16_t)(y + h)}, 0,
                  (int16_t[2]){Texel(u), Texel(right)}, (int16_t[2]){Texel(v), Texel(bottom)},
                  (uint16_t[4]){color, color, color, color}, NULL);
}

// func_02029808: a part of a sprite, by the sprite's data, the part's and its depth
static void SpriteQuad(uint32_t sprite, uint32_t part, uint32_t depth) {
    const uint32_t flags = U32(sprite + 0x74), w = U16(part + 8), h = U16(part + 10), mirror = U8(part + 13);
    uint32_t u = (uint32_t)S16(part + 4) << 12, v = (uint32_t)S16(part + 6) << 12;
    uint32_t right = u + (w << 12), bottom = v + (h << 12);
    if (flags & 0x800u) {
        u += 16, v += 16, right -= 16, bottom -= 16;
    }
    const int16_t z = (flags & 0x200u) ? 0 : (int16_t)-(depth * 6u);
    const int16_t left = (int16_t)((int32_t)S16(sprite + 0xa0) + S16(part)), top = (int16_t)((int32_t)S16(sprite + 0xa2) + S16(part + 2));
    int16_t x[2] = {left, (int16_t)(left + (int32_t)w)}, y[2] = {top, (int16_t)(top + (int32_t)h)};
    if (mirror & 2u) {
        const int16_t t = x[0];
        x[0] = x[1], x[1] = t;
    }
    if (((mirror & 2u) != 0) != ((flags & 0x80u) != 0)) {
        u--, right--;
    }
    if (mirror & 1u) {
        const int16_t t = y[0];
        y[0] = y[1], y[1] = t;
    }
    if (((mirror & 1u) != 0) != ((flags & 0x100u) != 0)) {
        v--, bottom--;
    }
    const uint32_t normal = U32(0x02029a5cu), colors = U32(0x02029a60u);
    pc_gpu3d_quad(x, y, z, (int16_t[2]){Texel(u), Texel(right)}, (int16_t[2]){Texel(v), Texel(bottom)},
                  (uint16_t[4]){U16(colors), U16(colors + 2), U16(colors + 4), U16(colors + 6)}, &normal);
}

static const struct {
    uint32_t start, size;
    uint32_t store; // its first store to a port
    uint32_t sum;   // of its words, the ports' alias in place
    void (*function)(uint32_t, uint32_t, uint32_t);
} kQuads[] = {
    {0x020346e8u, 0x1a4, 0x020347ecu, 0x38badd12u, TileQuad},
    {0x02029808u, 0x25c, 0x02029988u, 0xd1a7d60fu, SpriteQuad},
};

// At the first store of one of them, before any of its instructions is changed: from the next call on it is done here,
// if its code is the one known. This call goes on as it is
static void TakeQuad(uint32_t pc) {
    for (unsigned k = 0; k < sizeof kQuads / sizeof kQuads[0]; k++) {
        if (pc != kQuads[k].store || !(dos_gx_fast() & 8) || sSiteCount == SITES) {
            continue;
        }
        uint32_t sum = 2166136261u;
        for (uint32_t a = kQuads[k].start; a < kQuads[k].start + kQuads[k].size; a += 4) {
            sum = (sum ^ U32(a)) * 16777619u;
        }
        if (sum != kQuads[k].sum) {
            fprintf(stderr, "dos-mister: the code at %08x isn't the one known (%08x); it is left as it is\n", kQuads[k].start, sum);
            continue;
        }
        const uint32_t stub = FIRST_STUB + sSiteCount * STUB_WORDS * 4u;
        sSites[sSiteCount++] = (Site){0}; // the stub's place, for no site
        MakeCall(stub, (uintptr_t)kQuads[k].function);
        *(volatile uint32_t *)(uintptr_t)kQuads[k].start = Branch(kQuads[k].start, stub);
        __builtin___clear_cache((char *)(uintptr_t)kQuads[k].start, (char *)(uintptr_t)(kQuads[k].start + 4u));
    }
}

bool dos_gx_ports_fault(uintptr_t address, void *context) {
    mcontext_t *m = &((ucontext_t *)context)->uc_mcontext;
    uint32_t pc = m->arm_pc;
    if (address < ALIAS_FIRST || address >= ALIAS_END || (m->arm_cpsr & 0x20u)) {
        return false;
    }
    // Outside the game's code, a function of the module that was given the alias: carried out at each access, as its
    // code isn't changed
    const bool game = pc >= 0x01ff8000u && pc < 0x02400000u;
    volatile uint32_t *code = (volatile uint32_t *)(uintptr_t)pc;
    uint32_t instruction = *code;
    if (!Known(instruction)) {
        fprintf(stderr, "dos-mister: %08x at %08x reaches the 3D ports in a way not handled\n", instruction, pc);
        return false;
    }
    if (game) {
        TakeQuad(pc);
    }
    int n = game ? FindSite(pc, instruction) : -1;
    if (n < 0) {
        static bool reported;
        if (game && !reported) {
            reported = true;
            fprintf(stderr, "dos-mister: no room for more 3D port stubs; the rest fault each time\n");
        }
        uint32_t r[14] = {m->arm_r0, m->arm_r1, m->arm_r2, m->arm_r3, m->arm_r4, m->arm_r5, m->arm_r6,
                          m->arm_r7, m->arm_r8, m->arm_r9, m->arm_r10, m->arm_fp, m->arm_ip, m->arm_lr};
        Run(instruction, r);
        m->arm_r0 = r[0], m->arm_r1 = r[1], m->arm_r2 = r[2], m->arm_r3 = r[3], m->arm_r4 = r[4];
        m->arm_r5 = r[5], m->arm_r6 = r[6], m->arm_r7 = r[7], m->arm_r8 = r[8], m->arm_r9 = r[9];
        m->arm_r10 = r[10], m->arm_fp = r[11], m->arm_ip = r[12], m->arm_lr = r[13];
        m->arm_pc = pc + 4;
        return true;
    }
    // The branch keeps the instruction's condition, so the stub runs only when the instruction would have
    uint32_t stub = FIRST_STUB + (uint32_t)n * STUB_WORDS * 4u;
    *code = (instruction & 0xf0000000u) | 0x0a000000u | (((stub - pc - 8u) >> 2) & 0x00ffffffu);
    __builtin___clear_cache((char *)(uintptr_t)pc, (char *)(uintptr_t)(pc + 4u));
    return true;
}
#else
bool dos_gx_ports_fault(uintptr_t address, void *context) {
    (void)address;
    (void)context;
    return false;
}
#endif
