// ooe-mister: the OoE module's start (DoS's docs/native-port-plan.md, M4; this repo's docs/native-port-plan.md).
//
// The game's own ARM code runs in place at its DS addresses, read from the player's ROM at start; NitroSDK-PC's SDK
// layer and the decompiled C in this module take over function by function. NitroMain here does what the DS's boot
// and the game's crt0 do before the game's main:
//   - the ARM9 binary from the ROM to main RAM (OoE's is not compressed), its autoloads (ITCM, DTCM) and BSS cleared
//   - the entry of each function the module replaces patched to jump to its C (ooe_patches, made by
//     tools/ooe_module/gen_glue.py), through the host's jump page below ITCM (port/nsp_mister/nsp_mister.c)
//   - the instruction cache cleared over the code, then crt0's own last steps and the game's main.
// crt0's CP15 and IRQ vector setup are left out: the host stands in for that hardware.

#include "ooe_module.h"

#include <stdio.h>

// Order of Ecclesia (USA, YR9E) as the decomp config describes it (decomp/extracted/arm9/arm9.yaml, decomp/config/arm9)
#define GAME_CODE 0x45395259u    // "YR9E"
#define MODULE_PARAMS 0x02000ba0u // build_info: autoload list, its end, autoload data, BSS start and end
#define CRT0_INIT 0x020247b4u     // the C runtime's setup that crt0 calls
#define CRT0_STARTUP 0x02000b98u  // NitroStartUp, empty
#define CRT0_SINIT 0x02024890u    // the static initializers
#define GAME_MAIN 0x02000c78u     // the game's NitroMain

#define JUMP_PAGE 0x01ff0000u
#define JUMP_PAGE_SIZE 0x1fa0u // then the setting and the host calls of ooe_speed.c (from 0x1fa8), the host's command call (HOST_COMMAND), the unlock setting (SETTING_UNLOCK), the host's port writer (HOST_PORT_WRITE) and the test room setting (SETTING_TEST_ROOM); the page from 0x2000 is the host's (port/nsp_mister/gx_ports.c)
#define JUMP_SLOT 8u
static unsigned int sNextSlot = JUMP_PAGE; // the jump page's first free slot, after the patches'

static void Copy(void *dest, const void *src, unsigned int size) {
    unsigned char *d = dest;
    const unsigned char *s = src;
    while (size--) {
        *d++ = *s++;
    }
}

static void Zero(void *dest, unsigned int size) {
    unsigned char *d = dest;
    while (size--) {
        *d++ = 0;
    }
}

static unsigned int Read32(unsigned int offset) {
    unsigned int v = 0;
    pc_host->rom_read(offset, &v, 4);
    return v;
}

void ooe_clear_code_cache(unsigned int start, unsigned int end) {
    __builtin___clear_cache((char *)(PcAddress)start, (char *)(PcAddress)end);
}

// The 3D engine's ports, whose addresses in the game's literal pools move up to the host's alias, where the host sees
// each access (port/nsp_mister/gx_ports.c): the FIFO and command ports, GXSTAT and the registers after it. Likewise
// the other registers whose accesses do something at once: the timers, the VRAM banks, the divider and square root
static int IsPort(unsigned int address) {
    return (address >= 0x04000100u && address < 0x04000110u) || (address >= 0x04000240u && address < 0x0400024au) ||
           (address >= 0x04000280u && address < 0x040002c0u) || (address >= 0x04000400u && address < 0x04000608u);
}
#define GX_ALIAS 0x07000000u // DOS_GX_ALIAS

void ooe_redirect_gx_ports(unsigned int start, unsigned int end) {
    for (unsigned int at = (start + 3u) & ~3u; at + 4u <= end; at += 4) {
        unsigned int code = *(const unsigned int *)(PcAddress)at;
        // LDR Rd, [PC, #+-offset]
        if ((code & 0x0f7f0000u) != 0x051f0000u) {
            continue;
        }
        unsigned int offset = code & 0xfffu;
        unsigned int from = (code & 0x00800000u) ? at + 8u + offset : at + 8u - offset;
        if ((from & 3u) || from < start || from + 4u > end) {
            continue;
        }
        unsigned int *literal = (unsigned int *)(PcAddress)from;
        if (IsPort(*literal)) {
            *literal += GX_ALIAS;
        }
    }
}

