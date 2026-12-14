#pragma once
#include "levels.h"
#include <array>
#include <cstdint>

// 每方的状态为玩家位置和最多六个有序箱位。格号从 1 开始，0 留给空槽。
using State = std::array<uint16_t, 7>;
struct Hash {
    size_t operator()(const State &s) const {
        size_t h = 0;
        for (auto x : s) h = (h ^ x) * 1099511628211ULL;
        return h;
    }
};
extern const std::string keys;
enum class Move { Blocked, Walk, Push };

struct Board {
    int id, width, height;
    std::string tile = "#";
    State start[2] = {};
    int count[2] = {};
    int portals[2] = {};

    explicit Board(int number);
    Board(int number, const Layout &rows);
    bool duel() const { return count[1] != 0; }
    bool dead(const State &s) const { return tile[s[0]] == '!'; }
    int goals(const State &s, int side = 0) const;
    bool won(const State &s, int side = 0) const { return goals(s, side) == count[side]; }
    Move step(State &s, int action, const State *other = nullptr) const;
    int replay(const std::string &path, bool requireWin = true) const;
private:
    int neighbor(int p, int a) const;
    int exitOf(int p) const { return portals[0] == p ? portals[1] : portals[0]; }
};

struct Turn {
    State side[2];
    int steps[2] = {}, pushes[2] = {};
};

struct Undo {
    Turn before;
    int action, who;
};

struct Game {
    const Board &board;
    Turn now;
    std::vector<Undo> history;
    explicit Game(const Board &b) : board(b) { reset(); }
    void reset();
    void undo();
    int winner() const; // -1 表示仍在游戏中
    bool play(int action, int who = 0);
    void verify() const;
};
