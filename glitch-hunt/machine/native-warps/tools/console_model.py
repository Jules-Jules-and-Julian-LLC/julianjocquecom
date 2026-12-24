#!/usr/bin/env python3
"""Console memory model of the entrance table (Majora's Mask N64 US), built from source only.

Parses src/code/z_scene_table.c of the decompilation (read-only), lays its initialised data out
at the console addresses given by tools/disasm/n64-us/files_code.csv (big-endian, 4-byte pointers,
objects in source order), then walks Entrance_GetTableEntry() (z_scene_table.c:2678-2684) for all
65536 entrance values exactly as the console would: no bounds checks, reads fall into whatever
data follows.

No ROM is needed.  Reads that leave the modelled bytes are classified by address space; reads
into code/unknown RAM are reported as NEEDS_RAM and can be resolved later with
    --mem FILE:HEXADDR   (raw big-endian bytes, e.g. the decompressed `code` file at 800A5AC0,
                          or a full 8 MB RDRAM dump at 80000000)

Outputs (in --out dir):
    entrances_full.csv         65536 rows (large; not committed)
    entrances_by_spawn.csv     one row per (scene index, spawn) = 4096 rows, compact
    undesigned_resolving.csv   every NOT-designed entrance value that still resolves to a table entry
    layout.csv                 address of every object of z_scene_table.c .data
    counts.h                   per-(scene,spawn) layer counts for the native harness
    summary.json
"""
import argparse, csv, json, os, re, struct, sys

DATA_START = 0x801C3CA0   # files_code.csv: .data of src/code/z_scene_table
DATA_END = 0x801C5C50     # .data of src/code/z_schedule (next file)
RODATA_START = 0x801DE020  # .rodata of src/code/z_scene_table (the "Z2_..." strings)
RODATA_END = 0x801DE5C0
RAM_SIZE = 0x800000        # MM requires the Expansion Pak: 8 MB


def strip_comments(s):
    s = re.sub(r'/\*.*?\*/', lambda m: ' ' * len(m.group(0)) if '\n' not in m.group(0) else re.sub(r'[^\n]', ' ', m.group(0)), s, flags=re.S)
    s = re.sub(r'//[^\n]*', '', s)
    return s


def parse(mm):
    hdr = open(os.path.join(mm, 'include/tables/scene_table.h')).read()
    scenes = []  # (enum, segname or None)
    for m in re.finditer(r'DEFINE_SCENE(_UNSET)?\(([^,\)]+)(?:,\s*([A-Za-z0-9_]+))?', strip_comments(hdr)):
        if m.group(1):
            scenes.append((m.group(2).strip(), None))
        else:
            scenes.append((m.group(3).strip(), m.group(2).strip()))
    scene_val = {n: i for i, (n, _) in enumerate(scenes)}
    path = os.path.join(mm, 'src/code/z_scene_table.c')
    raw = open(path).read()
    src = strip_comments(raw)

    def line_of(pos):
        return raw.count('\n', 0, pos) + 1

    objs = []  # in source order
    # gSceneTable
    m = re.search(r'SceneTableEntry gSceneTable\[SCENE_MAX\]', src)
    objs.append(dict(kind='scenetable', name='gSceneTable', line=line_of(m.start()), size=len(scenes) * 16))
    pat = re.compile(r'static\s+(EntranceTableEntry\*?|SceneEntranceTableEntry)\s+(\w+)\[\]\s*=\s*\{(.*?)\};', re.S)
    for m in pat.finditer(src):
        typ, name, body = m.group(1), m.group(2), m.group(3)
        ln = line_of(m.start())
        if typ == 'EntranceTableEntry':
            ents = []
            for e in re.finditer(r'\{\s*(-?)\s*(\w+)\s*,\s*(\w+)\s*,\s*(0x[0-9A-Fa-f]+|\d+)\s*\}', body):
                sid = scene_val[e.group(2)]
                if e.group(1):
                    sid = -sid
                spn = scene_val[e.group(3)] if e.group(3) in scene_val else int(e.group(3), 0)  # one entry spells spawn 7 as SCENE_KAKUSIANA
                ents.append((sid, spn, int(e.group(4), 0)))
            objs.append(dict(kind='entries', name=name, line=ln, entries=ents, size=4 * len(ents)))
        elif typ == 'EntranceTableEntry*':
            names = [x.strip() for x in body.split(',') if x.strip()]
            objs.append(dict(kind='ptrs', name=name, line=ln, ptrs=names, size=4 * len(names)))
        else:
            rows = []
            for e in re.finditer(r'SCENE_ENTRANCE(_NONE)?\(\s*(?:(\w+)\s*,\s*"([^"]*)")?\s*\)', body):
                if e.group(1):
                    rows.append((None, None))
                else:
                    rows.append((e.group(2), e.group(3)))
            objs.append(dict(kind='scenes', name=name, line=ln, rows=rows, size=12 * len(rows)))
    return scenes, objs, raw