// Three functions of the SDK reach a port from a base that isn't one (tools/decomp/portscan.py): VRAMCNT_E and _A from
// 0x04000000 and DISP3DCNT, SWAP_BUFFERS from DISP3DCNT. Their base moves to the alias, which passes every register on
static void RedirectBases(void) {
    static const struct {
        unsigned int at, was, now;
    } bases[] = {
        {0x02003280u, 0xE3A02301u, 0xE3A0240Bu},             // GX_SetBankForSubBGExtPltt's kind: mov r2, #0x4000000
        {0x02003580u, 0x04000060u, 0x04000060u + GX_ALIAS}, // GX_SetBankForTex
        {0x020278A0u, 0x04000060u, 0x04000060u + GX_ALIAS}, // the game's 3D setup
    };
    for (unsigned int i = 0; i < sizeof bases / sizeof bases[0]; i++) {
        volatile unsigned int *w = (volatile unsigned int *)(PcAddress)bases[i].at;
        if (*w != bases[i].was) {
            char line[80];
            snprintf(line, sizeof line, "ooe: %08x holds %08x, not a register base", bases[i].at, *w);
            pc_host->log(line);
        } else {
            *w = bases[i].now;
        }
    }
}

// Where the ROM's overlays go in memory, from its overlay table: that is how an overlay that has just been loaded is
// told from data (ooe_bios.c). FS_ClearOverlayImage invalidates the instruction cache before the overlay is read, so
// that is too early to change its code; FS_StartOverlay flushes exactly the overlay's image once it is in place
#define MAX_OVERLAYS 128u // OoE has 86
static struct {
    unsigned int start, size;
} sOverlays[MAX_OVERLAYS];
static unsigned int sOverlayCount;

static void ReadOverlayTable(void) {
    unsigned int table = Read32(0x50), count = Read32(0x54) / 32u;
    for (unsigned int i = 0; i < count && i < MAX_OVERLAYS; i++) {
        sOverlays[i].start = Read32(table + i * 32u + 4u);
        sOverlays[i].size = Read32(table + i * 32u + 8u);
        sOverlayCount++;
    }
}

// An ARM BL at from to to
static unsigned int Bl(unsigned int from, unsigned int to) {
    return 0xEB000000u | (((to - (from + 8u)) >> 2) & 0x00FFFFFFu);
}

#define TITLE_OVERLAY 20u // logos, title and menus
static int sTestArea;
static void PatchTestRoom(void);
static void PatchUnlocks(void);
static void PatchOverlay(unsigned int overlay);

int ooe_is_overlay(unsigned int start, unsigned int size) {
    for (unsigned int i = 0; i < sOverlayCount; i++) {
        if (sOverlays[i].start == start && sOverlays[i].size == size) {
            // In the log, to tell which parts of the game a run went through
            char line[64];
            snprintf(line, sizeof line, "ooe: overlay %u loaded", i);
            pc_host->log(line);
            PatchOverlay(i);
            if (i == TITLE_OVERLAY) {
                PatchUnlocks();
                if (sTestArea >= 0) {
                    PatchTestRoom();
                }
            }
            return 1;
        }
    }
    return 0;
}

static void Fail(const char *message) {
    pc_host->log(message);
    pc_host->unimplemented("OoE module start");
}

