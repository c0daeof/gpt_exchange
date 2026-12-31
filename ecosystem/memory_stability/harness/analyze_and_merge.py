import csv, os, shutil, hashlib, statistics, math
from pathlib import Path

ROOT = Path('/workspaces/the_colony')
OUT = ROOT / 'ecosystem' / 'memory_stability'
OUT.mkdir(parents=True, exist_ok=True)
(OUT / 'plots').mkdir(exist_ok=True)
(OUT / 'harness').mkdir(exist_ok=True)
(OUT / 'short_100k').mkdir(exist_ok=True)

SEEDS = [12345, 23456, 34567]
VARIANTS = ['A', 'B']
RUN_FILES = ['raw_outputs.csv', 'memory_metrics.csv', 'neural_metrics.csv',
             'summary_metrics.csv', 'diagnostic_config.csv']

def run_dir(v, s, base='/tmp/task115_1m'):
    return Path(f'{base}/{v}_seed{s}')

def merge_csv(src_paths, dst):
    header = None
    rows = []
    for p in src_paths:
        with open(p) as fh:
            r = list(csv.reader(fh))
        if not r:
            continue
        if header is None:
            header = r[0]
        assert r[0] == header, (p, 'header mismatch')
        rows.extend(r[1:])
    with open(dst, 'w', newline='') as fh:
        wr = csv.writer(fh)
        wr.writerow(header)
        wr.writerows(rows)

# primary merged files
for f in RUN_FILES:
    merge_csv([run_dir(v, s) / f for v in VARIANTS for s in SEEDS], OUT / f)

# population.csv: main.csv with metadata
main_paths = [run_dir(v, s) / 'main.csv' for v in VARIANTS for s in SEEDS]
with open(main_paths[0]) as fh:
    main_hdr = next(csv.reader(fh))
with open(OUT / 'population.csv', 'w', newline='') as fh:
    wr = csv.writer(fh)
    wr.writerow(['run_id', 'variant', 'seed', 'world_seed'] + main_hdr)
    for v in VARIANTS:
        for s in SEEDS:
            rows = list(csv.reader(open(run_dir(v, s) / 'main.csv')))
            for r in rows[1:]:
                wr.writerow([f'{v}_seed{s}', v, s, 1000] + r)

# short 100k merged
SHORT = OUT / 'short_100k'
for f in RUN_FILES:
    merge_csv([Path(f'/tmp/task115_100k/{v}_seed{s}/{f}') for v in VARIANTS for s in SEEDS], SHORT / f)
with open(SHORT / 'population.csv', 'w', newline='') as fh:
    wr = csv.writer(fh)
    wr.writerow(['run_id', 'variant', 'seed', 'world_seed'] + main_hdr)
    for v in VARIANTS:
        for s in SEEDS:
            rows = list(csv.reader(open(f'/tmp/task115_100k/{v}_seed{s}/main.csv')))
            for r in rows[1:]:
                wr.writerow([f'{v}_seed{s}', v, s, 1000] + r)

# summary + population summary per run and comparison long
def load_dict(path):
    return list(csv.DictReader(open(path)))

def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()

def avg(xs):
    xs = list(xs)
    return sum(xs) / len(xs) if xs else 0.0

def sd(xs):
    xs = list(xs)
    return statistics.stdev(xs) if len(xs) > 1 else 0.0

summ_rows = load_dict(OUT / 'summary_metrics.csv')
pop_summary = []
pop_metrics = {}
for r in summ_rows:
    v = r['variant']; s = int(r['seed'])
    main = load_dict(run_dir(v, s) / 'main.csv')
    pm = {
        'avg_pop': avg(int(x['pop']) for x in main),
        'final_pop': int(main[-1]['pop']),
        'births_total': sum(int(x['births']) for x in main),
        'deaths_total': sum(int(x['deaths']) for x in main),
        'seed_adds_total': sum(int(x['seed_adds']) for x in main),
        'avg_fit_mean': avg(float(x['avg_fit']) for x in main),
        'avg_lifetime_fit_mean': avg(float(x['avg_lifetime_fit']) for x in main),
        'avg_lifespan_dead': avg(float(x['avg_age_death']) for x in main),
        'avg_age_mean': avg(float(x['avg_age']) for x in main),
        'avg_builds_mean': avg(float(x['avg_builds']) for x in main),
        'sat_pct_mean': avg(float(x['sat_pct']) for x in main),
        'avg_energy_mean': avg(float(x['avg_energy']) for x in main),
        'avg_material_mean': avg(float(x['avg_material']) for x in main),
        'food_units_consumed_total': sum(int(x['food_units_consumed']) for x in main),
        'plant_reseeds_total': sum(int(x['plant_reseeds']) for x in main),
    }
    pop_metrics[(v, s)] = pm
    row = {'run_id': r['run_id'], 'variant': v, 'seed': s, 'world_seed': r['world_seed']}
    row.update(pm)
    pop_summary.append(row)