class Mem:
    def __init__(self):
        self.b = {}       # addr -> byte
        self.sym = []     # (start, end, name)
        self.overlays = []

    def put(self, addr, data):
        for i, v in enumerate(data):
            self.b[addr + i] = v

    def known(self, addr, n):
        return all((addr + i) in self.b for i in range(n))

    def rd(self, addr, n):
        if self.known(addr, n):
            return bytes(self.b[addr + i] for i in range(n))
        for base, data in self.overlays:
            if base <= addr and addr + n <= base + len(data):
                return data[addr - base:addr - base + n]
        return None


def classify_addr(a):
    """Address-space class of a virtual address on the console (no TLB entries are set up for
    low addresses by the game)."""
    if a < 0x80000000 or a >= 0xC0000000:
        return 'TLB_MISS'            # KUSEG / KSSEG / KSEG3 with no mapping -> exception -> crash screen
    phys = a & 0x1FFFFFFF
    if phys < RAM_SIZE:
        return 'RAM'
    if 0x10000000 <= phys < 0x1FC00000:
        return 'CART_ROM'            # direct read of cartridge ROM through the PI bus
    if 0x03F00000 <= phys < 0x05000000:
        return 'HW_REG'
    return 'OPEN_BUS'                # unmapped physical address; no exception, value not defined


def load_symbols(mm):
    syms = []
    for fn, kind in (('variables.txt', 'var'), ('functions.txt', 'func')):
        p = os.path.join(mm, 'tools/disasm/n64-us', fn)
        for line in open(p):
            m = re.match(r'(\w+) = 0x([0-9A-Fa-f]+);(?: // (.*))?', line)
            if m:
                syms.append((int(m.group(2), 16), m.group(1), kind))
    syms.sort()
    return syms