// The ARM9 binary and its autoloads, as the DS's boot and crt0 place them
static int Load(void) {
    if (Read32(0x0c) != GAME_CODE) {
        Fail("ooe: this ROM is not Castlevania: Order of Ecclesia (USA)");
        return 0;
    }
    unsigned int romOffset = Read32(0x20), ram = Read32(0x28), size = Read32(0x2c);
    if (!pc_host->rom_read(romOffset, (void *)(PcAddress)ram, size)) {
        Fail("ooe: reading the ARM9 binary failed");
        return 0;
    }
    const unsigned int *params = (const unsigned int *)(PcAddress)MODULE_PARAMS;
    unsigned int list = params[0], listEnd = params[1];
    const unsigned char *src = (const unsigned char *)(PcAddress)params[2];
    unsigned int bssStart = params[3], bssEnd = params[4];
    // The autoloads' data lies where BSS starts, so it is moved out before BSS is cleared
    for (unsigned int entry = list; entry < listEnd; entry += 12) {
        const unsigned int *e = (const unsigned int *)(PcAddress)entry;
        Copy((void *)(PcAddress)e[0], src, e[1]);
        Zero((void *)(PcAddress)(e[0] + e[1]), e[2]);
        src += e[1];
    }
    Zero((void *)(PcAddress)bssStart, bssEnd - bssStart);
    return 1;
}

// An ARM B, or a Thumb-2 B.W, from the function at addr to the jump slot at slot
static void PatchArm(unsigned int addr, unsigned int slot) {
    *(volatile unsigned int *)(PcAddress)addr = 0xea000000u | (((slot - addr - 8) >> 2) & 0x00ffffffu);
}

static void PatchThumb(unsigned int addr, unsigned int slot) {
    int offset = (int)(slot - (addr + 4));
    unsigned int s = (offset >> 24) & 1, i1 = (offset >> 23) & 1, i2 = (offset >> 22) & 1;
    unsigned int j1 = (~i1 ^ s) & 1, j2 = (~i2 ^ s) & 1;
    unsigned int imm10 = (offset >> 12) & 0x3ff, imm11 = (offset >> 1) & 0x7ff;
    volatile unsigned short *h = (volatile unsigned short *)(PcAddress)addr;
    h[0] = (unsigned short)(0xf000u | (s << 10) | imm10);
    h[1] = (unsigned short)(0x9000u | (j1 << 13) | (j2 << 11) | imm11);
}

static void PatchAt(unsigned int addr, unsigned int slot) {
    if (addr & 1) {
        PatchThumb(addr & ~1u, slot);
    } else {
        PatchArm(addr, slot);
    }
}

// A jump slot to the module's fn, for ARM or Thumb code
static void FillSlot(unsigned int slot, unsigned int addr, const void *fn) {
    volatile unsigned int *w = (volatile unsigned int *)(PcAddress)slot;
    // Thumb: LDR.W PC, [PC, #0] (the slot is word aligned, so PC + 4 is the word). ARM: LDR PC, [PC, #-4]
    w[0] = (addr & 1) ? 0xf000f8dfu : 0xe51ff004u;
    w[1] = (unsigned int)(PcAddress)fn;
}

static unsigned int sOverlaySlots; // the first overlay patch's slot

static void Patch(void) {
    unsigned int slot = JUMP_PAGE;
    if (slot + (ooe_patch_count + ooe_overlay_patch_count) * JUMP_SLOT > JUMP_PAGE + JUMP_PAGE_SIZE) {
        Fail("ooe: the jump page is full");
        return;
    }
    for (unsigned int i = 0; i < ooe_patch_count; i++, slot += JUMP_SLOT) {
        FillSlot(slot, ooe_patches[i].addr, ooe_patches[i].fn);
        PatchAt(ooe_patches[i].addr, slot);
    }
    sOverlaySlots = slot;
    for (unsigned int i = 0; i < ooe_overlay_patch_count; i++, slot += JUMP_SLOT) {
        FillSlot(slot, ooe_overlay_patches[i].addr, ooe_overlay_patches[i].fn);
    }
    sNextSlot = slot;
    ooe_clear_code_cache(JUMP_PAGE, slot);
}