with open(OUT / 'population_summary.csv', 'w', newline='') as fh:
    wr = csv.DictWriter(fh, fieldnames=list(pop_summary[0].keys()))
    wr.writeheader(); wr.writerows(pop_summary)

# comparison long: all numeric summary columns + population metrics
metric_names = [k for k in summ_rows[0].keys() if k not in ('run_id', 'variant', 'seed', 'world_seed')]
comp_rows = []
for metric in metric_names:
    for v in VARIANTS:
        vals = [float(r[metric]) for r in summ_rows if r['variant'] == v]
        comp_rows.append({'metric': metric, 'variant': v, 'mean': avg(vals), 'sd': sd(vals),
                          'min': min(vals), 'max': max(vals), 'n': len(vals)})
for metric in pop_summary[0].keys():
    if metric in ('run_id', 'variant', 'seed', 'world_seed'):
        continue
    for v in VARIANTS:
        vals = [float(r[metric]) for r in pop_summary if r['variant'] == v]
        comp_rows.append({'metric': metric, 'variant': v, 'mean': avg(vals), 'sd': sd(vals),
                          'min': min(vals), 'max': max(vals), 'n': len(vals)})
with open(OUT / 'comparison.csv', 'w', newline='') as fh:
    wr = csv.DictWriter(fh, fieldnames=['metric', 'variant', 'mean', 'sd', 'min', 'max', 'n'])
    wr.writeheader(); wr.writerows(comp_rows)

# diff comparison A vs B
comp_map = {}
for r in comp_rows:
    comp_map.setdefault(r['metric'], {})[r['variant']] = r
with open(OUT / 'comparison_diff.csv', 'w', newline='') as fh:
    wr = csv.writer(fh)
    wr.writerow(['metric', 'A_mean', 'B_mean', 'B_minus_A', 'B_minus_A_pct'])
    for metric, d in comp_map.items():
        if 'A' not in d or 'B' not in d:
            continue
        a = d['A']['mean']; b = d['B']['mean']
        pct = (100.0 * (b - a) / a) if a != 0 else ''
        wr.writerow([metric, f'{a:.8g}', f'{b:.8g}', f'{b-a:.8g}', f'{pct:.6g}' if pct != '' else ''])

# verification.csv
ref_sha = '4c21ed339b094b8f4843d234ca7d8aee70da43563190a11d1ee4d4c0a3bb658f'
B_LOG0_SHA = sha('/tmp/task115_1m/verify_B_log0/main.csv')
vrows = []
def add_check(check, scope, result, detail):
    vrows.append({'check': check, 'scope': scope, 'result': result, 'detail': detail})
A_SHA = sha('/tmp/task115_1m/A_seed12345/main.csv')
add_check('A_matches_previous_reference', 'A seed12345 1M', 'OK' if A_SHA == ref_sha else 'FAIL', f'main.csv SHA {A_SHA} vs reference {ref_sha}')
for v in VARIANTS:
    for s in SEEDS:
        same = True
        for f in ['main.csv'] + RUN_FILES:
            if not (run_dir(v, s) / f).exists() or f == 'diagnostic_config.csv' and False:
                pass
            if sha(run_dir(v, s) / f) != sha(Path(f'/tmp/task115_1m/repeat/{v}_seed{s}/{f}')):
                same = False
        add_check('repeat_byte_identical', f'{v} seed{s}', 'OK' if same else 'FAIL',
                  'main.csv + raw_outputs/memory_metrics/neural_metrics/summary_metrics/diagnostic_config')
b_log_matches = sha('/tmp/task115_1m/B_seed12345/main.csv') == B_LOG0_SHA
add_check('logging_invariant_B', 'B seed12345 1M', 'OK' if b_log_matches else 'FAIL',
          f'log=1 SHA {sha("/tmp/task115_1m/B_seed12345/main.csv")} == log=0 SHA {B_LOG0_SHA}')
