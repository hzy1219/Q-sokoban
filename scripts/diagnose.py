"""Verify the two new runs and summarize matched Q-learning conditions."""
from collections import Counter, defaultdict
from pathlib import Path
import csv
import hashlib
import sys

from reference import levels, replay, root, tests
from witness import find, matching_cost

if not __debug__:
    raise SystemExit("Verification requires assertions")
main = Path(sys.argv[1]) if len(sys.argv) > 1 else root / 'results/study-03'
long = Path(sys.argv[2]) if len(sys.argv) > 2 else root / 'results/step-13'


def read(folder, name):
    with (folder / name).open(encoding='utf8') as f:
        return list(csv.DictReader(f))


def verify(folder):
    for line in (folder / 'SHA256.txt').read_text(encoding='utf8').splitlines():
        digest, name = line.split()
        assert hashlib.sha256((folder / name).read_bytes()).hexdigest().upper() == digest
    env = (folder / 'environment.txt').read_text(encoding='utf8').splitlines()
    return next(line for line in env if line.startswith('EXE '))


def check_control(name):
    # Timing is machine dependent. Everything else must match the original study.
    def records(folder):
        return [{k: v for k, v in r.items() if not k.endswith(('_ms', '_us'))}
                for r in read(folder, name)]
    assert records(root / 'results/study-02') == records(main), name


def check_routes():
    routes = (root / 'tests/routes.txt').read_text(encoding='utf8').splitlines()
    hard = [2, 9, 10, 11, 12, 13]
    assert len(routes) == len(hard)
    for folder, name, limit in [(main, 'bfs.csv', '1200000'), (main, 'extended_bfs.csv', '3000000')]:
        limited = []
        for r in read(folder, name):
            if r['limit'] == limit and r['prune'] == '1' and r['result'] == 'limit':
                assert r['expanded'] == limit and int(r['seen']) > int(limit)
                limited.append(int(r['map']))
        assert limited == hard
    for m, line in zip(hard, routes):
        result = find(m)
        assert ' '.join(map(str, result)) == line
        print('Witness', m, 'steps', result[3], 'pushes', result[2])


def check_bound():
    # See docs/diagnosis.md for the two forced upward walks and six lateral walks.
    grid = levels[13]
    (p, boxes), goals, _, _ = tests[13]
    assert p.imag == 6 and {y for y, row in enumerate(grid) if '%' in row} == {6}
    assert boxes == {complex(x, 10) for x in range(2, 23, 4)}
    assert goals == {complex(x, 2) for x in range(2, 23, 4)}
    assert grid[11] == '#   #   #   #   #   #   #' and set(grid[12]) == {'#'}
    assert grid[10] == '# $ # $ # $ # $ # $ # $ #'
    assert grid[8][9:12] == grid[8][17:20] == '###'
    pushes = matching_cost(13)(boxes, goals)
    assert pushes == 68
    lower = pushes + 6 * 8 + 6 + 2 * 2 - 5
    assert lower == 121
    print('Level 13 lower bound', lower)