#define LINE_NS 63556ull // 2,130 cycles of the 33.51 MHz bus
#define REG_VCOUNT (*(volatile unsigned short *)(PcAddress)0x04000006u)

void pc_os_dispatch_irqs(void); // the SDK layer's (sdk/nitro/os/os_interrupt.c)
void OS_Halt(void);

// OS_Init ends with a spin until VCOUNT is 0, with interrupts off. The host stops a spin only every 5 ms, which on the
// real clock kept missing that one line: the game never got past it
void ooe_wait_vcount0(void) {
    pc_host->hw_update();
    unsigned int line = REG_VCOUNT;
    for (int guard = 0; line != 0 && guard < 600; guard++) {
        pc_host->hw_wait(pc_host->time_ns() + (263u - line) * LINE_NS);
        pc_host->hw_update();
        line = REG_VCOUNT;
    }
}

// NitroSystem's NNS_G3dGeWaitSendDL (tools/ooe_module/extra_patches.txt): the display list's DMA is over when its
// interrupt has cleared the flag.
#define G3D_DMA_BUSY 0x0215579Cu

void ooe_g3d_wait_send_dl(void) {
    while (*(volatile unsigned int *)(PcAddress)G3D_DMA_BUSY != 0) {
        OS_Halt();
    }
}

// The movie (overlay 23, func_ov023_02224168): when the sound buffer is full, the decoder spins until the sound alarm's
// interrupt has counted another block as played. The loop's last branch now goes through a wait for an interrupt
#define MOVIE_SPIN 0x02224204u
#define MOVIE_SPIN_END 0x02224224u

void ooe_movie_wait(void) {
    OS_Halt();
}

void ooe_movie_wait_veneer(void);
__asm__(".text\n"
        ".arm\n"
        ".align 2\n"
        ".globl ooe_movie_wait_veneer\n"
        ".type ooe_movie_wait_veneer, %function\n"
        "ooe_movie_wait_veneer:\n"
        "    push {r0-r3, r12, lr}\n"
        "    bl ooe_movie_wait\n"
        "    pop {r0-r3, r12, lr}\n"
        "    ldr pc, 1f\n"
        "1:  .word 0x02224204\n");

static unsigned int sMovieSlot;

static void PatchMovieWait(void) {
    volatile unsigned int *w = (volatile unsigned int *)(PcAddress)MOVIE_SPIN;
    if (w[0] != 0xE5938098u || w[8] != 0x0AFFFFF6u) { // ldr r8, [r3, #0x98] / beq MOVIE_SPIN
        char line[96];
        snprintf(line, sizeof line, "ooe: overlay 23 isn't as expected (%08x %08x): the movie's wait stays a spin", w[0], w[8]);
        pc_host->log(line);
        return;
    }
    if (sMovieSlot == 0) {
        sMovieSlot = sNextSlot;
        sNextSlot += JUMP_SLOT;
        FillSlot(sMovieSlot, MOVIE_SPIN_END, (const void *)ooe_movie_wait_veneer);
        ooe_clear_code_cache(sMovieSlot, sMovieSlot + JUMP_SLOT);
    }
    w[8] = 0x0A000000u | (((sMovieSlot - MOVIE_SPIN_END - 8u) >> 2) & 0x00FFFFFFu);
}

// The SDK layer's question for each sound alarm (sdk/nitro/arm7/snd.c, weak there). The film's handler only counts a block of
// 128 samples as played, and the decoder writes over it: told so by the clock, before the mixer had read the block, it
// spoiled the sound about to be played, a crackle at each of the driver's periods
#define ALARM_HANDLERS 0x020F8AC0u // SNDi_SetAlarmHandler's table (0x02009BE8): 12 bytes each, the handler first
#define MOVIE_ALARM 0x0222454Cu

int pc_snd_alarm_counts(int alarm) {
    return *(volatile unsigned int *)(PcAddress)(ALARM_HANDLERS + (unsigned int)alarm * 12u) == MOVIE_ALARM;
}

