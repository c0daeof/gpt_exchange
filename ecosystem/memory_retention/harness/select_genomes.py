import struct, csv, math
from pathlib import Path
TOTAL_GENES = 78*32 + 32 + 32*13 + 13 + 2
REC_FMT = '<IIIIIiiii i' + str(TOTAL_GENES) + 'i'
REC_SIZE = 5*4 + 5*4 + TOTAL_GENES*4
assert REC_SIZE == 11876, REC_SIZE
def load_capture(path, variant, divisor):
    data = Path(path).read_bytes()
    count = struct.unpack_from('<I', data, 0)[0]
    assert 4 + count*REC_SIZE == len(data), (path, count, len(data))
    out = []
    for i in range(count):
        vals = struct.unpack_from(REC_FMT, data, 4 + i*REC_SIZE)
        pop_seed, div, slot, oid, age = vals[:5]
        energy, food, material, hue, heading = vals[5:10]
        genes = vals[10:]
        assert div == divisor
        out.append({'population_seed': pop_seed, 'source_variant': variant,
                    'source_divisor': div, 'slot': slot, 'organism_id': oid,
                    'age': age, 'energy_raw': energy, 'food_eaten': food,
                    'material_raw': material, 'hue_raw': hue, 'heading_raw': heading,
                    'genes': genes, 'alive': 1})
    return out
def select_group(recs, k=6):
    n = len(recs)
    order = sorted(range(n), key=lambda i: (recs[i]['age'], recs[i]['organism_id']))
    c1 = n // 3
    c2 = 2 * n // 3
    chunks = [order[:c1], order[c1:c2], order[c2:]]
    sel = []
    used = set()
    for ch in chunks:
        if not ch:
            continue
        ch_sorted = sorted(ch, key=lambda i: (recs[i]['food_eaten'], recs[i]['organism_id']))
        cand = [ch_sorted[0], ch_sorted[-1]]
        for i in cand:
            if i not in used:
                used.add(i); sel.append(i)
    # fill to k if needed, preferring spread in food/age among remaining
    if len(sel) < k:
        rest = [i for i in range(n) if i not in used]
        rest.sort(key=lambda i: (recs[i]['food_eaten'], recs[i]['age'], recs[i]['organism_id']))
        for i in rest:
            if len(sel) >= k: break
            sel.append(i); used.add(i)
    return [recs[i] for i in sel[:k]]

seeds = [12345, 23456, 34567]
all_selected = []
meta_rows = []
for seed in seeds:
    group_recs = []
    for variant, div in [('C', 16), ('D', 32)]:
        recs = load_capture(f'/tmp/task13_capture/runs/{variant}_seed{seed}/genome_capture.bin', variant, div)
        group_recs.append(recs)
    sel_c = select_group(group_recs[0], 6)
    sel_d = select_group(group_recs[1], 6)
    sel = sel_c + sel_d
    for r in sel:
        r = dict(r)
        r['genome_id'] = f"g{r['population_seed']}_{r['source_divisor']}_{r['organism_id']}"
        all_selected.append(r)
        meta_rows.append({
            'population_seed': r['population_seed'], 'organism_id': r['organism_id'],
            'genome_id': r['genome_id'], 'source_variant': r['source_variant'],
            'source_divisor': r['source_divisor'], 'slot': r['slot'], 'age': r['age'],
            'energy': r['energy_raw'] / 65536.0, 'food_eaten': r['food_eaten'],
            'material': r['material_raw'] / 65536.0, 'hue': r['hue_raw'] / 65536.0,
            'heading': r['heading_raw'] / 65536.0, 'alive': 1,
            'checkpoint_tick': 100000,
        })
# write selected binary in same record layout
out_bin = Path('/workspaces/the_colony/ecosystem/memory_retention/harness/genomes_selected.bin')
with out_bin.open('wb') as fh:
    fh.write(struct.pack('<I', len(all_selected)))
    for r in all_selected:
        vals = [r['population_seed'], r['source_divisor'], r['slot'], r['organism_id'], r['age'],
                r['energy_raw'], r['food_eaten'], r['material_raw'], r['hue_raw'], r['heading_raw']] + list(r['genes'])
        fh.write(struct.pack(REC_FMT, *vals))
out_meta = Path('/workspaces/the_colony/ecosystem/memory_retention/harness/genomes_metadata.csv')
with out_meta.open('w', newline='') as fh:
    wr = csv.DictWriter(fh, fieldnames=list(meta_rows[0].keys()))
    wr.writeheader(); wr.writerows(meta_rows)
print('selected', len(all_selected), 'bin size', out_bin.stat().st_size)
for seed in seeds:
    rs = [r for r in meta_rows if r['population_seed'] == seed]
    for sv in ['C', 'D']:
        g = [r for r in rs if r['source_variant'] == sv]
        print(seed, sv, 'n', len(g), 'age', min(r['age'] for r in g), max(r['age'] for r in g),
              'food', min(r['food_eaten'] for r in g), max(r['food_eaten'] for r in g),
              'energy', round(min(r['energy'] for r in g), 2), round(max(r['energy'] for r in g), 2))
        print('  ages', [r['age'] for r in g], 'food', [r['food_eaten'] for r in g])
