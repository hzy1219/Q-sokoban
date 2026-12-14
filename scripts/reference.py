"""Independent map rules and replay checks for offline experiments."""
from collections import deque
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
src = (root / 'src/levels.cpp').read_text(encoding='utf8')
levels = {int(i): re.findall(r'"(.+?)"', block)
          for i, block in re.findall(r'\{(\d+), \{(.*?)\}\}', src, re.S) if int(i) < 200}
assert len(levels) == 22


def env(m):
    grid = {complex(j, i): c for i, line in enumerate(levels[m])
            for j, c in enumerate(line) if c != '#'}

    def where(symbol):
        return frozenset(p for p, tile in grid.items() if tile == symbol)

    targets = where('.')
    start = (next(iter(where('@'))), where('$'))
    doors = where('%')
    traps = where('!')

    def move(state, action):
        p, boxes = state
        delta = {'w': -1j, 'a': -1, 's': 1j, 'd': 1}[action]
        x = p + delta
        if x not in grid:
            return None
        portal = x in doors
        if portal:
            x = next(iter(doors - {x}))
        if x not in boxes:
            return x, boxes
        y = x + delta
        if y not in grid:
            return None
        if not portal and y in doors:
            y = next(iter(doors - {y}))
        if y in boxes:
            return None
        return x, (boxes - {x}) | {y}

    return start, targets, move, traps


tests = {m: env(m) for m in levels}


def bfs(m):
    start, goals, move, traps = tests[m]
    queue = deque([(start, 0)])
    seen = {start}
    while queue:
        state, n = queue.popleft()
        if state[1] == goals:
            return n
        for action in 'wsad':
            after = move(state, action)
            if after and after[0] not in traps and after not in seen:
                seen.add(after)
                queue.append((after, n + 1))
    return -1


def replay(row):
    state, target, move, traps = tests[int(row['map'])]
    trace = [state]
    pushes = 0
    for action in row['path']:
        assert state[0] not in traps and state[1] != target
        after = move(state,action)
        assert after, row
        pushes += after[1] != state[1]
        state = after
        trace.append(state)
    assert pushes == int(row['pushes'])
    assert (state[0] in traps) == (row['result']=='dead')
    assert (state[1]==target) == (row['result']=='won')
    if row['result']=='won':
        assert int(row['steps'])==len(row['path'])
    else:
        assert int(row['steps']) == -1
        if row['result']=='truncated':
            assert len(row['path'])==int(row['max_steps'])
    return trace