// The library functions in an overlay (the wireless ones, in overlay 39), once it is in memory
static void PatchOverlay(unsigned int overlay) {
    if (overlay == 23u) {
        PatchMovieWait();
    }
    for (unsigned int i = 0; i < ooe_overlay_patch_count; i++) {
        if (ooe_overlay_patches[i].overlay == overlay) {
            PatchAt(ooe_overlay_patches[i].addr, sOverlaySlots + i * JUMP_SLOT);
        }
    }
}

// PoR's patches of its game's own code (the loader, the streaming pace, the sprite and strip drawers, the emblem) have
// no counterpart found in OoE, whose engine a newer compiler built: docs/decomp-notes.md. They are in PoR's por_boot.c

// OOE_UNLOCK=1 (a test setting): the bonus modes, as DSVEdit's ooe_unlock_everything.asm opens them (LagoLunatic,
// MIT). Each check of the title overlay is a call whose answer becomes 1
#define SETTING_UNLOCK 0x01FF1FB4u

static void PatchUnlocks(void) {
    static const struct {
        unsigned int at, check;
    } unlocks[] = {
        {0x02205F1Cu, 0x020ABBC4u}, // Albus mode
        {0x02205F30u, 0x020ABBC4u}, // hard mode
        {0x02205F44u, 0x020ABC54u}, // hard mode at level 255
        {0x0220DD04u, 0x020ABBC4u}, // Boss Rush
        {0x0220DD14u, 0x020ABBC4u}, // sound mode
    };
    if (*(volatile unsigned int *)(PcAddress)SETTING_UNLOCK == 0) {
        return;
    }
    for (unsigned int i = 0; i < sizeof unlocks / sizeof unlocks[0]; i++) {
        volatile unsigned int *w = (volatile unsigned int *)(PcAddress)unlocks[i].at;
        if (*w != Bl(unlocks[i].at, unlocks[i].check)) {
            char line[80];
            snprintf(line, sizeof line, "ooe: %08x holds %08x, not an unlock check", unlocks[i].at, *w);
            pc_host->log(line);
        } else {
            *w = 0xE3A00001u; // mov r0, #1
        }
    }
}

// OOE_TEST_ROOM=<area>:<sector>:<room>[:<x>:<y>[:<file>[:<character>[:<Y glyph>:<X glyph>:<union>[:<event flag>...]]]]]
// (a test setting):
// the title overlay's state at 0x022132F8 starts the game in that room, as DSVEdit's room test does (LagoLunatic, MIT).
// File 0 is a new game's data, made by the game's own setup, so every boss is alive; 1 to 3 are the save's. Character 4
// is Albus; 16 more is Boss Rush mode, where every boss is there from the start. Addresses from DSVEdit's RAM map
// More numbers after the glyphs are event flags to set, with 99,999 gold (docs/ooe-facts.md has some): 42 rescues Jacob, so that
// the shop in Wygol is open; 26 starts the fight with Barlowe
#define TEST_STATE 0x022132F8u
#define SETTING_TEST_ROOM 0x01FF1FC0u // the host copies it here (port/nsp_mister/nsp_mister.c): there is no environment
#define LOAD_SAVE 0x0202C610u         // (file, data)
#define NEW_FILE 0x020AC3E4u          // (data)
#define SET_GAME_STATE 0x0202D7A0u    // (state, frames of fade, 1); 8 is in game
#define GAME_STATE 0x020D88E4u
#define CHANGE_TOP_SCREEN 0x020657F8u // (screen, frames of fade, 1)
#define UNLOAD_OVERLAY 0x02032EA8u
#define LOAD_OVERLAY 0x02032DD8u
#define SAVE_DATA 0x02100144u
#define PLAYER_STATS 0x021002B0u // level, -, HP, max HP, MP, max MP, hearts, max hearts, glyphs Y, X, back, union
#define MAP_X 0x020FFCB0u // the player's square on the map, X and (at +4) Y: it changes on the way through doors
#define GLYPH_SLEEVE 0x02100342u // 0 to 2; the sleeves follow the stats, 0x12 bytes each
#define BUTTON_MAP 0x0210068Cu   // the buttons of glyphs Y, X and back, jump, ..., as the title screen sets them
#define GOLD 0x02100310u
#define EVENT_FLAGS 0x02100388u // 96 bits and more
#define PLAYER_PLACE 0x021006C0u // X, Y, Z (20.12), area, sector, room
#define TOP_SCREEN 0x0210078Du   // 5 the map, 8 Wygol's
#define GAME_MODE 0x02100790u    // 0 Shanoa, 1 Albus, 2 Boss Rush
#define CHARACTER 0x02100792u    // 0 Shanoa, 4 Albus
#define LOADING_SAVE 0x021007D5u
#define GAME_FLAGS 0x020FFC8Cu // 2: a boss fight
#define CURRENT_ROOM 0x020FFC9Cu
#define PLAYER_X 0x02109850u
#define PLAYER_Y 0x02109854u
#define ROOM_ENTITIES 0x0210D080u // slots 0x2D to 0x7C
#define ENTITY_SIZE 0x160u
#define ENTITY_COUNT 80u
#define U8(at) (*(volatile unsigned char *)(PcAddress)(at))
#define U16(at) (*(volatile unsigned short *)(PcAddress)(at))
#define U32(at) (*(volatile unsigned int *)(PcAddress)(at))

