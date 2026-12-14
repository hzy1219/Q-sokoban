// 基于原型 pruned.cpp。单箱有向边仍由游戏规则生成，包括从传送门出口推箱。
#include "search.h"
#include <algorithm>
#include <stdexcept>
#include <unordered_set>
#include <memory>

DeadCells::DeadCells(const Board &b) : distance(b.tile.size(), -1) {
    if (b.duel())
        throw std::invalid_argument("single-player only");
    std::vector<std::vector<int>> rev(b.tile.size());
    std::vector<int> todo;
    int n = b.tile.size();
    for (int box = 1; box < n; ++box) {
        if (b.tile[box] == '#')
            continue;
        if (b.tile[box] == '.') {
            distance[box] = 0;
            todo.push_back(box);
        }
        // 忽略其它箱子、允许玩家站在任何安全格，只会放宽真实推箱条件。
        for (int p = 1; p < n; ++p) {
            if (p == box || b.tile[p] == '#' || b.tile[p] == '!')
                continue;
            for (int a = 0; a < 4; ++a) {
                State s = {{uint16_t(p), uint16_t(box)}};
                if (b.step(s, a) == Move::Push && !b.dead(s))
                    rev[s[1]].push_back(box);
            }
        }
    }
    for (size_t i = 0; i < todo.size(); ++i) {
        int to = todo[i];
        for (int from : rev[to]) {
            if (distance[from] >= 0)
                continue;
            distance[from] = distance[to] + 1;
            todo.push_back(from);
        }
    }
}

bool DeadCells::bad(const State &s) const {
    for (size_t i = 1; i < s.size() && s[i]; ++i)
        if (distance[s[i]] < 0)
            return true;
    return false;
}

Search bfs(const Board &b, size_t limit, bool prune) {
    if (b.duel() || limit > 3000000)
        throw std::invalid_argument("invalid BFS request");
    auto begin = Clock::now();
    Search r;
    std::unique_ptr<DeadCells> test;
    if (prune)
        test.reset(new DeadCells(b));
    r.prep = prune ? elapsed(begin) : 0;
    struct Node {
        State key;
        int parent;
        char command;
    };
    std::vector<Node> queue = {{b.start[0], -1, ' '}};
    std::unordered_set<State, Hash> seen = {b.start[0]};
    size_t head = 0;
    while (head < queue.size()) {
        const State state = queue[head].key;
        if (b.won(state)) {
            r.status = Status::Solved;
            for (int i = int(head); i > 0; i = queue[i].parent)
                r.path += queue[i].command;
            std::reverse(r.path.begin(), r.path.end());
            break;
        }
        if (head == limit)
            break;
        for (int a = 0; a < 4; ++a) {
            State next = state;
            if (b.step(next, a) == Move::Blocked || b.dead(next))
                continue;
            if (test && test->bad(next)) {
                ++r.pruned;
                continue;
            }
            if (seen.insert(next).second)
                queue.push_back({next, int(head), keys[a]});
        }
        ++head;
    }
    if (head == queue.size())
        r.status = Status::Unsolvable;
    r.expanded = head;
    r.seen = queue.size();
    r.ms = elapsed(begin);
    if (r.status == Status::Solved)
        r.pushes = b.replay(r.path);
    return r;
}
