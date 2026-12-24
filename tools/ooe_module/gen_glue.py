"""Writes the DoS module's glue between the game's own ARM code and the module's C (docs/native-port-plan.md, M4).

  patches:  each game function (named in the decomp's symbols) that the module defines, by the same name or through
            extra_patches.txt, is patched at start to jump to the module's version (ooe_patches in OUT_C)
            An overlay's symbols (--overlay N:FILE) give patches that are made each time that overlay is loaded
            (ooe_overlay_patches): OoE has the wireless library in overlay 39
  veneers:  each function or variable the module uses but doesn't define, where the game has it by name, is reached at
            the game's own address (OUT_S)
  stubs:    the rest stop the game, naming themselves, as NitroSDK-PC's gen_stubs does (OUT_C)

keep_native.txt names game functions never patched, though the module defines them (such as the SDK layer's overlay
steps, which assume overlays built into the module, where DoS loads its own from the ROM).

    gen_glue.py --nm NM --object PARTIAL.o --runtime LIBGCC.a --symbols FILE [--symbols FILE ...]
                --extra extra_patches.txt --keep keep_native.txt --out-c glue.c --out-s glue.s --report glue.txt
"""
import argparse
import re
import subprocess

SYM = re.compile(r"^(\S+) kind:(function|data|bss)(?:\(([^)]*)\))? addr:0x([0-9a-fA-F]+)")
UNNAMED = re.compile(r"^(func|data|bss|_dsd)_|^\.L|@")
LINKER = re.compile(r"^OVERLAY_\d+_ID$|^_GLOBAL_OFFSET_TABLE_$|^__(start|stop)_[A-Za-z_][A-Za-z0-9_]*$")
# What the module's own start provides, never patched or veneered
OWN = {"NitroMain", "nitrosdk_pc_module_init", "nitrosdk_pc_module_interrupt", "nitrosdk_pc_module_sdk_code",
       "nitrosdk_pc_module_options", "ooe_patches", "ooe_patch_count", "ooe_overlay_patches", "ooe_overlay_patch_count"}


def nm(tool, path, *options):
    out = subprocess.run([tool, *options, "--format=posix", path], check=True, capture_output=True, text=True).stdout
    rows = []
    for line in out.splitlines():
        parts = line.split()
        if len(parts) >= 2 and not parts[0].endswith(":"):
            rows.append((parts[0], parts[1]))
    return rows


def game_symbols(paths):
    """name -> (address with the Thumb bit, kind) for the names the decomp gives, and every function's address
    (named or not) -> the same address with the Thumb bit"""
    out, functions = {}, {}
    for path in paths:
        for line in open(path):
            m = SYM.match(line.strip())
            if not m:
                continue
            name, kind, attrs, addr = m.group(1), m.group(2), m.group(3) or "", int(m.group(4), 16)
            if kind == "function":
                functions[addr] = addr | (1 if attrs.startswith("thumb") else 0)
            if UNNAMED.search(name):
                continue
            if kind == "function" and attrs.startswith("thumb"):
                addr |= 1
            out.setdefault(name, (addr, kind))
    return out, functions


