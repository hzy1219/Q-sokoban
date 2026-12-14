#include "learning.h"
#include <cmath>
#include <fstream>
#include "config.h"
#include "ext/extengine.h"
#include <iostream>
#include <stdexcept>

#define CHECK(expr)                                                                                        \
    do {                                                                                                   \
        if (!(expr))                                                                                       \
            throw std::runtime_error(#expr);                                                               \
    } while (0)

void rules() {
    static_assert(sizeof(State) == 14, "compact key");
    for (const auto &item : layouts) {
        Board b(item.first);
        CHECK(b.duel() == (item.first > 200));
        CHECK(Game(b).winner() < 0);
    }
    Board one(1);
    CHECK(one.replay("awddddwdssssasdddddsdwww") == 16);
    Board tiny(105);
    Game g(tiny);
    CHECK(g.play(3) && g.play(3) && g.winner() == 0 && !g.play(2));
    g.undo();
    CHECK(g.now.steps[0] == 1 && g.now.pushes[0] == 1 && g.winner() < 0);
    g.reset();
    CHECK(g.history.empty() && g.now.steps[0] == 0);
    Board doors(0, {"#@$%#%..$ #"});
    State k = doors.start[0];
    CHECK(doors.step(k, 3) == Move::Push && k[1] == 6);
    CHECK(doors.step(k, 3) == Move::Push && k[0] == 6 && k[1] == 7);
    Board boundary(0, {"@$%#%", "####."});
    State edge = boundary.start[0];
    CHECK(boundary.step(edge, 3) == Move::Push);
    State blocked = edge;
    CHECK(boundary.step(edge, 3) == Move::Blocked && blocked == edge);
    Board fight(0, {"#@$YM.O!#"});
    Game f(fight);
    CHECK(!f.play(3) && !f.play(2, 1) && f.history.empty());
    Board trap(0, {"#@!$.YMO#"});
    Game t(trap);
    CHECK(t.play(3) && t.winner() == 1);
    t.verify();
    t.undo();
    CHECK(t.play(3, 1) && t.winner() == 1);
    t.verify();
    bool rejected = false;
    try {
        Board bad(0, {"#@$.%#"});
    } catch (const std::invalid_argument &) {
        rejected = true;
    }
    CHECK(rejected);
}

void rewardSamples() {
    // 狭道中起点只能向右推。一步就截断，后继势能仍为 -2。
    Board lane(0, {"#@$ .#"});
    Options o;
    o.cfg.epsilon = o.cfg.epsilon_min = 0;
    o.cfg.train_episodes = o.cfg.max_steps = 1;
    auto observe = [](const Stats &s) { CHECK(s.samples.size() == s.rates.size()); };
    for (bool enabled : {false, true}) {
        o.shape = enabled;
        Policy model(lane, o);
        auto stats = model.train(observe);
        CHECK(stats.truncated == 1 && stats.samples.size() == 1);
        const auto &sample = stats.samples.front();
        CHECK(sample.episode == 1 && sample.action == 3 && sample.push && sample.oldQ == 0);
        CHECK(sample.reward.base == -1);
        CHECK(sample.reward.before == (enabled ? -4 : 0) && sample.reward.after == (enabled ? -2 : 0));
        double expected = enabled ? 1.02 : -1;
        CHECK(std::fabs(sample.reward.total(o.cfg.gamma) - expected) < 1e-10);
        CHECK(std::fabs(sample.newQ - o.cfg.alpha * expected) < 1e-10);
        CHECK(sample.newQ == (*model.values(lane.start[0]))[3]);
    }
    Board trap(0, {"#@!$.#"});
    Policy failed(trap, o);
    auto end = failed.preview(trap.start[0], 3);
    // 唯一的推箱站位是陷阱，单箱不可达按 20 计。踩陷阱后势能归零。
    CHECK(end.base == -101 && end.before == -40 && end.after == 0);
    auto walk = failed.train(observe).samples.front();
    CHECK(!walk.push && walk.reward.total(o.cfg.gamma) == -61);
    o.prune = true;
    CHECK(Policy(Board(104), o).train(observe).samples.front().action == -1);

    // 记录更新不改变随机序列、策略或回放。
    Board tiny(105);
    o.cfg = Config{};
    Policy plain(tiny, o), traced(tiny, o);
    auto a = plain.train(), b = traced.train(observe);
    CHECK(a.samples.empty() && b.samples.size() == 10 && a.rates == b.rates);
    CHECK(a.attempts == b.attempts && plain.size() == traced.size());
    CHECK(plain.evaluate().path == traced.evaluate().path);
    State state = tiny.start[0];
    CHECK(tiny.step(state, 3) == Move::Push);
    auto win = traced.preview(state, 3);
    CHECK(win.before == -2 && win.after == 0 && win.total(o.cfg.gamma) == 101);
    CHECK(*plain.values(state) == *traced.values(state));
}

void learning() {
    Board b(1);
    Options o;
    Policy model(b, o);
    auto stats = model.train();
    auto n = model.size();
    auto ev = model.evaluate();
    CHECK(ev.outcome == Outcome::Won && ev.path.size() == 24 && model.size() == n);
    CHECK(stats.wins + stats.dead + stats.locks + stats.truncated == 5000);
    CHECK(stats.dead > 0 && stats.truncated > 0 && stats.rates.size() == 10);
    model.save("test-policy.qsb", true);
    auto copy = Policy::load(b, "test-policy.qsb");
    CHECK(copy.evaluate().path == ev.path && copy.size() == n);
    CHECK(*copy.values(b.start[0]) == *model.values(b.start[0]));
    bool rejected = false;
    try {
        Policy::load(Board(102), "test-policy.qsb");
    } catch (const std::runtime_error &) {
        rejected = true;
    }
    CHECK(rejected);
    std::ofstream("test-policy.qsb", std::ios::app) << "x";
    rejected = false;
    try {
        Policy::load(b, "test-policy.qsb");
    } catch (const std::runtime_error &) {
        rejected = true;
    }
    CHECK(rejected);
    o.cfg.seed = 9;
    Policy two(Board(102), o);
    two.train();
    CHECK(two.evaluate().path.size() == 11 && two.evaluate().outcome == Outcome::Won);
    o.prune = true;
    o.shape = true;
    Policy stuck(Board(104), o);
    CHECK(stuck.train().locks == 5000 && stuck.evaluate().outcome == Outcome::Deadlock);
    Policy small(Board(105), o);
    small.train();
    CHECK(small.evaluate().outcome == Outcome::Won);
    o.cfg.max_steps = 1;
    Policy shortRun(b, o);
    shortRun.train();
    CHECK(shortRun.evaluate().outcome == Outcome::Truncated);
    // 受阻不更新，终态不自举，截断的最后一步仍自举。
    Config cfg;
    cfg.max_steps = 1;
    cfg.alpha = 1;
    cfg.gamma = .5;
    ExtEnv env;
    ExtTable tab;
    std::mt19937 rng(3);
    double updated = 0;
    env.next = [](int, int a) { return a == 0 ? 1 : -1; };
    tab.get = [](int, int) { return 8.0; };
    tab.set = [&](int, int a, double v) {
        CHECK(a == 0);
        updated = v;
    };
    for (auto end : {Outcome::Won, Outcome::Dead, Outcome::Deadlock, Outcome::Running}) {
        env.step = [&](int, int) { return StepResult{1, -1, end}; };
        auto ep = runExtEpisode(env, tab, &tab, rng, cfg, 0, true, ExtAlgo::QLearning);
        CHECK(ep.outcome == (end == Outcome::Running ? Outcome::Truncated : end));
        CHECK(updated == (end == Outcome::Running ? 3 : -1));
    }
    // 非法方向有更高的值也不能参与最大化。下一状态的合法值为 4、8。
    env.next = [](int s, int a) { return a == 0 || (s == 1 && a == 1) ? 1 : -1; };
    tab.get = [](int, int a) { return a == 0 ? 4.0 : a == 1 ? 8.0 : 1000.0; };
    env.step = [](int, int) { return StepResult{1, -1, Outcome::Running}; };
    env.potential = [](int s) { return s == 0 ? -6.0 : -2.0; };
    cfg.alpha = .25;
    auto shaped = runExtEpisode(env, tab, &tab, rng, cfg, 0, true, ExtAlgo::QLearning);
    CHECK(shaped.outcome == Outcome::Truncated && shaped.tdUpdates == 1);
    CHECK(shaped.rewards[0] == 4 && updated == 5); // 4 + .25 * (4 + .5 * 8 - 4)
}

// 独立搜索提供可行路径，逐步确认游戏能通过且静态剪枝不会排除这些路径。
void witnesses(const char *file) {
    std::ifstream input(file);
    for (int expected : {2, 9, 10, 11, 12, 13}) {
        int id, expanded, pushes, steps;
        std::string path;
        CHECK(input >> id >> expanded >> pushes >> steps >> path);
        CHECK(id == expected && int(path.size()) == steps);
        Board b(id);
        CHECK(b.replay(path) == pushes);
        Game g(b);
        DeadCells cells(b);
        for (char c : path) {
            CHECK(g.play(int(keys.find(c))));
            CHECK(!cells.bad(g.now.side[0]));
        }
        CHECK(g.winner() == 0);
        g.verify();
    }
}

int main(int argc, char **argv) {
    CHECK(argc == 2);
    witnesses(argv[1]);
    rewardSamples();
    learning();
    rules();
    CHECK(bfs(Board(1), 1).status == Status::Limit);
    for (auto pair :
         std::map<int, int>{{1, 24}, {101, 7}, {102, 10}, {103, 7}, {104, -1}, {105, 2}, {17, 73}}) {
        Board b(pair.first);
        for (bool prune : {true, false}) {
            Search r = bfs(b, 2430000, prune);
            if (pair.second < 0)
                CHECK(r.status == Status::Unsolvable);
            else
                CHECK(r.status == Status::Solved && int(r.path.size()) == pair.second);
            std::cout << b.id << " prune=" << prune << " expanded=" << r.expanded
                      << " len=" << r.path.size() << " ms=" << r.ms << "\n";
        }
    }
    CHECK(layouts.size() == 27);
    for (const auto &item : layouts)
        for (const auto &row : item.second)
            CHECK(row.size() == item.second.front().size() && !row.empty());
    Config c;
    std::string err;
    CHECK(validateConfig(c, "default", err));
    CHECK(!applyConfigEntry(c, "seed", "-1", "test", err));
    CHECK(!applyConfigEntry(c, "alph", "0", "test", err));
    std::cout << "checks passed\n";
}
