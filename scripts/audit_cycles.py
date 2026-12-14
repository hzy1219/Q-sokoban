"""Reproduce level 03 shaping-only evaluations and check the frozen greedy choices."""
import csv
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from reference import levels, replay, tests


def key(state):
    width = len(levels[3][0])
    def cell(p):
        return int(p.imag * width + p.real) + 1
    p, boxes = state
    return (cell(p), *sorted(map(cell, boxes)), 0, 0)


def audit(exe, row):
    seed = row['seed']
    with TemporaryDirectory() as folder:
        cmd = [exe, '--train', '3', 'seed=' + seed, 'shape=1', 'prune=0',
               'train_episodes=5000', 'max_steps=120', 'save=table.qsb']
        lines = subprocess.check_output(cmd, cwd=folder, text=True).splitlines()
        actual, = csv.DictReader(lines)
        assert all(actual[k] == v for k, v in row.items() if not k.endswith(('_ms', '_us')))
        with (Path(folder) / 'table.qsb').open(encoding='ascii') as f:
            version, _, size = next(f).split()
            assert version == 'QSB1' and size == row['states']
            assert next(f).split()[0] == seed
            table = {}
            for _ in range(int(size)):
                fields = next(f).split()
                table[tuple(map(int, fields[:7]))] = dict(zip('wsad', map(float, fields[7:])))
    trace = replay(row)
    move = tests[3][2]
    assert row['result'] == 'truncated'
    period = next(p for p in range(1, 9) if trace[-3*p:] == trace[-p:] * 3)
    start = len(trace) - 3 * period
    while start and trace[start-1] == trace[start-1+period]:
        start -= 1
    evidence = []
    for t, action in enumerate(row['path'][:start + period]):
        state = trace[t]
        q = table.get(key(state), dict.fromkeys('wsad', 0.0))
        legal = {a: v for a, v in q.items() if move(state, a) is not None}
        assert max(legal.values()) - legal[action] <= 1e-12
        other = max((v for a, v in legal.items() if a != action), default=float('-inf'))
        evidence.append([seed, row['wins'], start, period, t, key(state)[0],
                         action, legal[action], other, legal[action] - other])
    assert trace[start] == trace[start+period]
    return evidence


if __name__ == '__main__':
    if not __debug__:
        raise SystemExit('Assertions required')
    exe, run = map(Path, sys.argv[1:])
    with (run / 'diagnostic.csv').open(encoding='utf8') as stream:
        data = [r for r in csv.DictReader(stream) if (r['map'], r['prune'], r['shape'],
                r['episodes']) == ('3', '0', '1', '5000')]
    assert sorted(int(r['seed']) for r in data) == list(range(1, 21))
    rows = [audit(exe.resolve(), r) for r in data]
    with (run / 'cycles.csv').open('x', encoding='utf8', newline='') as out:
        writer = csv.writer(out, lineterminator='\n')
        writer.writerow('seed wins start period t cell action chosen_q runner_up gap'.split())
        for block in rows:
            writer.writerows(block)
    for block in rows:
        start, period = block[0][2:4]
        print(block[0][:4], ''.join(r[6] for r in block[start:]),
              'min gaps (all, cycle)', min(r[-1] for r in block), min(r[-1] for r in block[start:]))
