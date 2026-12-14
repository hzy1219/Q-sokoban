// 源自原游戏 initGame、updateGame、updateGame2 和 probe.h。
#include "game.h"
#include <algorithm>
#include <stdexcept>

const std::string keys = "wsad";

Board::Board(int number) : Board(number, layouts.at(number)) {
}

Board::Board(int number, const Layout &rows)
    : id(number), width(rows.empty() ? 0 : rows.front().size()), height(rows.size()) {
    if (height <= 0 || height > 50 || width <= 0 || width > 200)
        throw std::invalid_argument("invalid dimensions");
    int doors = 0, targets[2] = {};
    for (const auto &row : rows) {
        if (int(row.size()) != width)
            throw std::invalid_argument("ragged map");
        for (char c : row) {
            const int p = tile.size();
            if (std::string("# .!%@+$*YMO").find(c) == std::string::npos)
                throw std::invalid_argument("unknown tile");
            int side = c == 'Y' || c == 'M' || c == 'O';
            if (c == '@' || c == '+' || c == 'Y') {
                if (start[side][0])
                    throw std::invalid_argument("duplicate player");
                start[side][0] = p;
            }
            if (c == '$' || c == '*' || c == 'M') {
                if (++count[side] > 6)
                    throw std::invalid_argument("too many boxes");
                start[side][count[side]] = p;
            }
            if (c == '%') {
                if (doors == 2)
                    throw std::invalid_argument("too many doors");
                portals[doors++] = p;
            }
            if (c == '*' || c == '+')
                c = '.';
            if (c == '.' || c == 'O')
                ++targets[side];
            tile += std::string("#.!%O").find(c) == std::string::npos ? ' ' : c;
        }
    }
    if (doors == 1 || !start[0][0] || !count[0] || bool(start[1][0]) != duel() || targets[0] != count[0] ||
        targets[1] != count[1])
        throw std::invalid_argument("unpaired portal, player or goal");
}

int Board::goals(const State &s, int side) const {
    int n = 0;
    for (int i = 1; i <= count[side]; ++i)
        n += tile[s[i]] == (side ? 'O' : '.');
    return n;
}

int Board::neighbor(int p, int a) const {
    if (a == 2 && (p - 1) % width == 0)
        return 0;
    if (a == 3 && p % width == 0)
        return 0;
    const int delta[] = {-width, width, -1, 1};
    int q = p + delta[a];
    return q > 0 && q < int(tile.size()) ? q : 0;
}

Move Board::step(State &s, int action, const State *other) const {
    if (action < 0 || action >= 4)
        return Move::Blocked;
    auto blocked = [&](int p) {
        return tile[p] == '#' || (other && std::find(other->begin(), other->end(), p) != other->end());
    };
    auto box = [&](int p) { return std::find(s.begin() + 1, s.end(), p); };
    int x = neighbor(s[0], action);
    if (blocked(x))
        return Move::Blocked;
    // 玩家入门先传送，若出口压着己方箱子，沿原方向推出一格，不再连传。
    bool through = tile[x] == '%';
    if (through)
        x = exitOf(x);
    if (blocked(x))
        return Move::Blocked;
    auto it = box(x);
    if (it == s.end()) {
        s[0] = x;
        return Move::Walk;
    }
    int y = neighbor(x, action);
    if (blocked(y))
        return Move::Blocked;
    // 普通推箱入门时按原规则检查出口占用。
    if (!through && tile[y] == '%')
        y = exitOf(y);
    if (blocked(y) || box(y) != s.end())
        return Move::Blocked;
    *it = y;
    s[0] = x;
    auto end = box(0);
    std::sort(s.begin() + 1, end);
    return Move::Push;
}

int Board::replay(const std::string &path, bool requireWin) const {
    if (duel())
        throw std::invalid_argument("solo replay only");
    State state = start[0];
    int pushes = 0;
    for (char c : path) {
        auto pos = keys.find(c);
        if (dead(state) || won(state) || pos == std::string::npos)
            throw std::logic_error("invalid replay");
        auto move = step(state, int(pos));
        if (move == Move::Blocked)
            throw std::logic_error("blocked replay");
        pushes += move == Move::Push;
    }
    if (requireWin && (dead(state) || !won(state)))
        throw std::logic_error("not solved");
    return pushes;
}

void Game::reset() {
    history.clear();
    now = Turn{};
    for (int i = 0; i < 2; ++i)
        now.side[i] = board.start[i];
}

void Game::undo() {
    if (!history.empty()) {
        now = history.back().before;
        history.pop_back();
    }
}

int Game::winner() const {
    for (int i = 0; i <= int(board.duel()); ++i) {
        if (board.dead(now.side[i]))
            return 1 - i;
        if (board.won(now.side[i], i))
            return i;
    }
    return -1;
}

bool Game::play(int action, int who) {
    if (who < 0 || who > int(board.duel()) || winner() >= 0)
        return false;
    Turn next = now;
    auto move = board.step(next.side[who], action, board.duel() ? &now.side[1 - who] : nullptr);
    if (move == Move::Blocked)
        return false;
    ++next.steps[who];
    next.pushes[who] += move == Move::Push;
    history.push_back({now, action, who});
    now = next;
    return true;
}

// 重放实际的按键和玩家顺序，包括双人对战。撤销后只保留当前分支。
void Game::verify() const {
    Game copy(board);
    for (const Undo &u : history) {
        if (!copy.play(u.action, u.who))
            throw std::logic_error("invalid turn log");
    }
    for (int i = 0; i < 2; ++i) {
        if (now.side[i] != copy.now.side[i] || now.steps[i] != copy.now.steps[i] ||
            now.pushes[i] != copy.now.pushes[i])
            throw std::logic_error("game replay mismatch");
    }
}