def pairs(path):
    out = []
    for line in open(path):
        line = line.split("#", 1)[0].split()
        if line:
            out.append(line)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--nm", required=True)
    ap.add_argument("--object", required=True)
    ap.add_argument("--runtime", required=True)
    ap.add_argument("--symbols", action="append", required=True)
    ap.add_argument("--overlay", action="append", default=[], help="N:symbols.txt")
    ap.add_argument("--extra", required=True)
    ap.add_argument("--keep", required=True)
    ap.add_argument("--out-c", required=True)
    ap.add_argument("--out-s", required=True)
    ap.add_argument("--report", required=True)
    a = ap.parse_args()

    rows = nm(a.nm, a.object)
    defined = {n for n, t in rows if t in ("T", "W")}
    undefined = {n for n, t in rows if t == "U"}
    # The SDK layer's weak variables (OS_IRQTable and the like) stand in for a game module's own: where the game has the
    # variable, it is the game's, at its address
    weak_data = {n for n, t in rows if t in ("V", "v")}
    runtime = {n for n, t in nm(a.nm, a.runtime, "--defined-only") if t in "TWD"}
    game, functions = game_symbols(a.symbols)
    keep = {p[0] for p in pairs(a.keep)}
    rows_extra = pairs(a.extra)
    extra = {p[0]: p[1] for p in rows_extra if p[0] != "data"}
    # "data NAME 0xADDR": a variable of the game's that the module uses, where the decomp hasn't named it
    for p in rows_extra:
        if p[0] == "data":
            game[p[1]] = (int(p[2], 16), "data")

    patches = []  # (game name, address, C function)
    for name, (addr, kind) in sorted(game.items(), key=lambda kv: kv[1][0]):
        if kind != "function" or name in keep or name in OWN:
            continue
        fn = extra.get(name, name if name in defined else None)
        if fn is not None:
            patches.append((name, addr, fn))
    # Extra patches by address, for functions the decomp hasn't named
    for key, fn in sorted(extra.items()):
        if key.startswith("0x") and key.endswith("+"):
            # A point inside a function, for debugging: the patch replaces the instruction there
            patches.append((f"point_{key[2:-1]}", int(key[2:-1], 16), fn))
        elif key.startswith("0x"):
            addr = int(key, 16)
            if addr not in functions:
                raise SystemExit(f"extra_patches: {key} is no function's address in the decomp's symbols")
            patches.append((f"func_{addr:08x}", functions[addr], fn))
    overlay_patches = []  # (overlay, game name, address, C function)
    for spec in a.overlay:
        n, path = spec.split(":", 1)
        named, _ = game_symbols([path])
        for name, (addr, kind) in sorted(named.items(), key=lambda kv: kv[1][0]):
            fn = extra.get(name, name if name in defined else None)
            if kind == "function" and name not in keep and name not in OWN and fn is not None:
                overlay_patches.append((int(n), name, addr, fn))
                game.setdefault(name, (addr, kind))
    missing_extra = sorted(n for n in extra if n not in game and not n.startswith("0x"))  # 0x...+ are points

    veneers, stubs = [], []
    for name in sorted(weak_data):
        if name in game and game[name][1] != "function":
            veneers.append((name,) + game[name])
    for name in sorted(undefined - runtime - OWN):
        if LINKER.search(name):
            continue
        if name in game:
            veneers.append((name,) + game[name])
        else:
            stubs.append(name)

    c = ["// Generated by tools/ooe_module/gen_glue.py from the decomp's symbols: do not edit", "",
         '#include "ooe_module.h"', "", "void pc_unimplemented(const char *name);", ""]
    for fn in sorted({p[-1] for p in patches + overlay_patches}):
        c.append(f"extern void {fn}(void);")
    c += ["", "const OoePatch ooe_patches[] = {"]
    for name, addr, fn in patches:
        c.append(f"    {{0x{addr:08x}u, (void *){fn}}}, // {name}")
    if not patches:
        c.append("    {0, 0},")
    c += ["};", f"const unsigned int ooe_patch_count = {len(patches)};", ""]
    c.append("const OoeOverlayPatch ooe_overlay_patches[] = {")
    for n, name, addr, fn in overlay_patches:
        c.append(f"    {{{n}, 0x{addr:08x}u, (void *){fn}}}, // {name}")
    if not overlay_patches:
        c.append("    {0, 0, 0},")
    c += ["};", f"const unsigned int ooe_overlay_patch_count = {len(overlay_patches)};", ""]
    for name in stubs:
        c.append(f'__attribute__((weak)) void {name}(void) {{ pc_unimplemented("{name}"); }}')
    open(a.out_c, "w").write("\n".join(c) + "\n")

    s = ["@ Generated by tools/ooe_module/gen_glue.py: the game's own functions and variables at their DS addresses",
         "    .syntax unified", "    .text", "    .arm"]
    for name, addr, kind in veneers:
        if kind == "function":
            s += [f"    .globl {name}", f"    .type {name}, %function", "    .p2align 2", f"{name}:",
                  "    ldr pc, 1f", f"1:  .word 0x{addr:08x}", f"    .size {name}, . - {name}"]
        else:
            s += [f"    .globl {name}", f"    .set {name}, 0x{addr:08x}"]
    open(a.out_s, "w").write("\n".join(s) + "\n")

    r = [f"patches {len(patches)}"] + [f"  patch {n} 0x{x:08x} -> {f}" for n, x, f in patches]
    r += [f"  patch ov{n:03d}:{name} 0x{x:08x} -> {f}" for n, name, x, f in overlay_patches]
    r += [f"veneers {len(veneers)}"] + [f"  veneer {n} 0x{x:08x} {k}" for n, x, k in veneers]
    r += [f"extra names not in the game's symbols: {' '.join(missing_extra) or 'none'}"]
    r += [f"stubs {len(stubs)}: {' '.join(stubs)}"]
    r += [f"summary: {len(patches)} patched, {len(overlay_patches)} in overlays, {len(veneers)} veneers, {len(stubs)} stubs"]
    open(a.report, "w").write("\n".join(r) + "\n")


if __name__ == "__main__":
    main()
