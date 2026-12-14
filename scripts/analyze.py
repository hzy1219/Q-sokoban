"""Independent replay and tiny-map BFS, adapted from the original verify.py."""
from collections import defaultdict, Counter
from pathlib import Path
from statistics import median
from reference import bfs, replay
import csv, hashlib, sys

root = Path(__file__).resolve().parents[1]
folder = Path(sys.argv[1]) if len(sys.argv)>1 else root/'results/study-03'
if not __debug__:
    raise SystemExit("Verification requires assertions")
ref={i:bfs(i) for i in [1,101,102,103,104,105]}
print('Independent BFS',ref)
assert ref=={1:24,101:7,102:10,103:7,104:-1,105:2}

for line in (folder/'SHA256.txt').read_text().splitlines():
    expected, name = line.split()
    assert hashlib.sha256((folder/name).read_bytes()).hexdigest().upper() == expected

def read(file):
    with (folder/file).open(encoding='utf8') as stream:
        return list(csv.DictReader(stream))

search, learning = read('bfs.csv'), read('learning.csv')
assert len(search)==74 and len(learning)==1120
best = {}
timings = defaultdict(list)
for row in search:
    m=int(row['map'])
    status=row['result']
    assert int(row['expanded'])<=int(row['seen'])
    if status=='won':
        replay(row)
        n=int(row['steps'])
        assert best.setdefault(m,n)==n
    elif status=='limit':
        assert row['expanded']==row['limit']
    else:
        assert status=='unsolvable' and m==104
    if m in ref:
        assert ref[m]==int(row['steps'])
    if row['limit']=='2430000':
        timings[m,int(row['prune'])].append(float(row['search_ms']))
assert best[17]==73
print('Shortest lengths',best)
print('BFS medians (ms)',{k:median(v) for k,v in timings.items()})
for p in '01':
    print('Original 17, cap 1.2M, prune='+p,Counter(row['result'] for row in search
          if int(row['map'])<=17 and row['prune']==p and row['limit']=='1200000'))

groups=defaultdict(list)
for r in learning:
    m=int(r['map'])
    replay(r)
    assert r['loaded']=='0'
    assert sum(int(r[k]) for k in ['wins','deaths','locks','truncated'])==int(r['episodes'])
    assert (int(r['first'])>0)==(int(r['wins'])>0)
    if r['result']=='won':
        assert int(r['steps'])>=best[m]
    groups[m,r['algo'],int(r['episodes']),int(r['prune']),int(r['shape'])].append(r)
assert len(groups)==56
print('Verified successful records',sum(r['result']=='won' for r in search+learning))
print('Verified training wins (C++ replay)',sum(int(r['wins']) for r in learning))
print('Total frozen successes',sum(r['result']=='won' for r in learning))

def med(rows, key):
    return round(median(float(r[key]) for r in rows),4)

def won(rows):
    return sum(r['result']=='won' for r in rows)

with (folder/'summary.csv').open('w',encoding='utf8',newline='') as out:
    w=csv.writer(out)
    w.writerow('map algo episodes prune shape won optimal median_steps gap_pct mean_train_win_pct median_setup_ms median_train_ms median_eval_us median_states'.split())
    for k,rows in sorted(groups.items()):
        assert sorted(int(r['seed']) for r in rows)==list(range(1,21))
        steps=[int(r['steps']) for r in rows if r['result']=='won']
        gap=round(100*(sum(steps)/len(steps)/best[k[0]]-1),3) if steps else ''
        values=[*k,len(steps),steps.count(best[k[0]]),median(steps) if steps else '',gap,
                round(5*sum(int(r['wins']) for r in rows)/k[2],3),med(rows,'setup_ms'),
                med(rows,'train_ms'),med(rows,'eval_us'),med(rows,'states')]
        w.writerow(values)
        if k[2]==5000 or k[2]==2000: print(*values)
for m in [1,102]:
    for e in (100,500,1000,2000,5000,10000):
        batches=[groups[m,'q',e,p,s] for p in [0,1] for s in [0,1]]
        print(m,e,[won(g) for g in batches])
for m in (105,101,102,103,1):
    assert won(groups[m,'q',5000,0,0])>=18

def chart(m):
    budgets=(100,500,1000,2000,5000,10000)
    series=[('基础','#2468ba'),('塑形','#c24d22'),('死格','#007d6a'),('组合','#8842a2')]
    html='<article><h2>'+('原关 01 · 传送与陷阱' if m==1 else '教学 102 · 双箱抉择')+'</h2>'
    html+='<table><tr><th>训练回合</th>'+''.join(f'<th>{e:,}</th>' for e in budgets)+'</tr>'
    for j,(label,color) in enumerate(series):
        html+=f'<tr><th style="color:{color}">{label}</th>'
        for e in budgets:
            rows=groups[m,'q',e,j//2,j%2]
            count=won(rows)
            optimal=sum(int(r['steps'])==best[m] for r in rows)
            html+=f'<td title="最短 {optimal}/20，训练中位数 {med(rows,"train_ms")} ms">{count}<i style="background:{color};width:{count*5}%"></i></td>'
        html+='</tr>'
    return html+'</table></article>'

page="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><title>Q / BOX 实验结果</title>
<style>body{font:16px system-ui;color:#142d46;background:#edf2f6;max-width:960px;margin:4vh auto;padding:12px}
article{background:white;border-radius:12px;padding:8px 26px 20px;margin:18px 0}
table{width:100%;text-align:left;border-collapse:collapse;table-layout:fixed}
td,th{padding:8px;border-top:1px solid #eee}i{display:block;height:6px;border-radius:4px;margin-top:6px}
p{line-height:1.65;color:#395064}h2{font-size:20px}</style>
<h1>训练多久，策略才能通关？</h1><p>各格为 20 个训练种子中，冻结后通关的个数。条长表示比例。将鼠标移到数字上可查看最短路命中数和训练耗时中位数。列为独立从零启动的训练预算，同一行跨列复用种子。</p>"""
page+=chart(1)+chart(102)
page+='<p>基础为每次尝试扣 1，通关加 100，失败扣 100。塑形使用单箱距离势函数，死格指静态死锁提前终止。组合同时开启两项。<br>逐次记录见 <a href="learning.csv">learning.csv</a>，精确基准见 <a href="bfs.csv">bfs.csv</a>。</p></html>'
(folder/'charts.html').write_text(page,encoding='utf8')
