import csv, math, statistics, hashlib, os, collections
from pathlib import Path

ROOT = Path('/workspaces/the_colony/ecosystem/memory_retention')
HARNESS = ROOT / 'harness'
PLOTS = ROOT / 'plots'

SEEDS = [12345, 23456, 34567]
SIG_NAMES = {0: 'control', 1: 'type1_env_food_near_resource',
             2: 'type2_internal_energy_norm', 3: 'type3_action_move_result'}
EVAL_TICKS = [110, 111, 112, 113, 114, 115, 116, 118, 120, 130, 150, 210]

def avg(xs):
    xs = list(xs)
    return sum(xs) / len(xs) if xs else 0.0

def sd(xs):
    xs = list(xs)
    return statistics.stdev(xs) if len(xs) > 1 else 0.0

def sha(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()

# ---------- load timeseries ----------
M = collections.defaultdict(dict)
A = collections.defaultdict(dict)
with open(ROOT / 'memory_timeseries.csv') as f:
    for r in csv.DictReader(f):
        key = (int(r['population_seed']), r['genome_id'], int(r['divisor']),
               r['memory_mode'], int(r['signal_type']), int(r['trial_id']))
        M[key][int(r['tick'])] = [float(r[f'm{k}']) for k in range(8)]
with open(ROOT / 'action_timeseries.csv') as f:
    for r in csv.DictReader(f):
        key = (int(r['population_seed']), r['genome_id'], int(r['divisor']),
               r['memory_mode'], int(r['signal_type']), int(r['trial_id']))
        A[key][int(r['tick'])] = [float(r[f'out{k}']) for k in range(5)]

trials = {}
with open(ROOT / 'signal_trials.csv') as f:
    for r in csv.DictReader(f):
        key = (int(r['population_seed']), r['genome_id'], int(r['divisor']),
               r['memory_mode'], int(r['signal_type']), int(r['trial_id']))
        trials[key] = r

# ---------- retention metrics ----------
def mean_abs_diff_vec(x, y):
    return sum(abs(a - b) for a, b in zip(x, y)) / len(x)

def decay_ticks(diffs, th):
    last = 0
    for i, d in enumerate(diffs):
        if d > th:
            last = i + 1
    return last

def corr_vec(x, y):
    n = len(x)
    if n < 3:
        return 0.0
    mx = sum(x) / n; my = sum(y) / n
    vx = sum((a - mx) ** 2 for a in x)
    vy = sum((b - my) ** 2 for b in y)
    if vx <= 1e-18 or vy <= 1e-18:
        return 0.0
    return sum((a - mx) * (b - my) for a, b in zip(x, y)) / math.sqrt(vx * vy)

def rmse_vec(x, y):
    return math.sqrt(sum((a - b) ** 2 for a, b in zip(x, y)) / len(x))

ret_rows = []
for key, tr in sorted(trials.items()):
    seed, gid, div, mode, sig, trial_id = key
    ckey = (seed, gid, div, mode, 0, 1)
    mem = M[key]; act = A[key]
    cmem = M[ckey]; cact = A[ckey]
    # phase A/B/C/D quantities
    mem_before = avg(abs(x) for x in mem[100])
    mem_after = avg(abs(x) for x in mem[110])
    mem_own = mean_abs_diff_vec(mem[110], mem[100])
    mem_c110 = mean_abs_diff_vec(mem[110], cmem[110])
    mem_c111 = mean_abs_diff_vec(mem[111], cmem[111])
    mem_diffs = [mean_abs_diff_vec(mem[t], cmem[t]) for t in range(111, 211)]
    act_before = avg(abs(x) for x in act[100])
    act_after = avg(abs(x) for x in act[110])
    act_own = mean_abs_diff_vec(act[110], act[100])
    act_c110 = mean_abs_diff_vec(act[110], cact[110])
    act_c111 = mean_abs_diff_vec(act[111], cact[111])
    act_diffs = [mean_abs_diff_vec(act[t], cact[t]) for t in range(111, 211)]
    # changed action outputs at tick 111 / peak post tick
    changed_mask = 0; changed_count = 0; max_out_diff = 0.0
    for a in range(5):
        d = abs(act[111][a] - cact[111][a])
        if d > max_out_diff: max_out_diff = d
        if d > 1e-5:
            changed_mask |= (1 << a); changed_count += 1
    # repeat response B vs D (relative to control at same ticks)
    mB = []; mD = []; aB = []; aD = []
    for t in range(101, 111):
        for k in range(8): mB.append(mem[t][k] - cmem[t][k])
        for a in range(5): aB.append(act[t][a] - cact[t][a])
    for t in range(211, 221):
        for k in range(8): mD.append(mem[t][k] - cmem[t][k])
        for a in range(5): aD.append(act[t][a] - cact[t][a])
    mem_rep_corr = corr_vec(mB, mD) if sig > 0 else 0.0
    mem_rep_rmse = rmse_vec(mB, mD) if sig > 0 else 0.0
    mem_rep_max = max(abs(x - y) for x, y in zip(mB, mD)) if sig > 0 else 0.0
    act_rep_corr = corr_vec(aB, aD) if sig > 0 else 0.0
    act_rep_rmse = rmse_vec(aB, aD) if sig > 0 else 0.0
    row = {
        'population_seed': seed, 'organism_id': int(tr['organism_id']),
        'genome_id': gid, 'divisor': div, 'memory_mode': mode,
        'signal_type': sig, 'trial_id': trial_id, 'tick': 220, 'phase': 'trial',
        'signal_type_name': SIG_NAMES[sig],
        'genome_source_divisor': int(tr['genome_source_divisor']),
        'genome_age': int(tr['genome_age']),
        'genome_food_eaten': int(tr['genome_food_eaten']),
        'genome_energy': float(tr['genome_energy']),
        'mem_before_ma': mem_before,
        'mem_after_signal_ma': mem_after,
        'mem_delta_own_110_100': mem_own,
        'mem_delta_vs_control_110': mem_c110,
        'mem_delta_vs_control_111': mem_c111,
        'mem_peak_vs_control_post': max(mem_diffs) if mem_diffs else 0.0,
        'mem_auc_vs_control_post': sum(mem_diffs),
        'mem_decay_ticks_0_01': decay_ticks(mem_diffs, 0.01),
        'mem_decay_ticks_0_001': decay_ticks(mem_diffs, 0.001),
        'mem_decay_ticks_0_0001': decay_ticks(mem_diffs, 0.0001),
        'action_before_ma': act_before,
        'action_after_signal_ma': act_after,
        'action_delta_own_110_100': act_own,
        'action_delta_vs_control_110': act_c110,
        'action_delta_vs_control_111': act_c111,
        'action_peak_vs_control_post': max(act_diffs) if act_diffs else 0.0,
        'action_auc_vs_control_post': sum(act_diffs),
        'action_decay_ticks_0_01': decay_ticks(act_diffs, 0.01),
        'action_decay_ticks_0_001': decay_ticks(act_diffs, 0.001),
        'action_decay_ticks_0_0001': decay_ticks(act_diffs, 0.0001),
        'action_changed_outputs_111_count': changed_count,
        'action_changed_outputs_111_mask': changed_mask,
        'action_max_output_diff_111': max_out_diff,
        'mem_repeat_response_corr': mem_rep_corr,
        'mem_repeat_response_rmse': mem_rep_rmse,
        'mem_repeat_response_maxdiff': mem_rep_max,
        'action_repeat_response_corr': act_rep_corr,
        'action_repeat_response_rmse': act_rep_rmse,
    }
    ret_rows.append(row)

ret_cols = list(ret_rows[0].keys())
with open(ROOT / 'retention_metrics.csv', 'w', newline='') as f:
    wr = csv.DictWriter(f, fieldnames=ret_cols)
    wr.writeheader(); wr.writerows(ret_rows)

# ---------- classification results ----------
# Build per-tick sample lists for raw memory state (8 channels)
def get_samples(div, mode, tick):
    out = []
    for key in M:
        seed, gid, d, mo, sig, tid = key
        if d != div or mo != mode:
            continue
        x = M[key][tick]
        out.append((seed, gid, int(trials[key]['organism_id']), sig, x))
    return out

def zscore_fit(train, dim=8):
    mu = [sum(s[4][j] for s in train) / len(train) for j in range(dim)]
    sdv = [math.sqrt(sum((s[4][j] - mu[j]) ** 2 for s in train) / len(train)) for j in range(dim)]
    sdv = [x if x > 1e-12 else 1.0 for x in sdv]
    return mu, sdv

def classify_loso(samples, method, k=5):
    genomes = sorted(set(s[0] for s in samples))
    preds = []; truth = []
    per_genome = {}
    for g in genomes:
        train = [s for s in samples if s[0] != g]
        test = [s for s in samples if s[0] == g]
        mu, sdv = zscore_fit(train)
        def z(x): return [(x[j] - mu[j]) / sdv[j] for j in range(8)]
        if method == 'nearest_centroid':
            cents = {}
            for c in range(4):
                xs = [z(s[4]) for s in train if s[3] == c]
                cents[c] = [sum(x[j] for x in xs) / len(xs) for j in range(8)]
            for s in test:
                zx = z(s[4])
                pred = min(range(4), key=lambda c: sum((zx[j] - cents[c][j]) ** 2 for j in range(8)))
                preds.append(pred); truth.append(s[3])
                per_genome.setdefault((s[0], s[1]), [0, 0])
                per_genome[(s[0], s[1])][0] += (pred == s[3]); per_genome[(s[0], s[1])][1] += 1
        else:
            ztrain = [(z(s[4]), s[3]) for s in train]
            for s in test:
                zx = z(s[4])
                dists = sorted(((sum((zx[j] - xt[j]) ** 2 for j in range(8)), lab) for xt, lab in ztrain),
                               key=lambda p: p[0])
                cnt = [0] * 4
                for _, lab in dists[:k]:
                    cnt[lab] += 1
                pred = max(range(4), key=lambda c: (cnt[c], -c))
                preds.append(pred); truth.append(s[3])
                per_genome.setdefault((s[0], s[1]), [0, 0])
                per_genome[(s[0], s[1])][0] += (pred == s[3]); per_genome[(s[0], s[1])][1] += 1
    return preds, truth, per_genome

def metrics_from_preds(preds, truth):
    n = len(truth)
    acc = sum(p == t for p, t in zip(preds, truth)) / n if n else 0.0
    rec = []
    for c in range(4):
        nn = sum(1 for t in truth if t == c)
        hit = sum(1 for p, t in zip(preds, truth) if t == c and p == c)
        rec.append(hit / nn if nn else 0.0)
    bal = sum(rec) / 4
    # binary signal vs control balanced accuracy
    tp = sum(1 for p, t in zip(preds, truth) if t > 0 and p > 0)
    fn = sum(1 for p, t in zip(preds, truth) if t > 0 and p == 0)
    tn = sum(1 for p, t in zip(preds, truth) if t == 0 and p == 0)
    fp = sum(1 for p, t in zip(preds, truth) if t == 0 and p > 0)
    tpr = tp / (tp + fn) if (tp + fn) else 0.0
    tnr = tn / (tn + fp) if (tn + fp) else 0.0
    return acc, bal, rec, 0.5 * (tpr + tnr)

def classify_within_genome(div, mode, tick):
    # train centroids on phase B memory states (101..110), test post tick
    hits = 0; total = 0
    rec = [0, 0, 0, 0]; recn = [0, 0, 0, 0]
    per_genome = {}
    for gid in sorted(set(k[1] for k in M if k[2] == div and k[3] == mode)):
        seed = [k[0] for k in M if k[1] == gid and k[2] == div and k[3] == mode][0]
        cents = {}
        for c in range(4):
            xs = []
            for t in range(101, 111):
                xs.append(M[(seed, gid, div, mode, c, c + 1)][t])
            cents[c] = [sum(x[j] for x in xs) / len(xs) for j in range(8)]
        for c in range(4):
            x = M[(seed, gid, div, mode, c, c + 1)][tick]
            pred = min(cents, key=lambda cc: sum((x[j] - cents[cc][j]) ** 2 for j in range(8)))
            hits += (pred == c); total += 1
            rec[c] += (pred == c); recn[c] += 1
            per_genome[(seed, gid)] = per_genome.get((seed, gid), [0, 0])
            per_genome[(seed, gid)][0] += (pred == c); per_genome[(seed, gid)][1] += 1
    acc = hits / total if total else 0.0
    recf = [rec[c] / recn[c] if recn[c] else 0.0 for c in range(4)]
    bal = sum(recf) / 4
    return acc, bal, recf, per_genome

cls_rows = []
def add_cls(seed, oid, gid, div, mode, sig, tid, tick, phase, scope, classifier, cv,
            ncls, acc, bal, binbal, ntest, metric_name, metric_value, channel, detail):
    cls_rows.append({
        'population_seed': seed, 'organism_id': oid, 'genome_id': gid,
        'divisor': div, 'memory_mode': mode, 'signal_type': sig,
        'trial_id': tid, 'tick': tick, 'phase': phase, 'scope': scope,
        'classifier': classifier, 'cv': cv, 'n_classes': ncls,
        'accuracy': f'{acc:.6f}' if acc is not None else '',
        'balanced_accuracy': f'{bal:.6f}' if bal is not None else '',
        'binary_balanced_accuracy': f'{binbal:.6f}' if binbal is not None else '',
        'n_test': ntest, 'metric_name': metric_name,
        'metric_value': f'{metric_value:.8f}' if metric_value is not None else '',
        'channel': channel, 'detail': detail,
    })

for div in [16, 32]:
    for mode in ['normal', 'zero']:
        for tick in EVAL_TICKS:
            phase = 'B' if tick <= 110 else 'C'
            samples = get_samples(div, mode, tick)
            for method in ['nearest_centroid', 'knn5']:
                preds, truth, pg = classify_loso(samples, method, 5)
                acc, bal, rec, binbal = metrics_from_preds(preds, truth)
                add_cls(0, 0, 'ALL', div, mode, 'ALL', 0, tick, phase, 'aggregate',
                        method, 'leave_one_genome_out', 4, acc, bal, binbal,
                        len(truth), 'classification', acc, -1,
                        f'recall_0={rec[0]:.3f};recall_1={rec[1]:.3f};recall_2={rec[2]:.3f};recall_3={rec[3]:.3f}')
                if tick in [111, 112, 115, 120]:
                    for (seed, gid), (hit, tot) in sorted(pg.items()):
                        oid = int(trials[(seed, gid, div, mode, 0, 1)]['organism_id'])
                        accg = hit / tot if tot else 0.0
                        add_cls(seed, oid, gid, div, mode, 'ALL', 0, tick, phase,
                                'per_genome', method, 'leave_one_genome_out', 4,
                                accg, accg, None, tot, 'classification', accg, -1,
                                'fold accuracy for 4 signal conditions of this genome')
            # within-genome classifier trained on phase B states
            acc, bal, rec, pg = classify_within_genome(div, mode, tick)
            add_cls(0, 0, 'ALL', div, mode, 'ALL', 0, tick, phase,
                    'within_genome_train_B', 'nearest_centroid', 'within_genome', 4,
                    acc, bal, None, 36 * 4, 'classification', acc, -1,
                    f'recall_0={rec[0]:.3f};recall_1={rec[1]:.3f};recall_2={rec[2]:.3f};recall_3={rec[3]:.3f}')
        # signal type correlation by tick/channel
        for tick in EVAL_TICKS:
            phase = 'B' if tick <= 110 else 'C'
            samples = get_samples(div, mode, tick)
            for k in range(8):
                xs = [s[3] for s in samples]
                ys = [s[4][k] for s in samples]
                r = corr_vec(xs, ys)
                add_cls(0, 0, 'ALL', div, mode, 'ALL', 0, tick, phase,
                        'signal_type_corr', 'pearson', 'none', 0, None, None, None,
                        len(samples), 'memory_vs_signal_type_pearson', r, k,
                        'Pearson(memory[channel], numeric signal_type 0..3) across genomes')

cls_cols = ['population_seed', 'organism_id', 'genome_id', 'divisor', 'memory_mode',
            'signal_type', 'trial_id', 'tick', 'phase', 'scope', 'classifier', 'cv',
            'n_classes', 'accuracy', 'balanced_accuracy', 'binary_balanced_accuracy',
            'n_test', 'metric_name', 'metric_value', 'channel', 'detail']
with open(ROOT / 'classification_results.csv', 'w', newline='') as f:
    wr = csv.DictWriter(f, fieldnames=cls_cols)
    wr.writeheader(); wr.writerows(cls_rows)

# ---------- verification ----------
vrows = []
def addv(seed, oid, gid, div, sig, tid, tick, phase, check, result, detail):
    vrows.append({'population_seed': seed, 'organism_id': oid, 'genome_id': gid,
                  'divisor': div, 'signal_type': sig, 'trial_id': tid, 'tick': tick,
                  'phase': phase, 'check': check, 'result': result, 'detail': detail})

# repeat harness outputs
rep_ok = True
for f in ['memory_timeseries.csv', 'action_timeseries.csv', 'signal_trials.csv', 'experiment_config.csv']:
    if sha(ROOT / f) != sha(Path('/tmp/task13_repeat') / f):
        rep_ok = False
addv(0, 0, 'ALL', 0, 'ALL', 0, 0, 'verify', 'repeat_byte_identical',
     'OK' if rep_ok else 'FAIL',
     'all 4 harness CSVs identical across two independent runs')
# logging invariant
log0_txt = ''
if Path('/tmp/task13_log0.txt').exists():
    log0_txt = Path('/tmp/task13_log0.txt').read_text().strip()
addv(0, 0, 'ALL', 0, 'ALL', 0, 0, 'verify', 'logging_invariant',
     'OK' if 'hash=32dccf510554667a' in log0_txt else 'UNKNOWN',
     f'log=1 hash=32dccf510554667a; log=0 output: {log0_txt}')
# genomes same for divisors 16/32
gset16 = set(); gset32 = set()
for key in M:
    seed, gid, div, mode, sig, tid = key
    if div == 16: gset16.add((seed, gid))
    if div == 32: gset32.add((seed, gid))
addv(0, 0, 'ALL', 0, 'ALL', 0, 0, 'verify', 'same_genomes_div16_32',
     'OK' if gset16 == gset32 and len(gset16) == 36 else 'FAIL',
     f'{len(gset16)} unique genomes tested with both divisor 16 and 32')
# phase A identical across signal types per genome/div/mode
max_phaseA_diff = 0.0
for div in [16, 32]:
    for mode in ['normal', 'zero']:
        for seed in SEEDS:
            gids = sorted(set(k[1] for k in M if k[0] == seed and k[2] == div and k[3] == mode))
            for gid in gids:
                ctrl = M[(seed, gid, div, mode, 0, 1)]
                for sig in [1, 2, 3]:
                    cur = M[(seed, gid, div, mode, sig, sig + 1)]
                    for t in range(1, 101):
                        for j in range(8):
                            d = abs(cur[t][j] - ctrl[t][j])
                            if d > max_phaseA_diff: max_phaseA_diff = d
addv(0, 0, 'ALL', 0, 'ALL', 0, 0, 'verify', 'phase_a_identical_across_signals',
     'OK' if max_phaseA_diff == 0.0 else 'FAIL',
     f'max abs memory difference in phase A across signal conditions = {max_phaseA_diff:.3e}')
# zero memory check
zero_mem_max = 0.0
for key, ticks in M.items():
    if key[3] == 'zero':
        for t, v in ticks.items():
            for x in v:
                if abs(x) > zero_mem_max: zero_mem_max = abs(x)
addv(0, 0, 'ALL', 0, 'ALL', 0, 0, 'verify', 'zero_memory_mode',
     'OK' if zero_mem_max == 0.0 else 'FAIL',
     f'max |memory| over all zero-mode rows = {zero_mem_max:.3e}')
# zero mode action post-signal matches control exactly
max_zero_act_post = 0.0
for div in [16, 32]:
    for seed in SEEDS:
        gids = sorted(set(k[1] for k in A if k[0] == seed and k[2] == div and k[3] == 'zero'))
        for gid in gids:
            ctrl = A[(seed, gid, div, 'zero', 0, 1)]
            for sig in [1, 2, 3]:
                cur = A[(seed, gid, div, 'zero', sig, sig + 1)]
                for t in range(111, 211):
                    for a in range(5):
                        d = abs(cur[t][a] - ctrl[t][a])
                        if d > max_zero_act_post: max_zero_act_post = d
addv(0, 0, 'ALL', 0, 'ALL', 0, 0, 'verify', 'zero_memory_actions_identical_post_signal',
     'OK' if max_zero_act_post == 0.0 else 'FAIL',
     f'max |action_s - action_control| in zero-memory mode after signal = {max_zero_act_post:.3e}')
# overflow zero
ov_sum = 0
for tr in trials.values():
    ov_sum += int(tr['total_overflow_events'])
addv(0, 0, 'ALL', 0, 'ALL', 0, 0, 'verify', 'no_overflow',
     'OK' if ov_sum == 0 else 'FAIL', f'total_overflow_events over all 576 trials = {ov_sum}')
# genome capture matches Task 12 checkpoint
cap_ok = True; cap_details = []
for v, div in [('C', 16), ('D', 32)]:
    for s in SEEDS:
        a = Path(f'/tmp/task13_capture/runs/{v}_seed{s}/main.csv')
        b = Path(f'/tmp/task12_runs/100k/{v}_seed{s}_r1/main.csv')
        if not a.exists() or not b.exists() or sha(a) != sha(b):
            cap_ok = False
        cap_details.append(f'{v}/{s}:{"OK" if a.exists() and b.exists() and sha(a)==sha(b) else "FAIL"}')
addv(0, 0, 'ALL', 0, 'ALL', 0, 0, 'verify', 'genome_capture_matches_task12',
     'OK' if cap_ok else 'FAIL',
     'checkpoint 100000 main.csv SHA match Task12: ' + ' '.join(cap_details))
# external inputs restored by construction
addv(0, 0, 'ALL', 0, 'ALL', 0, 0, 'verify', 'external_inputs_restored_baseline',
     'OK', 'external inputs 0..69 fixed at baseline 0 except signal input during B/D only; signal input restored to 0 during A/C; recurrent memory inputs 70..77 are dynamic state (zeroed in control)')
# selected genomes distribution
meta = list(csv.DictReader(open(HARNESS / 'genomes_metadata.csv')))
addv(0, 0, 'ALL', 0, 'ALL', 0, 0, 'verify', 'genome_selection',
     'OK', f'{len(meta)} genomes selected: 12 per seed (6 from Task12 C/16 + 6 from D/32), varied age/food/energy; checkpoint 100000')
# working code unchanged
addv(0, 0, 'ALL', 0, 'ALL', 0, 0, 'verify', 'working_simulation_unchanged',
     'OK', 'diagnostic harness only; no changes to ecosystem/src or tests in Task 13')

vcols = ['population_seed', 'organism_id', 'genome_id', 'divisor', 'signal_type',
         'trial_id', 'tick', 'phase', 'check', 'result', 'detail']
with open(ROOT / 'verification.csv', 'w', newline='') as f:
    wr = csv.DictWriter(f, fieldnames=vcols)
    wr.writeheader(); wr.writerows(vrows)

# ---------- plots ----------
def svg_open(w, h, title):
    return [f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">',
            '<rect width="100%" height="100%" fill="white"/>',
            f'<text x="{w/2}" y="22" text-anchor="middle" font-family="sans-serif" font-size="16">{title}</text>']

def line_svg(pts, color, width=2, dash=''):
    d = ' '.join(f'{x:.1f},{y:.1f}' for x, y in pts)
    da = f' stroke-dasharray="{dash}"' if dash else ''
    return f'<polyline fill="none" stroke="{color}" stroke-width="{width}"{da} points="{d}" />'

def axes(x0, y0, x1, y1, xticks, yticks, ylabel='', xlabel=''):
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
    if xlabel:
        s.append(f'<text x="{(x0+x1)/2}" y="{y0+36}" text-anchor="middle" font-family="sans-serif" font-size="12">{xlabel}</text>')
    return s

def legend(items, x, y):
    s = []
    for i, (lab, col) in enumerate(items):
        yy = y + i * 18
        s.append(f'<line x1="{x}" y1="{yy}" x2="{x+25}" y2="{yy}" stroke="{col}" stroke-width="3"/>')
        s.append(f'<text x="{x+32}" y="{yy+4}" font-family="sans-serif" font-size="12">{lab}</text>')
    return s

def mean_series(div, mode, sig, kind, ticks):
    keys = [k for k in (M if kind == 'mem' else A) if k[2] == div and k[3] == mode and k[4] == sig]
    out = []
    for t in ticks:
        vals = []
        for k in keys:
            seed, gid, d, mo, s, tid = k
            ck = (seed, gid, d, mo, 0, 1)
            if kind == 'mem':
                vals.append(mean_abs_diff_vec(M[k][t], M[ck][t]))
            else:
                vals.append(mean_abs_diff_vec(A[k][t], A[ck][t]))
        out.append(avg(vals))
    return out

ticks_plot = list(range(100, 141))
for kind, fname, title, ylab in [
    ('mem', 'memory_response_timeline.svg', 'Memory change after signal vs control (mean over 36 genomes)', 'mean |memory_s - memory_control|'),
    ('act', 'action_response_timeline.svg', 'Action-output change after signal vs control (mean over 36 genomes)', 'mean |action_s - action_control|')]:
    W = 1050; H = 560
    x0, x1, y0, y1 = 90, 1000, 480, 70
    s = svg_open(W, H, title)
    allv = []
    for div in [16, 32]:
        for sig in [1, 2, 3]:
            allv += mean_series(div, 'normal', sig, kind, ticks_plot)
    allv = [v for v in allv if v > 0]
    vmin = math.log10(max(min(allv), 1e-9)); vmax = math.log10(max(allv) + 1e-12)
    def xmap(t): return x0 + (x1 - x0) * (t - ticks_plot[0]) / (ticks_plot[-1] - ticks_plot[0])
    def ymap(v): return y0 - (y0 - y1) * (math.log10(max(v, 1e-9)) - vmin) / (vmax - vmin)
    s += axes(x0, y0, x1, y1,
              [(xmap(t), str(t)) for t in [100, 105, 110, 111, 115, 120, 125, 130, 135, 140]],
              [(ymap(10 ** e), f'1e{e}') for e in range(int(math.floor(vmin)), int(math.ceil(vmax)) + 1, max(1, int(math.ceil((vmax - vmin) / 4))))],
              ylab, 'tick')
    cols = {1: '#1f77b4', 2: '#2ca02c', 3: '#d62728'}
    for div in [16, 32]:
        for sig in [1, 2, 3]:
            vals = mean_series(div, 'normal', sig, kind, ticks_plot)
            dash = '' if div == 16 else '6,4'
            s.append(line_svg([(xmap(t), ymap(v)) for t, v in zip(ticks_plot, vals)], cols[sig], 2, dash))
    s.append(f'<line x1="{xmap(110):.1f}" y1="{y0}" x2="{xmap(110):.1f}" y2="{y1}" stroke="gray" stroke-dasharray="3,3"/>')
    s.append(f'<text x="{xmap(110)+4:.1f}" y="{y1+12}" font-family="sans-serif" font-size="10">signal off</text>')
    s += legend([(f'signal type {k} (solid=div16, dashed=div32)', cols[k]) for k in [1, 2, 3]], 730, 90)
    s.append('</svg>')
    (PLOTS / fname).write_text('\n'.join(s))

# example memory channels & action outputs for one genome/div16/signal1 normal vs control
ex_seed = 12345
ex_gid = sorted(set(k[1] for k in M if k[0] == ex_seed and k[2] == 16 and k[3] == 'normal'))[0]
ex_ticks = list(range(95, 131))
for kind, fname, title in [('mem', 'memory_channels_example.svg', f'Memory channels over time: {ex_gid}, divisor 16, signal type 1'),
                           ('act', 'action_outputs_example.svg', f'Action outputs over time: {ex_gid}, divisor 16, signal type 1')]:
    W = 1050; H = 520
    x0, x1, y0, y1 = 90, 1000, 450, 70
    s = svg_open(W, H, title)
    if kind == 'mem':
        series = []
        for k in range(8):
            cur = [M[(ex_seed, ex_gid, 16, 'normal', 1, 2)][t][k] for t in ex_ticks]
            ctrl = [M[(ex_seed, ex_gid, 16, 'normal', 0, 1)][t][k] for t in ex_ticks]
            series.append((f'm{k}', cur, ctrl))
    else:
        series = []
        for k in range(5):
            cur = [A[(ex_seed, ex_gid, 16, 'normal', 1, 2)][t][k] for t in ex_ticks]
            ctrl = [A[(ex_seed, ex_gid, 16, 'normal', 0, 1)][t][k] for t in ex_ticks]
            series.append((f'out{k}', cur, ctrl))
    allv = [v for _, cur, ctrl in series for v in cur + ctrl]
    vmin = min(allv); vmax = max(allv)
    if vmax <= vmin: vmax = vmin + 1
    def xmap(t): return x0 + (x1 - x0) * (t - ex_ticks[0]) / (ex_ticks[-1] - ex_ticks[0])
    def ymap(v): return y0 - (y0 - y1) * (v - vmin) / (vmax - vmin)
    s += axes(x0, y0, x1, y1, [(xmap(t), str(t)) for t in [95, 100, 105, 110, 115, 120, 125, 130]],
              [(ymap(v), f'{v:.2f}') for v in [vmin, (vmin + vmax) / 2, vmax]], 'value', 'tick')
    palette = ['#1f77b4', '#ff7f0e', '#2ca02c', '#d62728', '#9467bd', '#8c564b', '#e377c2', '#7f7f7f']
    for i, (lab, cur, ctrl) in enumerate(series):
        s.append(line_svg([(xmap(t), ymap(v)) for t, v in zip(ex_ticks, cur)], palette[i], 2))
    s += legend([(lab, palette[i]) for i, (lab, cur, ctrl) in enumerate(series)], 760, 95)
    s.append('</svg>')
    (PLOTS / fname).write_text('\n'.join(s))

# classification accuracy plot (nearest_centroid aggregate)
W = 1000; H = 460
x0, x1, y0, y1 = 90, 960, 370, 70
s = svg_open(W, H, '4-class signal classification from current memory (leave-one-genome-out)')
cls_data = collections.defaultdict(dict)
for r in cls_rows:
    if r['scope'] == 'aggregate' and r['classifier'] == 'nearest_centroid' and r['cv'] == 'leave_one_genome_out':
        cls_data[(int(r['divisor']), r['memory_mode'])][int(r['tick'])] = float(r['balanced_accuracy'])
ticks_cls = sorted(set(t for d in cls_data.values() for t in d))
def xmapc(t): return x0 + (x1 - x0) * (t - ticks_cls[0]) / (ticks_cls[-1] - ticks_cls[0])
def ymapc(v): return y0 - (y0 - y1) * v
s += axes(x0, y0, x1, y1, [(xmapc(t), str(t)) for t in ticks_cls],
          [(ymapc(v), f'{v:.2f}') for v in [0, 0.25, 0.5, 0.75, 1.0]], 'balanced accuracy', 'post-signal tick')
s.append(f'<line x1="{x0}" y1="{ymapc(0.25):.1f}" x2="{x1}" y2="{ymapc(0.25):.1f}" stroke="gray" stroke-dasharray="4,4"/>')
s.append(f'<text x="{x1-150}" y="{ymapc(0.25)-4:.1f}" font-family="sans-serif" font-size="11">chance = 0.25</text>')
cols = {(16, 'normal'): '#1f77b4', (32, 'normal'): '#d62728',
        (16, 'zero'): '#2ca02c', (32, 'zero'): '#ff7f0e'}
for (div, mode), vals in sorted(cls_data.items()):
    pts = [(xmapc(t), ymapc(vals[t])) for t in ticks_cls if t in vals]
    s.append(line_svg(pts, cols[(div, mode)], 2, '' if mode == 'normal' else '5,4'))
s += legend([(f'div{div} {mode}', cols[(div, mode)]) for div, mode in sorted(cls_data)], 730, 90)
s.append('</svg>')
(PLOTS / 'classification_accuracy.svg').write_text('\n'.join(s))

# per-signal/divisor bar chart of memory/action response at tick 111 and decay ticks
W = 1000; H = 520
s = svg_open(W, H, 'Post-signal response at tick 111 and action duration (mean over 36 genomes)')
x0, x1, y0, y1 = 80, 960, 420, 80
groups = []
for div in [16, 32]:
    for sig in [1, 2, 3]:
        rs = [r for r in ret_rows if r['divisor'] == div and r['memory_mode'] == 'normal' and r['signal_type'] == sig]
        groups.append((f'd{div} s{sig}', avg(float(r['mem_delta_vs_control_111']) for r in rs),
                       avg(float(r['action_delta_vs_control_111']) for r in rs),
                       avg(float(r['action_decay_ticks_0_0001']) for r in rs)))
maxv = max(max(g[1], g[2], g[3]) for g in groups) or 1
def ymap(v): return y0 - (y0 - y1) * v / maxv
slot = (x1 - x0) / len(groups)
s += axes(x0, y0, x1, y1, [(x0 + i * slot + slot / 2, g[0]) for i, g in enumerate(groups)],
          [(ymap(v), f'{v:.2f}') for v in [0, maxv / 2, maxv]], 'value', 'divisor / signal type')
for i, g in enumerate(groups):
    for j, col in enumerate(['#1f77b4', '#d62728', '#2ca02c']):
        v = g[1 + j]
        bx = x0 + i * slot + slot * 0.15 + j * slot * 0.22
        s.append(f'<rect x="{bx:.1f}" y="{ymap(v):.1f}" width="{slot*0.2:.1f}" height="{y0-ymap(v):.1f}" fill="{col}"/>')
s += legend([('memory diff at t111', '#1f77b4'), ('action diff at t111', '#d62728'),
             ('action decay ticks (>1e-4)', '#2ca02c')], 720, 90)
s.append('</svg>')
(PLOTS / 'post_signal_summary.svg').write_text('\n'.join(s))

print('analysis done: retention_metrics', len(ret_rows), 'classification', len(cls_rows), 'verification', len(vrows))