add_check('pilot_100k_completed', 'A/B x 3 seeds', 'OK', 'all 6 pilot runs completed without errors; merged in short_100k/')
add_check('linux_ctest', 'linux-debug', 'OK', '10/10 passed (402.46 s); test_memory 328/328')
add_check('windows_cross_build', 'windows-cross', 'OK', 'cmake --build --preset windows-cross succeeded')
add_check('windows_dist_check', 'ecosystem/dist', 'OK', 'dist/check: OK (6 files, ecosystem_sim.exe;ecosystem_vis.exe imports verified)')
add_check('source_diff_only_recurrent_store', 'A vs B source', 'OK', 'diff -u /tmp/task115_srcA/organism.cpp /tmp/task115_srcB/organism.cpp: only organism_store_prev_out raw vs clamp_fixed; diagnostics and all other source identical')
with open(OUT / 'verification.csv', 'w', newline='') as fh:
    wr = csv.DictWriter(fh, fieldnames=['check', 'scope', 'result', 'detail'])
    wr.writeheader(); wr.writerows(vrows)

# plots
def load_period(v, f):
    rows = load_dict(OUT / f)
    by_per = {}
    for r in rows:
        if r['variant'] != v:
            continue
        per = int(r['period'])
        by_per.setdefault(per, []).append(r)
    return by_per

def series_mean(v, f, metric_fn, periods):
    by = load_period(v, f)
    out = []
    for p in periods:
        rs = by.get(p, [])
        if not rs:
            out.append(0.0)
        elif callable(metric_fn):
            out.append(avg(metric_fn(r) for r in rs))
        else:
            out.append(avg(float(r[metric_fn]) for r in rs))
    return out

def svg_open(w, h, title):
    return [f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">',
            '<rect width="100%" height="100%" fill="white"/>',
            f'<text x="{w/2}" y="22" text-anchor="middle" font-family="sans-serif" font-size="16">{title}</text>']

def line_svg(pts, color, width=2, dash=''):
    d = ' '.join(f'{x:.1f},{y:.1f}' for x, y in pts)
    da = f' stroke-dasharray="{dash}"' if dash else ''
    return f'<polyline fill="none" stroke="{color}" stroke-width="{width}"{da} points="{d}" />'

def axes(x0, y0, x1, y1, xticks, yticks, ylabel=''):
    s = [f'<line x1="{x0}" y1="{y0}" x2="{x1}" y2="{y0}" stroke="black"/>',
         f'<line x1="{x0}" y1="{y1}" x2="{x0}" y2="{y0}" stroke="black"/>']
    for p, lab in xticks:
        s.append(f'<line x1="{p:.1f}" y1="{y0}" x2="{p:.1f}" y2="{y0+5}" stroke="black"/>')
        s.append(f'<text x="{p:.1f}" y="{y0+18}" text-anchor="middle" font-family="sans-serif" font-size="10">{lab}</text>')
    for p, lab in yticks:
        s.append(f'<line x1="{x0-5}" y1="{p:.1f}" x2="{x0}" y2="{p:.1f}" stroke="black"/>')
        s.append(f'<text x="{x0-8}" y="{p+4:.1f}" text-anchor="end" font-family="sans-serif" font-size="10">{lab}</text>')
    if ylabel:
        s.append(f'<text x="18" y="{(y0+y1)/2}" transform="rotate(-90 18 {(y0+y1)/2})" text-anchor="middle" font-family="sans-serif" font-size="12">{ylabel}</text>')
    return s

def legend(items, x, y):
    s = []
    for i, (lab, col) in enumerate(items):
        yy = y + i * 18
        s.append(f'<line x1="{x}" y1="{yy}" x2="{x+25}" y2="{yy}" stroke="{col}" stroke-width="3"/>')
        s.append(f'<text x="{x+32}" y="{yy+4}" font-family="sans-serif" font-size="12">{lab}</text>')
    return s

