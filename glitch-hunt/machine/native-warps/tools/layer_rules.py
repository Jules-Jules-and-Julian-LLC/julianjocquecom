#!/usr/bin/env python3
"""Combine every DESIGNED entrance with every scene layer the game itself can add (Play_Init, z_play.c:2105-2226).
effective entrance = save.entrance + sceneLayer, sceneLayer = (cutsceneIndex & 0xF) + 1 for cutsceneIndex 0xFFF0..0xFFFF.
Part 1: the layers Play_Init forces by itself from weekEventReg (no player trick needed).
Part 2: all 16 cutscene layers x all designed layer-0 entrances (what an inherited nextCutsceneIndex would do).
usage: layer_rules.py BUILD_DIR OUT_DIR"""
import csv, sys, json
b, out = sys.argv[1], sys.argv[2]
rows = {int(r['entrance'], 16): r for r in csv.DictReader(open(b + '/entrances_full.csv'))}
names = {}
for r in csv.DictReader(open(b + '/entrances_by_spawn.csv')):
    names[int(r['scene_idx'], 16)] = r['scene_name']
idx = {v: k for k, v in names.items()}
def res(e):
    r = rows[e & 0xFFFF]
    return r['class'], r['console_outcome'], (r['abs_scene'], r['spawnNum'], r['flags']) if r['sceneId'] != '' else None
# Play_Init rules: (entrance scene name, forced layer, condition)   z_play.c:2108-2145
rules = [('Z2_12HAKUGINMAE', 1, 'Snowhead Temple cleared'), ('Z2_14YUKIDAMANOMITI', 1, 'Snowhead Temple cleared'),
         ('Z2_13HUBUKINOMITI', 1, 'Snowhead Temple cleared'), ('Z2_16GORON_HOUSE', 1, 'Snowhead Temple cleared'),
         ('Z2_GORONRACE', 1, 'Snowhead Temple cleared'), ('Z2_21MITURINMAE', 2, 'Woodfall Temple cleared'),
         ('Z2_IKANA', 3, 'Stone Tower Temple cleared'), ('Z2_30GYOSON', 1, 'Great Bay Temple cleared'),
         ('Z2_31MISAKI', 1, 'Great Bay Temple cleared'), ('Z2_00KEIKOKU', 5, 'no Ocarina of Time (first cycle), spawn != 10')]
with open(out + '/forced_layers.csv', 'w', newline='') as f:
    w = csv.writer(f)
    w.writerow(['entrance_scene', 'condition', 'forced_layer', 'spawn', 'layer0_entrance', 'effective_entrance', 'class', 'console_outcome', 'lands_scene', 'lands_spawn', 'flags'])
    nbad = 0
    for nm, layer, cond in rules:
        s = idx[nm]
        for sp in range(32):
            e = (s << 9) | (sp << 4)
            if rows[e]['class'] != 'DESIGNED':
                continue
            if nm == 'Z2_00KEIKOKU' and sp == 10:
                continue
            c, o, r = res(e + layer)
            if c != 'DESIGNED':
                nbad += 1
            w.writerow([nm, cond, layer, sp, '%04X' % e, '%04X' % (e + layer), c, o] + (list(r) if r else ['', '', '']))
# winter->spring / poisoned->cleared scene swap keeps spawn and layer bits (z_play.c:2146)
swaps = [('Z2_10YUKIYAMANOMURA', 'Z2_10YUKIYAMANOMURA2'), ('Z2_11GORONNOSATO', 'Z2_11GORONNOSATO2'), ('Z2_17SETUGEN', 'Z2_17SETUGEN2'), ('Z2_20SICHITAI', 'Z2_20SICHITAI2')]
swapbad = []
for a, bb in swaps:
    for low in range(512):
        ea, eb = (idx[a] << 9) | low, (idx[bb] << 9) | low
        if rows[ea]['class'] == 'DESIGNED' and rows[eb]['class'] != 'DESIGNED':
            swapbad.append(('%04X' % ea, '%04X' % eb, a, bb, rows[eb]['class'], rows[eb]['console_outcome'], rows[eb]['abs_scene'], rows[eb]['spawnNum']))
# Part 2
tot = bad = 0
kinds = {}
with open(out + '/designed_plus_layer.csv', 'w', newline='') as f:
    w = csv.writer(f)
    w.writerow(['layer0_entrance', 'entrance_scene', 'spawn', 'designed_layers', 'per_layer_1to16 (D designed | scene:spawn it lands on | outcome code)'])
    for e in range(0, 0x10000, 16):
        if rows[e]['class'] != 'DESIGNED':
            continue
        nd = sum(1 for l in range(16) if rows[e + l]['class'] == 'DESIGNED')
        cells = []
        for l in range(1, 17):
            c, o, r = res(e + l)
            tot += 1
            if c == 'DESIGNED':
                cells.append('D')
            else:
                bad += 1
                kinds[o] = kinds.get(o, 0) + 1
                cells.append(('%s:%s' % (r[0].replace('SCENE_', ''), r[1])) if r else o)
        w.writerow(['%04X' % e, names[e >> 9], (e >> 4) & 31, nd, ' '.join(cells)])
summ = dict(forced_layer_rows_not_designed=nbad, swap_not_designed=swapbad, designed_spawns_x_16_layers=tot, not_designed=bad, not_designed_outcomes=kinds)
json.dump(summ, open(out + '/layer_summary.json', 'w'), indent=1)
print(json.dumps(summ, indent=1))