static int sTestArea = -1;
static int sTestSector, sTestRoom, sTestX = 128, sTestY = 96, sTestFile, sTestCharacter;
static int sTestGlyphs[3] = {-1, -1, -1};
static int sTestFlags[8], sTestFlagCount;
static int sTestStarted;

int ooe_test_room_state(void) {
    ((void (*)(int))(PcAddress)UNLOAD_OVERLAY)(0);
    ((void (*)(int))(PcAddress)LOAD_OVERLAY)(0); // the English text
    if (sTestFile > 0) {
        ((int (*)(int, unsigned int))(PcAddress)LOAD_SAVE)(sTestFile - 1, SAVE_DATA);
    } else {
        ((void (*)(unsigned int))(PcAddress)NEW_FILE)(SAVE_DATA);
        static const unsigned short kButtons[7] = {0x800, 0x400, 0x100, 2, 1, 0x200, 4};
        for (unsigned int i = 0; i < 7; i++) {
            U16(BUTTON_MAP + 2u * i) = kButtons[i];
        }
        U16(BUTTON_MAP + 14u) = 0x101; // two options, on in a new game
        U16(PLAYER_STATS) = 30;
        U16(PLAYER_STATS + 6u) = 600, U16(PLAYER_STATS + 10u) = 300, U16(PLAYER_STATS + 14u) = 200;
        if (sTestCharacter != 0) {
            U8(CHARACTER) = (unsigned char)(sTestCharacter & 15);
            U8(GAME_MODE) = sTestCharacter >= 16 ? 2 : sTestCharacter == 4;
        }
    }
    for (int i = 0; i < sTestFlagCount; i++) {
        U32(EVENT_FLAGS + (unsigned int)(sTestFlags[i] >> 5) * 4u) |= 1u << (sTestFlags[i] & 31);
        U32(GOLD) = 99999;
    }
    U8(LOADING_SAVE) = 1;
    ((void (*)(int, int, int))(PcAddress)SET_GAME_STATE)(8, 0x10, 1);
    U32(PLAYER_PLACE) = (unsigned int)sTestX << 12;
    U32(PLAYER_PLACE + 4u) = (unsigned int)sTestY << 12;
    U8(PLAYER_PLACE + 12u) = (unsigned char)sTestArea;
    U8(PLAYER_PLACE + 13u) = (unsigned char)sTestSector;
    U8(PLAYER_PLACE + 14u) = (unsigned char)sTestRoom;
    unsigned int top = U8(TOP_SCREEN);
    if (sTestArea == 1 && top == 5u) {
        top = 8u;
    } else if (sTestArea != 1 && top == 8u) {
        top = 5u;
    }
    U8(TOP_SCREEN) = (unsigned char)top;
    ((void (*)(int, int, int))(PcAddress)CHANGE_TOP_SCREEN)((int)top, 0x10, 1);
    char line[128];
    snprintf(line, sizeof line, "ooe-test: area %d sector %d room %d, file %d, at frame %u", sTestArea, sTestSector,
             sTestRoom, sTestFile, pc_host->frame_count());
    pc_host->log(line);
    sTestStarted = 1;
    return 0;
}