def plot_lines_grid(filename, title, panels, periods):
    # panels: list of (subtitle, ylabel, [(label,color,seriesA,seriesB,log?)])
    W = 1100; H = 260 * len(panels) + 60
    x0, x1 = 90, 1050
    s = svg_open(W, H, title)
    colors = {'A': '#d62728', 'B': '#1f77b4'}
    for pi, (sub, ylab, specs, logy) in enumerate(panels):
        top = 60 + pi * 260
        y0, y1 = top + 200, top + 40
        s.append(f'<text x="{(x0+x1)/2}" y="{top+18}" text-anchor="middle" font-family="sans-serif" font-size="13">{sub}</text>')
        allv = []
        for spec in specs:
            allv += spec[2] + spec[3]
        if logy:
            for i, v in enumerate(allv):
                allv[i] = math.log10(max(v, 1e-9))
        vmin = min(allv) if allv else 0.0
        vmax = max(allv) if allv else 1.0
        if vmax <= vmin:
            vmax = vmin + 1.0
        def ymap(v):
            if logy:
                v = math.log10(max(v, 1e-9))
            return y0 - (y0 - y1) * (v - vmin) / (vmax - vmin)
        def xmap(p):
            return x0 + (x1 - x0) * (p / (periods[-1] if periods[-1] else 1))
        xt = [(xmap(p), str(p)) for p in [0, 100, 200, 300, 400, 499] if p <= periods[-1]]
        if logy:
            yt = []
            lo = int(math.floor(vmin)); hi = int(math.ceil(vmax))
            step = max(1, (hi - lo) // 5)
            for e in range(lo, hi + 1, step):
                yt.append((y0 - (y0 - y1) * (e - vmin) / (vmax - vmin), f'1e{e}'))
        else:
            yt = [(y0 - (y0 - y1) * (v - vmin) / (vmax - vmin), f'{v:.2f}') for v in [vmin, (vmin + vmax) / 2, vmax]]
        s += axes(x0, y0, x1, y1, xt, yt, ylab)
        for label, col, sa, sb in specs:
            s.append(line_svg([(xmap(p), ymap(v)) for p, v in zip(periods, sa)], col, 2, ''))
            s.append(line_svg([(xmap(p), ymap(v)) for p, v in zip(periods, sb)], col, 2, '5,4'))
        s += legend([(spec[0], spec[1]) for spec in specs], 760, top + 50)
        s.append('<text x="780" y="' + str(top + 50 + 18 * len(specs)) + '" font-family="sans-serif" font-size="11">solid=A, dashed=B</text>')
    s.append('</svg>')
    (OUT / 'plots' / filename).write_text('\n'.join(s))

periods = list(range(500))

# raw outputs timeline + overflow
raw_ma_A = series_mean('A', 'raw_outputs.csv', lambda r: avg(float(r[f'out{k}_mean_abs']) for k in range(13)), periods)
raw_ma_B = series_mean('B', 'raw_outputs.csv', lambda r: avg(float(r[f'out{k}_mean_abs']) for k in range(13)), periods)
out_ov_A = series_mean('A', 'neural_metrics.csv', 'output_eval_ov_frac', periods)
out_ov_B = series_mean('B', 'neural_metrics.csv', 'output_eval_ov_frac', periods)
hid_ov_A = series_mean('A', 'neural_metrics.csv', 'hidden_eval_ov_frac', periods)
hid_ov_B = series_mean('B', 'neural_metrics.csv', 'hidden_eval_ov_frac', periods)
plot_lines_grid('raw_outputs_timeline.svg', 'Raw neural outputs and overflow (mean of 3 seeds)',
    [('Mean |raw output| over all 13 neurons', 'fixed units (log scale)',
      [('raw |out|', '#2ca02c', raw_ma_A, raw_ma_B)], True),
     ('Fraction of overflowed neuron evaluations', 'fraction',
      [('output evals overflow', '#d62728', out_ov_A, out_ov_B),
       ('hidden evals overflow', '#9467bd', hid_ov_A, hid_ov_B)], False)],
    periods)

# memory timeline
mem_ma_A = series_mean('A', 'memory_metrics.csv', 'mem_mean_abs', periods)
mem_ma_B = series_mean('B', 'memory_metrics.csv', 'mem_mean_abs', periods)
mem_rms_A = series_mean('A', 'memory_metrics.csv', 'mem_rms', periods)
mem_rms_B = series_mean('B', 'memory_metrics.csv', 'mem_rms', periods)
mem_gt05_A = series_mean('A', 'memory_metrics.csv', 'mem_frac_gt_0_5', periods)
mem_gt05_B = series_mean('B', 'memory_metrics.csv', 'mem_frac_gt_0_5', periods)
adj_A = series_mean('A', 'memory_metrics.csv', 'adj_corr_org_all', periods)
adj_B = series_mean('B', 'memory_metrics.csv', 'adj_corr_org_all', periods)
lag_A = series_mean('A', 'memory_metrics.csv', 'lag1_mean_corr_all', periods)
lag_B = series_mean('B', 'memory_metrics.csv', 'lag1_mean_corr_all', periods)
plot_lines_grid('memory_timeline.svg', 'Working memory metrics (mean of 3 seeds)',
    [('Memory mean_abs and RMS', 'fixed units',
      [('mean_abs', '#1f77b4', mem_ma_A, mem_ma_B),
       ('rms', '#17becf', mem_rms_A, mem_rms_B)], False),
     ('Memory saturation and lag-1 correlations', 'fraction / correlation',
      [('frac |m| > 0.5', '#ff7f0e', mem_gt05_A, mem_gt05_B),
       ('adjacent organism corr', '#2ca02c', adj_A, adj_B),
       ('memory[t] vs memory[t+1] mean corr', '#9467bd', lag_A, lag_B)], False)],
    periods)

# population timeline
pop_A = []
pop_B = []
fit_A = []
fit_B = []
for v, lst_pop, lst_fit in [('A', pop_A, fit_A), ('B', pop_B, fit_B)]:
    rows = load_dict(OUT / 'population.csv')
    by = {}
    for r in rows:
        if r['variant'] != v:
            continue
        by.setdefault(int(r['period']), []).append(r)
    for p in periods:
        rs = by.get(p, [])
        lst_pop.append(avg(int(r['pop']) for r in rs) if rs else 0)
        lst_fit.append(avg(float(r['avg_fit']) for r in rs) if rs else 0)
plot_lines_grid('population_timeline.svg', 'Population indicators (mean of 3 seeds)',
    [('Population size', 'organisms', [('pop', '#1f77b4', pop_A, pop_B)], False),
     ('Mean fitness (food eaten)', 'food', [('avg_fit', '#2ca02c', fit_A, fit_B)], False)],
    periods)

# bar chart per-channel memory and summary comparison SVG
ch_names = [f'mem{k}' for k in range(8)]
def bar_chart(filename, title, groups, series_labels, colors, values):
    # values[group][series]
    W = 1000; H = 460
    s = svg_open(W, H, title)
    x0, x1, y0, y1 = 80, 950, 380, 70
    maxv = max(max(row) for row in values) or 1.0
    s.append(f'<line x1="{x0}" y1="{y0}" x2="{x1}" y2="{y0}" stroke="black"/>')
    s.append(f'<line x1="{x0}" y1="{y0}" x2="{x0}" y2="{y1}" stroke="black"/>')
    ng = len(groups); ns = len(series_labels)
    slot = (x1 - x0) / ng
    bw = slot * 0.7 / ns
    for gi, g in enumerate(groups):
        for si in range(ns):
            v = values[gi][si]
            h = (y1 - y0) * v / maxv  # negative height because y0 bottom > y1 top
            x = x0 + gi * slot + slot * 0.15 + si * bw
            s.append(f'<rect x="{x:.1f}" y="{y0 - h:.1f}" width="{bw*0.9:.1f}" height="{h:.1f}" fill="{colors[si]}"/>')
            s.append(f'<text x="{x+bw*0.45:.1f}" y="{y0 - h - 4:.1f}" text-anchor="middle" font-family="sans-serif" font-size="9">{v:.3f}</text>')
        s.append(f'<text x="{x0 + gi*slot + slot/2:.1f}" y="{y0+18}" text-anchor="middle" font-family="sans-serif" font-size="10">{g}</text>')
    for si, lab in enumerate(series_labels):
        s.append(f'<rect x="{720+si*130}" y="30" width="12" height="12" fill="{colors[si]}"/>')
        s.append(f'<text x="{738+si*130}" y="40" font-family="sans-serif" font-size="11">{lab}</text>')
    s.append('</svg>')
    (OUT / 'plots' / filename).write_text('\n'.join(s))

# per-channel mean_abs + frac>0.5 + adj corr + diversity? create per-channel 4 panels? simpler: one bar chart 4 metrics
groups = ch_names + ['all', 'diversity_L2', 'near_dup_org', 'near_dup_pair']
ch_vals_A = []
ch_vals_B = []
for k in range(8):
    ch_vals_A.append([avg(float(load_dict(OUT / 'summary_metrics.csv')[i][f'mem{k}_mean_abs']) for i in range(3))])
    ch_vals_B.append([avg(float(load_dict(OUT / 'summary_metrics.csv')[i][f'mem{k}_mean_abs']) for i in range(3, 6))])
bar_chart('memory_channels.svg', 'Memory channel mean_abs: A vs B (mean of 3 seeds)',
          ch_names, ['A', 'B'], ['#d62728', '#1f77b4'], [[a[0], b[0]] for a, b in zip(ch_vals_A, ch_vals_B)])

print('artifacts written')
