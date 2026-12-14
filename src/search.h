#pragma once
#include "game.h"
#include <chrono>

using Clock = std::chrono::steady_clock;
inline double elapsed(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

// 松弛问题中，单箱到任一目标所需的最少推数。-1 表示不可能。
struct DeadCells {
    std::vector<int> distance;
    explicit DeadCells(const Board &board);
    bool bad(const State &s) const;
};

enum class Status { Solved, Unsolvable, Limit };
struct Search {
    Status status = Status::Limit;
    size_t expanded = 0, seen = 0, pruned = 0;
    int pushes = -1;
    double ms = 0, prep = 0;
    std::string path;
};

Search bfs(const Board &board, size_t limit = 1200000, bool prune = true);