def write_table(summary, best):
    cells = {tuple(r[:5]): r for r in summary}
    html = ['''<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>逐关诊断 · Q / BOX</title><style>
body{font:16px/1.6 system-ui;color:#17334a;max-width:940px;margin:3vh auto;padding:14px}
h1{font-size:26px}h2{font-size:20px;margin:24px 0 6px}a{color:#1658a6}
table{border-collapse:collapse;width:100%;text-align:center;font-variant-numeric:tabular-nums}
td,th{padding:6px;border:2px solid white;background:#f1f4f7}
thead th{background:#19364c;color:white}small{color:#4f6573}
.won{background:#c6efdf;color:#075744}.some{background:#ffe8be;color:#723700}
div{overflow:auto}table{min-width:610px}</style>
<h1>推箱子逐关诊断</h1>
<p>每组 20 张表。每格左侧为<strong>冻结通关表数</strong>，右侧为训练中至少赢过一次的表数。
绿色表示冻结后有通关记录，浅黄表示只有训练中赢过。灰色 0 · 0 表示两项均为零。</p>
<p>按关卡独立训练，种子 1–20。BFS 列为 120 万展开上限下的剪枝结果。超限关另有可行路线，最短步数未知。</p>''']
    for heading, maps, episodes, steps, modes in [
        ('默认预算 · 5,000 回合，每回合 120 次尝试', [*range(1,18),104], 5000, 120, [0,1,2,3]),
        ('增加训练回合 · 20,000 回合，每回合 120 次尝试', [3,6,17], 20000, 120, [3]),
        ('放宽步限 · 5,000 回合，每回合 240 次尝试', [13], 5000, 240, [0,1,2,3])]:
        html.append(f'<h2>{heading}</h2><div><table><thead><tr><th>关卡</th><th>BFS</th>')
        for i in modes:
            html.append('<th>' + ('基础','仅塑形','仅死格','塑形与死格')[i] + '</th>')
        html.append('</tr></thead><tbody>')
        for m in maps:
            label = f'{best[m]} 步' if m in best else '无解' if m == 104 else '超限'
            html.append(f'<tr><th>{m:02}</th><td>{label}</td>')
            for i in modes:
                r = cells[m, episodes, steps, i//2, i%2]
                ever, won = r[6:8]
                color = 'won' if won else 'some' if ever else ''
                html.append(f'<td class="{color}"><b>{won}</b> · {ever}</td>')
            html.append('</tr>')
        html.append('</tbody></table></div>')
    html.append('''<p><small>仅塑形使用单箱距离势函数。仅死格会提前结束静态死锁回合。
各组复用种子编号。一次冻结执行无法穷尽所有随机平局。</small></p>
<a href="diagnosis.csv">下载逐组统计</a> · <a href="charts.html">查看教学关的回合预算实验</a></html>''')
    (main / 'diagnosis.html').write_text('\n'.join(html), encoding='utf8', newline='\n')


def summarize():
    search = read(main, 'bfs.csv')
    best = {int(r['map']): int(r['steps']) for r in search if r['result'] == 'won'}
    rows = [r for r in read(main, 'learning.csv') if r['algo'] == 'q' and
            r['episodes'] == '5000' and int(r['map']) <= 17]
    rows += read(main, 'diagnostic.csv') + read(long, 'diagnostic.csv')
    groups = defaultdict(list)
    for r in rows:
        assert r['algo'] == 'q' and r['loaded'] == '0'
        assert [float(r[k]) for k in ('alpha', 'gamma', 'epsilon', 'minimum', 'decay')] == [
            .4, .99, .8, .05, .999]
        assert sum(int(r[k]) for k in ('wins','deaths','locks','truncated')) == int(r['episodes'])
        assert (int(r['first']) > 0) == (int(r['wins']) > 0)
        states = replay(r)
        # Last three full periods of player AND box positions must agree.
        r['repeat'] = r['result'] == 'truncated' and any(
            len(states) >= 3*n and states[-3*n:] == states[-n:]*3 for n in range(1, 9))
        key = tuple(int(r[k]) for k in ('map','episodes','max_steps','prune','shape'))
        if r['result'] == 'won':
            assert int(r['steps']) >= best.get(key[0], 0)
        groups[key].append(r)
    expected = {(m, 5000, 120, p, s) for m in [*range(1,18), 104] for p in (0,1) for s in (0,1)}
    expected.update((m, 20000, 120, 1, 1) for m in (3, 6, 17))
    expected.update((13, 5000, 240, p, s) for p in (0,1) for s in (0,1))
    expected.add((1, 5000, 23, 0, 0))
    assert set(groups) == expected
    summary = []
    for key, data in sorted(groups.items()):
        assert sorted(int(r['seed']) for r in data) == list(range(1, 21))
        outcomes = Counter(r['result'] for r in data)
        wins = [int(r['wins']) for r in data]
        summary.append([*key, sum(wins), sum(v > 0 for v in wins),
                        *(outcomes[k] for k in ('won','dead','deadlock','truncated')),
                        sum(r['repeat'] for r in data)])
    with (main / 'diagnosis.csv').open('w', encoding='utf8', newline='') as out:
        w = csv.writer(out)
        w.writerow('map episodes max_steps prune shape train_wins ever_won won dead deadlock truncated repeat_tail'.split())
        w.writerows(summary)
    write_table(summary, best)
    print(len(rows), 'matched evaluations in', len(groups), 'groups')


if __name__ == '__main__':
    assert verify(main) == verify(long)
    verify(root / 'results/study-02')
    check_control('bfs.csv')
    check_control('learning.csv')
    check_routes()
    check_bound()
    summarize()
