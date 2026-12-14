// 从 qpilot.cpp / qdead.cpp 提取的稀疏表适配层。
#include "learning.h"
#include "actionselect.h"
#include <algorithm>
#include <stdexcept>

Policy::Policy(const Board &b, Options options) : board(b), opt(options) {
    std::string err;
    if (b.duel())
        throw std::invalid_argument("solo only");
    if (!validateConfig(opt.cfg, "config", err))
        throw std::invalid_argument(err);
    if (opt.shape || opt.prune)
        distance = DeadCells(b).distance;
}

Outcome Policy::classify(const State &s) const {
    if (board.dead(s))
        return Outcome::Dead;
    if (board.won(s))
        return Outcome::Won;
    if (opt.prune) {
        for (int i = 1; i <= board.count[0]; ++i)
            if (distance[s[i]] < 0)
                return Outcome::Deadlock;
    }
    for (int a = 0; a < 4; ++a) {
        State copy = s;
        if (board.step(copy, a) != Move::Blocked)
            return Outcome::Running;
    }
    return Outcome::Deadlock;
}

double Policy::potential(const State &s) const {
    // 忽略其它箱子，每个箱子独立取最近目标。死格距离以常数替代。
    double phi = 0;
    for (int i = 1; i <= board.count[0]; ++i) {
        int d = distance[s[i]];
        phi -= 2.0 * (d < 0 ? 20 : d);
    }
    return phi;
}

static double baseReward(Outcome out) {
    return out == Outcome::Won ? 99 : out == Outcome::Running ? -1 : -101;
}

RewardBreakdown Policy::preview(const State &s, int action) const {
    State t = s;
    if (classify(s) != Outcome::Running || board.step(t, action) == Move::Blocked)
        throw std::invalid_argument("expected legal move from running state");
    Outcome out = classify(t);
    return {baseReward(out), opt.shape ? potential(s) : 0.0,
            opt.shape && out == Outcome::Running ? potential(t) : 0.0};
}

int Policy::id(const State &s) {
    auto pos = index.emplace(s, int(rows.size()));
    if (pos.second) {
        if (rows.size() >= 1000000)
            throw std::length_error("Q table limit: 1000000");
        rows.emplace_back(s, classify(s));
    }
    return pos.first->second;
}

int Policy::next(int s, int a) {
    if (a < 0 || a >= 4)
        return -1;
    if (rows[s].arcs[a] == -2) {
        State k = rows[s].key;
        // id 可能导致 rows 扩容，返回后重新取下标，避免悬空引用。
        int dest = board.step(k, a) == Move::Blocked ? -1 : id(k);
        rows[s].arcs[a] = dest;
    }
    return rows[s].arcs[a];
}

const Values *Policy::values(const State &s) const {
    auto it = index.find(s);
    return it == index.end() ? nullptr : &rows[it->second].q;
}

Stats Policy::train(std::function<void(const Stats &)> progress) {
    auto begin = Clock::now();
    index.clear();
    rows.clear();
    const auto &cfg = opt.cfg;
    ExtEnv env;
    env.start = id(board.start[0]);
    env.initial = rows[env.start].terminal;
    env.next = [&](int s, int a) { return next(s, a); };
    env.step = [&](int s, int a) {
        int t = next(s, a);
        if (t < 0)
            t = s;
        Outcome out = rows[t].terminal;
        return StepResult{t, baseReward(out), out};
    };
    if (opt.shape)
        env.potential = [&](int s) {
            return rows[s].terminal == Outcome::Running ? potential(rows[s].key) : 0.0;
        };
    ExtTable table;
    table.get = [&](int s, int a) { return rows[s].q[a]; };
    table.set = [&](int s, int a, double v) { rows[s].q[a] = v; };
    UpdateSample sample;
    int episode = 0;
    if (progress) {
        // 每批取首次推箱，若没有则保留首次合法更新。受阻探索不会成为样本。
        table.set = [&](int s, int a, double v) {
            const Row &row = rows[s];
            int t = row.arcs[a];
            if (!sample.push && t >= 0) {
                bool push = !std::equal(row.key.begin() + 1, row.key.end(), rows[t].key.begin() + 1);
                if (push || sample.action < 0) {
                    sample.episode = episode;
                    sample.action = a;
                    sample.push = push;
                    sample.reward = preview(row.key, a);
                    sample.oldQ = row.q[a];
                    sample.newQ = v;
                }
            }
            rows[s].q[a] = v;
        };
    }
    std::mt19937 rng(cfg.seed);
    Stats stats;
    double eps = cfg.epsilon, pauseMs = 0;
    int last = 0, prevWins = 0;
    int batch = (cfg.train_episodes + 9) / 10;
    for (int i = 1; i <= cfg.train_episodes; ++i) {
        episode = i;
        auto ep = runExtEpisode(env, table, &table, rng, cfg, eps, true, opt.algo);
        stats.attempts += ep.steps;
        if (ep.outcome == Outcome::Won) {
            auto at = Clock::now();
            std::string path;
            for (int j = 0; j < ep.steps; ++j) {
                int a = ep.actions[j];
                if (a >= 0 && rows[ep.states[j]].arcs[a] >= 0)
                    path += keys[a];
            }
            board.replay(path);
            stats.verifyMs += elapsed(at);
            ++stats.wins;
            if (stats.first < 0)
                stats.first = i;
        } else if (ep.outcome == Outcome::Dead)
            ++stats.dead;
        else if (ep.outcome == Outcome::Deadlock)
            ++stats.locks;
        else
            ++stats.truncated;
        if (i % batch == 0 || i == cfg.train_episodes) {
            stats.episodes = i;
            stats.states = rows.size();
            stats.epsilon = eps;
            stats.rates.push_back(double(stats.wins - prevWins) / (i - last));
            prevWins = stats.wins;
            last = i;
            stats.ms = elapsed(begin) - pauseMs - stats.verifyMs;
            if (progress) {
                auto at = Clock::now();
                stats.samples.push_back(sample);
                sample = UpdateSample{};
                progress(stats);
                pauseMs += elapsed(at);
            }
        }
        eps = std::max(cfg.epsilon_min, eps * cfg.epsilon_decay);
    }
    return stats;
}

// 冻结评估只查表，未知状态按四个零值处理，不注册新行。
Evaluation Policy::evaluate() const {
    if (rows.empty())
        throw std::logic_error("empty policy");
    std::mt19937 rng(10000u + opt.cfg.seed);
    auto at = Clock::now();
    State s = board.start[0];
    Evaluation result;
    result.outcome = classify(s);
    while (result.outcome == Outcome::Running && int(result.path.size()) < opt.cfg.max_steps) {
        const Values *q = values(s);
        State nextState[4];
        bool legal[4];
        for (int a = 0; a < 4; ++a) {
            nextState[a] = s;
            legal[a] = board.step(nextState[a], a) != Move::Blocked;
        }
        int a = bestActionByQ(
            4, [&](int i) { return legal[i]; }, [&](int i) { return q ? (*q)[i] : 0.0; }, rng);
        if (a < 0)
            throw std::logic_error("inconsistent terminal");
        s = nextState[a];
        result.path += keys[a];
        result.outcome = classify(s);
    }
    if (result.outcome == Outcome::Running)
        result.outcome = Outcome::Truncated;
    result.us = 1000 * elapsed(at);
    result.pushes = board.replay(result.path, result.outcome == Outcome::Won);
    return result;
}