// Whether the engine at base (0x04000000 main, 0x04001000 sub) shows an affine BG that is rotated or scaled
static int Affine(unsigned int base) {
    unsigned int dispcnt = U32(base), mode = dispcnt & 7u;
    for (unsigned int bg = 2; bg <= 3; bg++) {
        int affine = bg == 3 ? mode >= 1 && mode <= 5 : mode >= 2 && mode <= 5;
        unsigned int at = base + (bg == 2 ? 0x20u : 0x30u);
        if (affine && (dispcnt & (1u << (8 + bg))) && (U16(at) != 0x100u || U16(at + 2u) != 0u)) {
            return 1;
        }
    }
    return 0;
}

// Once a second, whether the test counts: the room, the game's state, the player, the boss-fight flag and the entities
// alive. At frame 270 after the room's start also what the display did since frame 150, to choose rooms for the tour
extern unsigned int pc_snd_channel_status(void);
static void TestRoomReport(void) {
    static unsigned int since, blend, fog, affine, channels;
    unsigned int frame = ++since;
    char line[200];
    if (frame % 60u == 0) {
        unsigned int alive = 0;
        for (unsigned int i = 0; i < ENTITY_COUNT; i++) {
            alive += U32(ROOM_ENTITIES + i * ENTITY_SIZE + 4u) != 0;
        }
        snprintf(line, sizeof line, "ooe-room: %u %u:%u:%u state %u at %d,%d hp %u flags %x entities %u map %u,%u", frame / 60u,
                 U8(0x020FFCB9u), sTestSector, sTestRoom, U32(GAME_STATE), (int)U32(PLAYER_X) >> 12,
                 (int)U32(PLAYER_Y) >> 12, U16(PLAYER_STATS + 4u), U32(GAME_FLAGS), alive, U16(MAP_X), U16(MAP_X + 4u));
        pc_host->log(line);
    }
    if (frame >= 150u && frame < 270u) {
        unsigned int main = (U16(0x04000050u) >> 6) & 3u, sub = (U16(0x04001050u) >> 6) & 3u;
        unsigned int sounding = (unsigned int)__builtin_popcount(pc_snd_channel_status() & 0xFFFFu);
        channels = sounding > channels ? sounding : channels;
        blend |= (main == 1u ? 1u : main != 0u ? 2u : 0u) | (sub == 1u ? 4u : sub != 0u ? 8u : 0u);
        fog |= (U16(0x04000060u) >> 7) & 1u;
        affine |= (unsigned int)Affine(0x04000000u) | (unsigned int)Affine(0x04001000u) << 1;
    } else if (frame == 270u) {
        snprintf(line, sizeof line, "ooe-scan: %d:%d:%d blend %x fog %u affine %u channels %u", sTestArea, sTestSector, sTestRoom,
                 blend, fog, affine, channels);
        pc_host->log(line);
    }
}

// The test glyphs, equipped and in the sleeve in use. Kept so: loading the room empties the slots
static void EquipTestGlyphs(void) {
    static const unsigned char slot[3] = {0x10, 0x12, 0x16};
    unsigned int sleeve = PLAYER_STATS + 0x12u * (U8(GLYPH_SLEEVE) + 1u);
    for (unsigned int i = 0; i < 3; i++) {
        if (sTestGlyphs[i] >= 0) {
            U16(PLAYER_STATS + slot[i]) = U16(sleeve + slot[i]) = (unsigned short)sTestGlyphs[i];
        }
    }
}