def sym_at(syms, addrs, a):
    import bisect
    a = (a & 0x1FFFFFFF) | 0x80000000
    i = bisect.bisect_right(addrs, a) - 1
    if i < 0:
        return '?'
    base, name, kind = syms[i]
    if a - base > 0x4000:
        return '?'
    return '%s+0x%X(%s)' % (name, a - base, kind)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--mm', default='/home/user/zeldaret/mm')
    ap.add_argument('--out', default='build')
    ap.add_argument('--mem', action='append', default=[], help='FILE:HEXADDR raw big-endian memory to resolve NEEDS_RAM')
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)
    scenes, objs, raw = parse(args.mm)
    syms = load_symbols(args.mm)
    saddrs = [s[0] for s in syms]

    # ---- layout: source order, 4-byte alignment (everything is already a multiple of 4)
    addr = DATA_START
    by_name = {}
    for o in objs:
        o['addr'] = addr
        by_name[o['name']] = o
        addr += o['size']
    data_end_model = addr
    pad = DATA_END - data_end_model
    layout_ok = 0 <= pad < 16
    # rodata strings
    st = by_name['sSceneEntranceTable']
    raddr = RODATA_START
    str_addr = {}
    for (t, nm) in st['rows']:
        if nm is not None:
            str_addr[nm] = raddr
            raddr += (len(nm) + 1 + 3) & ~3
    rodata_ok = 0 <= RODATA_END - raddr < 16

    mem = Mem()
    for spec in args.mem:
        fn, base = spec.rsplit(':', 1)
        mem.overlays.append((int(base, 16), open(fn, 'rb').read()))
    for o in objs:
        if o['kind'] == 'entries':
            mem.put(o['addr'], b''.join(struct.pack('>bbH', *e) for e in o['entries']))
        elif o['kind'] == 'ptrs':
            mem.put(o['addr'], b''.join(struct.pack('>I', by_name[n]['addr']) for n in o['ptrs']))
        elif o['kind'] == 'scenes':
            buf = b''
            for (t, nm) in o['rows']:
                if t is None:
                    buf += struct.pack('>III', 0, 0, 0)
                else:
                    # u32 tableCount:8 is the top byte on a big-endian target
                    buf += struct.pack('>III', (len(by_name[t]['ptrs']) & 0xFF) << 24, by_name[t]['addr'], str_addr[nm])
            mem.put(o['addr'], buf)
        elif o['kind'] == 'scenetable':
            # romStart/romEnd come from the linker (ROM needed); the other bytes are zero or known,
            # but nothing in this model depends on them, so leave unknown (-> NEEDS_RAM).
            pass
    # data that follows the table in the `code` segment, taken from source (see README):
    #   z_schedule.c:238 sScheduleCmdHandlers[19] (function addresses from functions.txt)
    sched = ['Schedule_CheckWeekEventRegS', 'Schedule_CheckWeekEventRegL', 'Schedule_CheckTimeRangeS',
             'Schedule_CheckTimeRangeL', 'Schedule_ReturnValueL', 'Schedule_ReturnNone', 'Schedule_ReturnEmpty',
             'Schedule_Nop', 'Schedule_CheckMiscS', 'Schedule_ReturnValueS', 'Schedule_CheckNotInSceneS',
             'Schedule_CheckNotInSceneL', 'Schedule_CheckNotInDayS', 'Schedule_CheckNotInDayL', 'Schedule_ReturnTime',
             'Schedule_CheckBeforeTimeS', 'Schedule_CheckBeforeTimeL', 'Schedule_BranchS', 'Schedule_BranchL']
    fa = {n: a for a, n, k in syms if k == 'func'}
    mem.put(0x801C5C50, b''.join(struct.pack('>I', fa[n]) for n in sched))
    #   alignment padding between z_scene_table .data and z_schedule .data
    mem.put(data_end_model, bytes(DATA_END - data_end_model))
    #   z_schedule.c:260 sScheduleCmdSizes[19] (sizeof of the 19 packed command structs; values printed by a
    #   native build of the same headers) + padding up to z_skelanime .data at 0x801C5CB0
    sizes = [4, 5, 6, 7, 3, 1, 1, 4, 3, 2, 4, 5, 4, 5, 6, 4, 5, 2, 3]
    mem.put(0x801C5C9C, bytes(sizes) + bytes(0x801C5CB0 - 0x801C5C9C - len(sizes)))
    #   z_skelanime.c:1234 sAnimTaskFuncs[6] at 0x801C5CB0 (+ padding to 0x801C5CD0)
    anim = ['AnimTask_LoadPlayerFrame', 'AnimTask_Copy', 'AnimTask_Interp', 'AnimTask_CopyUsingMap',
            'AnimTask_CopyUsingMapInverted', 'AnimTask_ActorMovement']
    mem.put(0x801C5CB0, b''.join(struct.pack('>I', fa[n]) for n in anim) + bytes(8))
    #   z_skin_matrix.c:7 sMtxFClear (identity) at 0x801C5CD0
    ident = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
    mem.put(0x801C5CD0, b''.join(struct.pack('>f', x) for x in ident))
    #   z_sub_s.c:9 sPathDayFlags at 0x801C5D10
    mem.put(0x801C5D10, b''.join(struct.pack('>h', x) for x in [0x40, 0x20, 0x10, 8, 4, 2, 1, 0]))

    with open(os.path.join(args.out, 'layout.csv'), 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(['addr', 'size', 'kind', 'name', 'source_line'])
        for o in objs:
            w.writerow(['%08X' % o['addr'], o['size'], o['kind'], o['name'], o['line']])

    stab = st['addr']
    nscene = len(st['rows'])
    # design info
    design = {}  # scene idx -> list of layer counts per spawn
    for i, (t, nm) in enumerate(st['rows']):
        if t is None:
            design[i] = None
        else:
            design[i] = [len(by_name[p]['entries']) for p in by_name[t]['ptrs']]
    with open(os.path.join(args.out, 'counts.h'), 'w') as f:
        f.write('/* generated by tools/console_model.py from z_scene_table.c; do not edit */\n')
        f.write('#define NW_NUM_SCENES %d\n' % nscene)
        f.write('static const signed char nwSpawnCount[%d] = {' % nscene)
        f.write(','.join(str(-1 if design[i] is None else len(design[i])) for i in range(nscene)) + '};\n')
        f.write('static const unsigned char nwLayerCount[%d][32] = {\n' % nscene)
        for i in range(nscene):
            row = (design[i] or []) + [0] * 32
            f.write(' {' + ','.join(str(x) for x in row[:32]) + '},\n')
        f.write('};\n')

    def owner(a):
        for o in objs:
            if o['addr'] <= a < o['addr'] + o['size']:
                return o
        return None

    def rd32(a):
        """returns (value or None, status)"""
        if a & 3:
            return None, 'ADDR_ERR'
        cls = classify_addr(a)
        if cls != 'RAM':
            return None, cls
        v = mem.rd((a & 0x1FFFFFFF) | 0x80000000, 4)
        if v is None:
            return None, 'NEEDS_RAM'
        return struct.unpack('>I', v)[0], 'OK'

    def scene_name(sid):
        a = abs(sid)
        if a < len(scenes):
            return scenes[a][0] if scenes[a][1] else scenes[a][0] + '(unset)'
        return 'SCENE_OOB_0x%02X' % a

    rows = []
    stats = {}
    for e in range(0x10000):
        s, sp, l = e >> 9, (e >> 4) & 0x1F, e & 0xF
        if s >= nscene:
            cls = 'SCENE_OOB'
        elif design[s] is None:
            cls = 'NULL_TABLE'
        elif sp >= len(design[s]):
            cls = 'SPAWN_OOB'
        elif l >= design[s][sp]:
            cls = 'LAYER_OOB'
        else:
            cls = 'DESIGNED'
        a1 = stab + s * 12 + 4
        p1, st1 = rd32(a1)
        a2 = p2 = a3 = None
        outcome = None
        detail = ''
        res = None
        if st1 != 'OK':
            outcome, detail = st1, 'table ptr @%08X %s' % (a1, sym_at(syms, saddrs, a1))
        else:
            a2 = (p1 + sp * 4) & 0xFFFFFFFF
            p2, st2 = rd32(a2)
            if st2 != 'OK':
                outcome, detail = st2, 'spawn ptr @%08X %s' % (a2, sym_at(syms, saddrs, a2) if st2 == 'NEEDS_RAM' else '')
            else:
                a3 = (p2 + l * 4) & 0xFFFFFFFF
                c3 = classify_addr(a3)
                if c3 != 'RAM':
                    outcome, detail = c3, 'entry @%08X' % a3
                elif a3 & 1:
                    outcome, detail = 'ADDR_ERR', 'entry @%08X (lhu flags unaligned)' % a3
                else:
                    v = mem.rd((a3 & 0x1FFFFFFF) | 0x80000000, 4)
                    if v is None:
                        outcome, detail = 'NEEDS_RAM', 'entry @%08X %s' % (a3, sym_at(syms, saddrs, a3))
                    else:
                        sid, spn, fl = struct.unpack('>bbH', v)
                        res = (sid, spn, fl)
                        outcome = 'RESOLVES'
                        o = owner((a3 & 0x1FFFFFFF) | 0x80000000)
                        detail = (o['name'] + '[%d]' % ((((a3 & 0x1FFFFFFF) | 0x80000000) - o['addr']) // (4 if o['kind'] != 'scenes' else 12))) if o else 'after-table data'
        key = (cls, outcome)
        stats[key] = stats.get(key, 0) + 1
        rows.append((e, s, sp, l, cls, outcome, a1, p1, a2, p2, a3, res, detail))

    # Where Play_SpawnScene (z_play.c:1589-1598) goes for every scene id an entry can hold: gSceneTable[abs id].
    follow = {}
    for r in rows:
        if r[11] is not None:
            follow[abs(r[11][0])] = follow.get(abs(r[11][0]), 0) + 1
    scene_follow = []
    for sid in sorted(follow):
        if sid < len(scenes):
            continue
        row = DATA_START + sid * 16
        raw16 = mem.rd(row, 16)
        o = owner(row + 0xD)
        scene_follow.append(dict(scene_id=sid, values_leading_here=follow[sid], gSceneTable_row_addr='%08X' % row,
                                 row_bytes=raw16.hex() if raw16 else None,
                                 vromStart=('%08X' % struct.unpack('>I', raw16[0:4])[0]) if raw16 else None,
                                 vromEnd=('%08X' % struct.unpack('>I', raw16[4:8])[0]) if raw16 else None,
                                 byte_zeroed_by_unk_D_write='%08X in %s' % (row + 0xD, (o['name'] + '+%d' % (row + 0xD - o['addr'])) if o else '?')))
    hx = lambda v: '' if v is None else '%08X' % v
    with open(os.path.join(args.out, 'entrances_full.csv'), 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(['entrance', 'scene_idx', 'spawn', 'layer', 'class', 'console_outcome', 'tbl_ptr_addr', 'tbl_ptr',
                    'spawn_ptr_addr', 'spawn_ptr', 'entry_addr', 'sceneId', 'abs_scene', 'spawnNum', 'flags', 'detail'])
        for (e, s, sp, l, cls, oc, a1, p1, a2, p2, a3, res, detail) in rows:
            w.writerow(['%04X' % e, '%02X' % s, sp, l, cls, oc, hx(a1), hx(p1), hx(a2), hx(p2), hx(a3)] +
                       ([res[0], scene_name(res[0]), res[1], '%04X' % res[2]] if res else ['', '', '', '']) + [detail])
    with open(os.path.join(args.out, 'undesigned_resolving.csv'), 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(['entrance', 'class', 'sceneId', 'scene', 'spawnNum', 'flags', 'reads'])
        for (e, s, sp, l, cls, oc, a1, p1, a2, p2, a3, res, detail) in rows:
            if cls != 'DESIGNED' and oc == 'RESOLVES':
                w.writerow(['%04X' % e, cls, res[0], scene_name(res[0]), res[1], '%04X' % res[2], detail])
    with open(os.path.join(args.out, 'entrances_by_spawn.csv'), 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(['scene_idx', 'scene_name', 'spawn', 'class', 'designed_layers', 'layers0to15 (D=designed, digit-coded outcome per layer)', 'first_oob_result'])
        code = {'RESOLVES': 'r', 'TLB_MISS': 'X', 'NEEDS_RAM': '?', 'ADDR_ERR': 'A', 'CART_ROM': 'C', 'HW_REG': 'H', 'OPEN_BUS': 'B'}
        for s in range(128):
            for sp in range(32):
                rr = rows[(s << 9) | (sp << 4):((s << 9) | (sp << 4)) + 16]
                nd = sum(1 for r in rr if r[4] == 'DESIGNED')
                pat = ''.join('D' if r[4] == 'DESIGNED' else code[r[5]] for r in rr)
                first = next((r for r in rr if r[4] != 'DESIGNED'), None)
                fr = ''
                if first is not None:
                    fr = ('%s sp%d fl%04X' % (scene_name(first[11][0]), first[11][1], first[11][2])) if first[11] else (first[5] + ' ' + first[12])
                nm = st['rows'][s][1] if s < nscene and st['rows'][s][0] else ('(none)' if s < nscene else '(past table)')
                w.writerow(['%02X' % s, nm, sp, rr[0][4] if nd == 0 else 'DESIGNED', nd, pat, fr])
    summ = dict(layout_ok=layout_ok, data_start='%08X' % DATA_START, data_end_model='%08X' % data_end_model,
                data_end_expected='%08X' % DATA_END, pad=pad, rodata_ok=rodata_ok, rodata_end_model='%08X' % raddr,
                sSceneEntranceTable='%08X' % stab, entrance_scenes=nscene, scene_max=len(scenes),
                objects=len(objs),
                out_of_table_scene_ids=scene_follow,
                designed_entrances=sum(v for (c, o), v in stats.items() if c == 'DESIGNED'),
                stats={'%s/%s' % k: v for k, v in sorted(stats.items())})
    json.dump(summ, open(os.path.join(args.out, 'summary.json'), 'w'), indent=1)
    print(json.dumps(summ, indent=1))


if __name__ == '__main__':
    main()
