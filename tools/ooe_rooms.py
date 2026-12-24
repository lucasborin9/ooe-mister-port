#!/usr/bin/env python3
"""Every room of OoE from the player's own extracted ROM, to choose rooms for the room tests (docs/room-test.md).

    ooe_rooms.py <decomp/extracted>

By DSVEdit's layout (LagoLunatic/DSVEdit, MIT; docs/ooe-facts.md): the area list, each area's sector pointers, each
sector's room pointers (its room overlay loaded). A room is 32 bytes: word 2 its layer list (4 of 16 bytes: z, scroll
mode, opacity, -, ..., word 3 the metadata, which starts with the width and height in screens), word 5 its entity list
(12 bytes each: x, y, uid, type, subtype, -, var A, var B; ends at x = 0x7FFF). Type 1 is an enemy, 2 a special object.
One line a room: area:sector:room, screens, enemies, entities, translucent layers' opacities, then what is in it:
bosses, a save point, a warp, boss doors, each with its place."""
import re, struct, sys
X = sys.argv[1]
AREAS = [("Dracula's Castle", [65, 66, 68, 69, 70, 71, 72, 73, 76, 77, 74, 75, 67]), ("Wygol Village", [40, 41]), ("Ecclesia", [42]),
         ("Training Hall", [43]), ("Ruvas Forest", [44]), ("Argila Swamp", [45]), ("Kalidus Channel", [46, 47]),
         ("Somnus Reef", [48, 49]), ("Minera Prison Island", [50, 51, 52]), ("Lighthouse", [53]), ("Tymeo Mountains", [54, 55]),
         ("Tristis Pass", [56, 57]), ("Large Cavern", [58]), ("Giant's Dwelling", [59]), ("Mystery Manor", [60]),
         ("Misty Forest Road", [61]), ("Oblivion Ridge", [62, 63]), ("Skeleton Cave", [64]), ("Monastery", [78, 79]),
         ("Epilogue, Boss Rush, Practice", [80, 81, 82, 83, 84, 85])]
BOSS = {0x67: 'Jiang Shi', 0x6B: 'Giant Skeleton', 0x6C: 'Arthroverta', 0x6D: 'Brachyura', 0x6E: 'Maneater', 0x6F: 'Rusalka',
        0x70: 'Goliath', 0x71: 'Gravedorcus', 0x72: 'Albus', 0x73: 'Barlowe', 0x74: 'Wallman', 0x75: 'Blackmore', 0x76: 'Eligor',
        0x77: 'Death', 0x78: 'Dracula'}
THING = {0x34: 'warp', 0x46: 'save', 0x4B: 'boss door', 0x11: 'Boss Rush portal'}
ov, cur = {}, None
for l in open(X + '/arm9_overlays/overlays.yaml'):
    m = re.match(r'\s*- id: (\d+)', l)
    if m: cur = ov.setdefault(int(m[1]), {})
    m = re.match(r'\s*(base_address|file_name): (\S+)', l)
    if m and cur is not None: cur[m[1]] = m[2]
main = (0x02000000, open(X + '/arm9/arm9.bin', 'rb').read())
mem = [main]
def load(i): return (int(ov[i]['base_address'], 0), open(X + '/arm9_overlays/' + ov[i]['file_name'], 'rb').read())
def rd(a, n):
    for base, data in mem:
        if base <= a and a + n <= base + len(data): return data[a - base:a - base + n]
def u32(a):
    b = rd(a, 4); return struct.unpack('<I', b)[0] if b else 0
ptr = lambda p: 0x02000000 <= p < 0x02400000
areas = load(19)   # the sector lists; most room headers are in overlay 22
game = load(22)
mem = [main, areas]
for area, (name, overlays) in enumerate(AREAS):
    sectors = u32(0x020ECDDC + area * 4)
    for s, o in enumerate(overlays):
        mem = [main, areas, game, load(o)]
        rooms, end = u32(sectors + s * 4), u32(sectors + s * 4 + 4) if s + 1 < len(overlays) else 0
        r = 0
        while rooms + r * 4 != end and ptr(room := u32(rooms + r * 4)) and rd(room, 32):
            best, clear, found, enemies, total = (0, 0), [], [], 0, 0
            layers, ents = u32(room + 8), u32(room + 20)
            for i in range(4):
                e = rd(layers + i * 16, 16)
                md = rd(u32(layers + i * 16 + 12), 2) if e else None
                if md and 0 < md[0] <= 16 and 0 < md[1] <= 16:
                    if md[0] * md[1] > best[0] * best[1]: best = (md[0], md[1])
                    if e[2] < 0x1F: clear.append('%02x' % e[2])
            while total < 300 and (e := rd(ents + total * 12, 12)):
                x, y, uid, typ, sub, _, a, b = struct.unpack('<hhBBBBHH', e)
                if x == 0x7FFF: break
                total += 1
                enemies += typ == 1
                n = BOSS.get(sub) if typ == 1 else THING.get(sub) if typ == 2 else None
                if n and not (sub == 0x6B and typ == 1 and a != 1): found.append('%s@%d,%d' % (n.replace(' ', '_'), x, y))
            print('%d:%d:%d %dx%d %d %d %s %s' % (area, s, r, *best, enemies, total, ','.join(clear) or '-', ' '.join(found)))
            r += 1
        print('# %d:%d %s, overlay %d: %d rooms' % (area, s, name, o, r))
