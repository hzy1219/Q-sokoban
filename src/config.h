// config.h -- 参数配置（key = value，带范围校验）
#ifndef CONFIG_H
#define CONFIG_H

#include <string>

struct Config
{
    double alpha = 0.4;           // 学习率，范围 (0, 1]
    double gamma = 0.99;           // 折扣因子，范围 [0, 1]
    double epsilon = 0.8;         // 训练 eps 初值，每回合衰减
    double epsilon_min = 0.05;    // eps 下限，范围 [0, 1]，且 <= epsilon
    double epsilon_decay = 0.999; // 每回合乘数，范围 (0, 1]
    int train_episodes = 5000;    // 训练回合数，正整数
    int max_steps = 120;          // 每回合步数绝对上限，正整数
    unsigned int seed = 1;
};

bool applyConfigEntry(Config &, const std::string &, const std::string &,
                      const std::string &, std::string &);
bool validateConfig(const Config &, const std::string &, std::string &);
#endif
