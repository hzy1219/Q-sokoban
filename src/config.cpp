#include "config.h"

#include <cctype>
#include <sstream>

namespace {

std::string trim(const std::string &s) {
    std::size_t b = 0;
    std::size_t e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b])))
        ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1])))
        --e;
    return s.substr(b, e - b);
}

bool parseDouble(const std::string &s, double &out) {
    std::istringstream ss(s);
    char extra = '\0';
    return static_cast<bool>(ss >> out) && !(ss >> extra);
}

bool parseInt(const std::string &s, int &out) {
    std::istringstream ss(s);
    char extra = '\0';
    return static_cast<bool>(ss >> out) && !(ss >> extra);
}

bool inRange(double v, double lo, double hi) {
    return v >= lo && v <= hi;
}

} // namespace

bool applyConfigEntry(Config &cfg, const std::string &rawKey, const std::string &rawValue,
                      const std::string &where, std::string &err) {
    const std::string key = trim(rawKey);
    std::string value = trim(rawValue);
    // 允许行尾注释：alpha = 0.1   # 学习率
    const std::size_t hash = value.find('#');
    if (hash != std::string::npos)
        value = trim(value.substr(0, hash));

    if (key.empty()) {
        err = where + "：配置项名为空";
        return false;
    }

    const bool isDoubleKey = (key == "alpha" || key == "gamma" || key == "epsilon" ||
                              key == "epsilon_min" || key == "epsilon_decay");
    const bool isIntKey = (key == "train_episodes" || key == "max_steps" || key == "seed");

    if (!isDoubleKey && !isIntKey) {
        err = where + "：未知参数 " + key;
        return false;
    }

    double dv = 0.0;
    int iv = 0;
    if (isDoubleKey) {
        if (!parseDouble(value, dv)) {
            err = where + "：'" + key + "' 的值 '" + value + "' 无法解析为小数";
            return false;
        }
    } else if (!parseInt(value, iv)) {
        err = where + "：'" + key + "' 的值 '" + value + "' 无法解析为整数";
        return false;
    }

    if (key == "alpha") {
        cfg.alpha = dv;
    } else if (key == "gamma") {
        cfg.gamma = dv;
    } else if (key == "epsilon") {
        cfg.epsilon = dv;
    } else if (key == "epsilon_min") {
        cfg.epsilon_min = dv;
    } else if (key == "epsilon_decay") {
        cfg.epsilon_decay = dv;
    } else if (key == "train_episodes") {
        cfg.train_episodes = iv;
    } else if (key == "max_steps") {
        cfg.max_steps = iv;
    } else if (key == "seed") {
        if (iv < 0) {
            err = where + "：seed 不能为负数";
            return false;
        }
        cfg.seed = static_cast<unsigned int>(iv);
    }

    return true;
}

bool validateConfig(const Config &cfg, const std::string &where, std::string &err) {
    if (!inRange(cfg.alpha, 0.0, 1.0) || cfg.alpha == 0.0) {
        err = where + "：alpha 必须在 (0, 1] 范围内";
        return false;
    }
    if (!inRange(cfg.gamma, 0.0, 1.0)) {
        err = where + "：gamma 必须在 [0, 1] 范围内";
        return false;
    }
    if (!inRange(cfg.epsilon, 0.0, 1.0)) {
        err = where + "：epsilon 必须在 [0, 1] 范围内";
        return false;
    }
    if (!inRange(cfg.epsilon_min, 0.0, 1.0)) {
        err = where + "：epsilon_min 必须在 [0, 1] 范围内";
        return false;
    }
    if (cfg.epsilon_min > cfg.epsilon) {
        err = where + "：epsilon_min 不能大于 epsilon（否则衰减无意义）";
        return false;
    }
    if (!inRange(cfg.epsilon_decay, 0.0, 1.0) || cfg.epsilon_decay == 0.0) {
        err = where + "：epsilon_decay 必须在 (0, 1] 范围内";
        return false;
    }
    if (cfg.train_episodes <= 0) {
        err = where + "：train_episodes 必须为正整数";
        return false;
    }
    if (cfg.max_steps <= 0) {
        err = where + "：max_steps 必须为正整数";
        return false;
    }
    if (cfg.train_episodes > 100000 || cfg.max_steps > 2000 || cfg.seed > 2147483647u) {
        err = where + "：回合上限 100000，步数上限 2000，种子上限 2147483647";
        return false;
    }
    return true;
}
