#pragma once
#include "search.h"
#include "config.h"
#include "ext/extengine.h"
#include <unordered_map>

struct Options {
    Config cfg;
    bool prune = false, shape = false;
    ExtAlgo algo = ExtAlgo::QLearning;
};
struct UpdateSample {
    int episode = 0, action = -1;
    bool push = false;
    RewardBreakdown reward = {};
    double oldQ = 0, newQ = 0;
};
struct Stats {
    int episodes = 0, wins = 0, dead = 0, locks = 0, truncated = 0, first = -1;
    int attempts = 0;
    size_t states = 0;
    double ms = 0, verifyMs = 0, epsilon = 0;
    std::vector<double> rates;
    std::vector<UpdateSample> samples; // 仅交互训练，每批最多保留一次实际更新
};
struct Evaluation {
    Outcome outcome = Outcome::Running;
    std::string path;
    int pushes = 0;
    double us = 0;
};

using Values = std::array<double, 4>;
struct Row {
    State key;
    Outcome terminal;
    int arcs[4] = {-2,-2,-2,-2}; // -2 未计算，-1 受阻
    Values q = {};
    Row(State s, Outcome t) : key(s), terminal(t) {}
};

// 持有地图副本，训练、存档共享稳定的状态键。缓存的整数编号不跨文件。
class Policy {
    Board board;
    Options opt;
    std::vector<int> distance;
    std::unordered_map<State,int,Hash> index;
    std::vector<Row> rows;
    Outcome classify(const State &s) const;
    double potential(const State &s) const;
    int id(const State &s);
    int next(int s, int a);
public:
    Policy(const Board &b, Options options);
    const Options &options() const { return opt; }
    size_t size() const { return rows.size(); }
    const Values *values(const State &s) const;
    RewardBreakdown preview(const State &s, int action) const;
    Stats train(std::function<void(const Stats &)> progress = {});
    Evaluation evaluate() const;
    void save(const std::string &file, bool replace = false) const;
    static Policy load(const Board &b, const std::string &file);
};
