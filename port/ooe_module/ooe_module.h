// ooe-mister: the OoE module's own parts (port/ooe_module), apart from NitroSDK-PC's SDK layer
#ifndef OOE_MODULE_H
#define OOE_MODULE_H

#include "nitrosdk_pc/host_api.h"

extern const PcHostApi *pc_host;

// A game function whose entry jumps to the module's C: its DS address, with bit 0 set for Thumb
typedef struct OoePatch {
    unsigned int addr;
    void *fn;
} OoePatch;

// Made by tools/ooe_module/gen_glue.py
extern const OoePatch ooe_patches[];
extern const unsigned int ooe_patch_count;

// The same for functions in an overlay, patched each time it is loaded (ooe_boot.c, ooe_is_overlay)
typedef struct OoeOverlayPatch {
    unsigned int overlay, addr;
    void *fn;
} OoeOverlayPatch;
extern const OoeOverlayPatch ooe_overlay_patches[];
extern const unsigned int ooe_overlay_patch_count;

// Code written to memory (overlays, the patches) runs only once the A9's instruction cache forgets the old bytes
void ooe_clear_code_cache(unsigned int start, unsigned int end);

// Moves the 3D ports' addresses in newly loaded ARM code to the host's alias (ooe_boot.c)
void ooe_redirect_gx_ports(unsigned int start, unsigned int end);
// Whether this is exactly where one of the ROM's overlays goes, logged when it is (ooe_boot.c)
int ooe_is_overlay(unsigned int start, unsigned int size);

// The game functions that run as C for speed (ooe_speed.c), patched once its code is in memory
void ooe_patch_speed(void);

#endif
