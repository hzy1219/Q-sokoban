// extengine.h -- 扩展实验的通用回合循环
#ifndef EXT_ENGINE_H
#define EXT_ENGINE_H

#include <functional>
#include <iosfwd>
#include <random>
#include <string>
#include <vector>

struct Config;
enum class Outcome { Running, Won, Dead, Deadlock, Truncated };
struct StepResult
{
    int next;
    double reward;
    Outcome outcome;
};

// 训练与逐步预览共用计算顺序。关闭塑形时两项势能均不参与计算。
struct RewardBreakdown {
    double base, before, after;
    double total(double gamma) const { return base + gamma * after - before; }
};

// 动态注册状态。next 返回负值表示受阻，step 返回真实终态。
struct ExtEnv
{
    int start = 0;
    Outcome initial = Outcome::Running;
    std::function<int(int, int)> next;
    std::function<StepResult(int, int)> step;
    // 势函数塑形用：potential(s) 为空表示不塑形。
    std::function<double(int)> potential;
};

struct ExtTable
{
    std::function<double(int, int)> get;
    std::function<void(int, int, double)> set;
};

enum class ExtAlgo
{
    QLearning,
    Sarsa
};

struct ExtEpisodeResult
{
    int steps = 0;
    Outcome outcome = Outcome::Running;
    double ret = 0.0; // 累计回报（塑形时是塑形后的 reward，诊断用）
    std::vector<int> states;
    std::vector<int> actions;
    std::vector<double> rewards;
    double tdAbsSum = 0.0;
    int tdUpdates = 0;
};

// 跑一个回合。learn=true 时按 algo 更新 writeTable（readTable 可与它是同一张表）。
ExtEpisodeResult runExtEpisode(const ExtEnv &env, const ExtTable &readTable, ExtTable *writeTable,
                               std::mt19937 &rng, const Config &cfg, double epsilon, bool learn,
                               ExtAlgo algo);


#endif
