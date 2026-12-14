// extengine.cpp -- 通用回合循环 / 训练 / 评估（扩展实验用）
#include "ext/extengine.h"

#include <cmath>

#include "actionselect.h"
#include "config.h"

const int kActionCount = 4;

namespace {
int randomAction(std::mt19937 &rng) {
    std::uniform_int_distribution<int> pick(0, kActionCount - 1);
    return pick(rng);
}

// 复用原项目 actionselect.h。
// 只枚举合法动作，两趟扫描求 max，近似并列随机 tie-break。
int bestLegalAction(const ExtEnv &env, const ExtTable &table, int state, std::mt19937 &rng) {
    return bestActionByQ(
        kActionCount, [&env, state](int a) { return env.next(state, a) >= 0; },
        [&table, state](int a) { return table.get(state, a); }, rng);
}

double maxLegalQ(const ExtEnv &env, const ExtTable &table, int state) {
    return maxQOfLegalActions(
        kActionCount, [&env, state](int a) { return env.next(state, a) >= 0; },
        [&table, state](int a) { return table.get(state, a); });
}

int pickAction(const ExtEnv &env, const ExtTable &table, int state, std::mt19937 &rng, double epsilon) {
    if (epsilon >= 1.0)
        return randomAction(rng);
    if (epsilon > 0.0) {
        std::uniform_real_distribution<double> u01(0.0, 1.0);
        if (u01(rng) < epsilon)
            return randomAction(rng);
    }
    return bestLegalAction(env, table, state, rng);
}

// 势函数塑形：r' = r + gamma*Phi(s') - Phi(s)。potential 为空则原样返回。
double shapedReward(const ExtEnv &env, const Config &cfg, int state, const StepResult &step) {
    if (!env.potential)
        return step.reward;
    RewardBreakdown parts{step.reward, env.potential(state), env.potential(step.next)};
    return parts.total(cfg.gamma);
}

} // namespace

ExtEpisodeResult runExtEpisode(const ExtEnv &env, const ExtTable &readTable, ExtTable *writeTable,
                               std::mt19937 &rng, const Config &cfg, double epsilon, bool learn,
                               ExtAlgo algo) {
    ExtEpisodeResult result;
    const int start = env.start;
    result.states.push_back(start);
    result.outcome = env.initial;
    if (result.outcome != Outcome::Running)
        return result;
    const int limit = cfg.max_steps;
    const bool isSarsa = (algo == ExtAlgo::Sarsa);

    int state = start;
    int sarsaAction = isSarsa ? pickAction(env, readTable, state, rng, epsilon) : -1;

    while (result.steps < limit) {
        const int action = isSarsa ? sarsaAction : pickAction(env, readTable, state, rng, epsilon);
        const StepResult step = env.step(state, action);
        const double reward = shapedReward(env, cfg, state, step);

        ++result.steps;
        result.actions.push_back(action);
        result.rewards.push_back(reward);
        result.ret += reward;
        result.states.push_back(step.next);

        int nextAction = -1;
        if (step.outcome == Outcome::Running && isSarsa) {
            nextAction = pickAction(env, readTable, step.next, rng, epsilon);
            sarsaAction = nextAction; // 行为策略实际选出的动作，下一步真正执行它
        }

        // 无路可走时贪心返回 -1，不能用它索引 Q 表。相邻传送门可合法地回到原格。
        const bool doUpdate =
            learn && writeTable != nullptr && action >= 0 && (isSarsa || env.next(state, action) >= 0);
        if (doUpdate) {
            const int keyState = state;
            const double qOld = readTable.get(state, action);
            double target = reward;
            if (step.outcome == Outcome::Running) {
                if (isSarsa) {
                    if (nextAction >= 0)
                        target += cfg.gamma * readTable.get(step.next, nextAction);
                } else {
                    target += cfg.gamma * maxLegalQ(env, readTable, step.next);
                }
            }
            writeTable->set(keyState, action, qOld + cfg.alpha * (target - qOld));
            result.tdAbsSum += std::fabs(target - qOld);
            ++result.tdUpdates;
        }

        state = step.next;
        if (step.outcome != Outcome::Running) {
            result.outcome = step.outcome;
            break;
        }
    }

    if (result.outcome == Outcome::Running)
        result.outcome = Outcome::Truncated;
    return result;
}