// The SDK layer's hook at each vblank interrupt (sdk/nitro/os/os_interrupt.c, weak there). In a test room the player
// can't die: HP, MP and hearts are their maximums again
void pc_debug_vblank(void) {
    if (!sTestStarted) {
        return;
    }
    TestRoomReport();
    if (U32(GAME_STATE) == 8u) {
        EquipTestGlyphs();
    }
    U16(PLAYER_STATS + 6u) = 999; // more than any hit takes: some bosses take over 128 at once
    for (unsigned int i = 0; i < 3; i++) {
        unsigned int at = PLAYER_STATS + 4u + i * 4u;
        if (U16(at + 2u) != 0) {
            U16(at) = U16(at + 2u);
        }
    }
}

static int ParseInt(const char **s, int *out) {
    int v = 0, digits = 0;
    while (**s >= '0' && **s <= '9') {
        v = v * 10 + (*(*s)++ - '0');
        digits++;
    }
    if (digits) {
        *out = v;
    }
    if (**s == ':') {
        (*s)++;
    }
    return digits;
}

static void ReadTestRoom(void) {
    const char *s = (const char *)(PcAddress)SETTING_TEST_ROOM;
    if (*s == 0) {
        return;
    }
    int area = -1;
    if (!ParseInt(&s, &area) || !ParseInt(&s, &sTestSector) || !ParseInt(&s, &sTestRoom)) {
        pc_host->log("ooe-test: OOE_TEST_ROOM is <area>:<sector>:<room>[:<x>:<y>[:<file>[:<character>[:<glyphs>]]]]");
        return;
    }
    ParseInt(&s, &sTestX);
    ParseInt(&s, &sTestY);
    ParseInt(&s, &sTestFile);
    ParseInt(&s, &sTestCharacter);
    for (int i = 0; i < 3; i++) {
        ParseInt(&s, &sTestGlyphs[i]);
    }
    while (sTestFlagCount < 8 && ParseInt(&s, &sTestFlags[sTestFlagCount]) && (unsigned int)sTestFlags[sTestFlagCount] < 128u) {
        sTestFlagCount++;
    }
    sTestArea = area;
}

static void PatchTestRoom(void) {
    volatile unsigned int *code = (volatile unsigned int *)(PcAddress)TEST_STATE;
    if (code[0] != 0xE92D4038u || code[1] != Bl(TEST_STATE + 4u, 0x0202D8D0u)) {
        pc_host->log("ooe-test: overlay 20's state isn't as expected, so no test room");
        return;
    }
    code[0] = 0xe51ff004u; // ldr pc, [pc, #-4]
    code[1] = (unsigned int)(PcAddress)ooe_test_room_state;
    ooe_clear_code_cache(TEST_STATE, TEST_STATE + 8u);
}

void NitroMain(void) {
    if (!Load()) {
        return;
    }
    ReadOverlayTable();
    ooe_redirect_gx_ports(0x01ff8000u, 0x02000000u);
    ooe_redirect_gx_ports(Read32(0x28), Read32(0x28) + Read32(0x2c));
    RedirectBases();
    Patch();
    ooe_patch_speed();
    ReadTestRoom();
    ooe_clear_code_cache(0x01ff8000u, 0x02000000u);
    ooe_clear_code_cache(0x02000000u, 0x02400000u);
    pc_host->log("ooe: game code loaded and patched, starting it");
    ((void (*)(void))(PcAddress)CRT0_INIT)();
    ((void (*)(void))(PcAddress)CRT0_STARTUP)();
    ((void (*)(void))(PcAddress)CRT0_SINIT)();
    ((void (*)(void))(PcAddress)GAME_MAIN)();
    Fail("ooe: the game's main returned");
}
