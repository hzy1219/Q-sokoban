"""Offline proof of existence only. Search whole pushes, with free walks in between."""
from collections import defaultdict, deque
from functools import lru_cache
from heapq import heappush, heappop
from itertools import count
from reference import tests, levels, replay


def matching_cost(level):
    _, goals, move, traps = tests[level]
    grid = {complex(x, y) for y, row in enumerate(levels[level])
            for x, c in enumerate(row) if c != '#'}
    # Single-box reverse distances to each goal, including portal pushes.
    back = defaultdict(set)
    for p in grid - traps:
        for a in 'wsad':
            walk = move((p, frozenset()), a)
            if not walk or walk[0] in traps or walk[0] == p:
                continue
            x = walk[0]
            push = move((p, frozenset({x})), a)
            if push:
                back[next(iter(push[1]))].add(x)
    distances = {}
    for g in goals:
        d = distances[g] = {g: 0}
        q = deque([g])
        while q:
            x = q.popleft()
            for y in back[x]:
                if y not in d:
                    d[y] = d[x] + 1
                    q.append(y)

    @lru_cache(maxsize=200000)
    def score(boxes, targets):
        if not boxes:
            return 0
        x = min(boxes, key=lambda z: (z.real, z.imag))
        return min((distances[g][x] + score(boxes - {x}, targets - {g})
                    for g in targets if x in distances[g]), default=10000)

    return score


def find(level):
    start, goals, move, traps = tests[level]
    score = matching_cost(level)
    order = count()
    queue = [(0, 0, next(order), start, '')]
    seen = {start}
    for i in range(100000):
        if not queue:
            break
        _, pushes, _, state, path = heappop(queue)
        if state[1] == goals:
            replay(dict(map=level, pushes=pushes, path=path, steps=len(path), result='won'))
            return level, i, pushes, len(path), path
        walk = deque([(state, '')])
        reached = {state[0]}
        while walk:
            s, prefix = walk.popleft()
            for a in 'wsad':
                t = move(s, a)
                if not t or t[0] in traps:
                    continue
                if t[1] == s[1]:
                    if t[0] not in reached:
                        reached.add(t[0])
                        walk.append((t, prefix + a))
                elif t not in seen:
                    seen.add(t)
                    h = score(t[1], goals)
                    if h < 10000:
                        route = path + prefix + a
                        heappush(queue, (10*h + pushes, pushes+1, next(order), t, route))
    raise RuntimeError(f"No witness found for {level}")


if __name__ == '__main__':
    for level in (2, 9, 10, 11, 12, 13):
        print(*find(level))
