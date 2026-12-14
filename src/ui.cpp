#include "terminal.h"
#include "learning.h"
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <windows.h>

namespace ui {
namespace {
using std::string;
using std::to_string;
const char *direction[] = {"上", "下", "左", "右"};
const char *endNames[] = {"进行中", "通关", "踩中陷阱", "死锁", "步数截断"};
const char *areas[] = {"自由游戏", "双人竞技", "AI 教学", "算法挑战"};
const std::vector<int> zones[] = {{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17},
                                  {201, 202, 203, 204, 205},
                                  {105, 101, 102, 103, 1},
                                  {104, 3, 6, 17, 2, 9, 10, 11, 12, 13}};

string title(int i) {
    if (i > 200)
        return "双人 " + to_string(i - 200);
    switch (i) {
    case 105:
        return "直线入门";
    case 101:
        return "绕到背后";
    case 102:
        return "双箱抉择";
    case 103:
        return "避开陷阱";
    case 104:
        return "角落困局";
    case 1:
        return "原关 01  跨越传送门";
    case 17:
        return "原关 17  六箱密室";
    default:
        return "原关 " + string(i < 10 ? "0" : "") + to_string(i);
    }
}

string policyName(const Board &b, bool local) {
    return (local ? "local-" : "policies/level-") + to_string(b.id) + ".qsb";
}

string shaping(bool enabled) {
    return enabled ? "势能开" : "势能关";
}

string signedNumber(double change, int precision = 2) {
    return (change > 0 ? "+" : "") + num(change, precision);
}

void message(const string &text, int delay = -1) {
    Frame f("智能推箱子", "Q / BOX");
    f.put(5, 10, text, Gold);
    if (delay < 0)
        f.put(5, 21, "按任意键继续", Muted);
    f.show();
    if (delay != 0)
        key(delay);
}

int menu() {
    int index = 0;
    const char *names[] = {"自由游戏", "双人竞技", "AI 教学", "算法挑战", "训练设置", "规则手册"};
    const char *notes[] = {"17 张原图，随时对照 AI", "同屏竞速，先归位者获胜",
                           "从两步直推到跨区传送",   "死锁、六箱与搜索上限",
                           "种子、回合、奖励与探索", "操作、符号和计步方式"};
    while (true) {
        Frame f("智能推箱子", "BFS   /   Q-LEARNING");
        f.put(5, 3, "S O K O B A N    /    解题实验室", Aqua);
        f.put(5, 4, "单人关卡内按 B 搜索、T 训练、X 做对照实验。", Base);
        for (int i = 0; i < 6; ++i) {
            int y = 7 + i * 2;
            f.put(5, y, "  " + to_string(i + 1) + "  ", i == index ? Focus : Muted);
            f.put(13, y, names[i], i == index ? Aqua : Snow);
            f.put(32, y, notes[i], i == index ? Gold : Base);
        }
        f.put(4, 21, "数字直达    W S / 方向键选择    空格确认    Q 退出", Snow);
        f.show();
        int k = key();
        if (k == 'q' || k == '0')
            return 0;
        if (k >= '1' && k <= '6')
            return k - '0';
        if (k == 'w' || k == Up)
            index = (index + 5) % 6;
        if (k == 's' || k == Down)
            index = (index + 1) % 6;
        if (k == ' ' || k == 13)
            return index + 1;
    }
}

void help() {
    Frame f("规则手册", "HOW TO PLAY");
    const char *lines[] = {"@ 玩家一  $ 箱子  . 目标  * 已归位    # 墙    ! 陷阱    % 传送门",
                           "WASD 走动。只能推一个箱子。走、推、传送均算一步，受阻不计。",
                           "箱子推入门会传到另一端。玩家入门时，可沿原方向推开出口的箱子。",
                           "双人用方向键控制 Y，将 M 推到 O。不能推动对方的箱子。",
                           "先完成自己全部目标即获胜。踩陷阱判负，Z 可撤销上一手。",
                           "B 搜最少步数，T 重新训练。两者始终从关卡起点出发，保留手动进度。",
                           "L 读教学策略，K 保存当前策略，O 读本地存档。V 查看成绩。",
                           "回放空格暂停，N 前进，左键回退，+ / - 变速。P 从首帧暂停重看。",
                           "四向 Q 值越大越优。-- 表示受阻，? 表示未见状态，平局随机选。",
                           "G 看静态死格。U 设置参数。J 切换下次训练的势能塑形。"};
    for (int i = 0; i < 10; ++i)
        f.put(3, 3 + i + (i / 2), lines[i], i % 2 ? Base : Aqua);
    f.put(3, 18, "X 做对照实验，按 3 比较势能开关。V 再按 H 逐批查看奖励与 Q 更新。", Mint);
    f.put(3, 21, "按任意键返回", Gold);
    f.show();
    key();
}

int selectLevel(int area, int index) {
    const auto &list = zones[area];
    int n = list.size();
    while (true) {
        Board b(list[index]);
        Frame f(areas[area], "SELECT   /   " + to_string(index + 1) + " OF " + to_string(n));
        for (int i = 0; i < n; ++i) {
            f.put(3, 2 + i, (i == index ? " > " : "   ") + title(list[i]) + " ", i == index ? Focus : Base);
        }
        for (int r = 0; r < b.height; ++r) {
            string row = layouts.at(b.id)[r];
            for (int j = 0; j < b.width; ++j) {
                char c = row[j];
                Color col = c == '#'               ? Muted
                            : c == '@' || c == 'Y' ? Aqua
                            : c == '!'             ? Rose
                            : c == '%'             ? Violet
                                                   : Gold;
                f.put(37 + j, 3 + r, string(1, c), col);
            }
        }
        f.put(37, 18,
              "ID " + to_string(b.id) + "   箱子 " + to_string(b.count[0] + b.count[1]) +
                  (b.portals[0] ? "   双向传送" : "   普通地形"),
              Mint);
        f.put(3, 21, "W S / 方向键选择    空格开始    Q 返回", Snow);
        f.show();
        int k = key();
        if (k == 'q')
            return -1;
        if (k == ' ' || k == 13)
            return index;
        if (k == Up || k == 'w')
            index = (index + n - 1) % n;
        if (k == Down || k == 's')
            index = (index + 1) % n;
    }
}

void settings(Options &o) {
    const char *names[] = {"回合数",     "回合尝试上限", "训练种子", "学习率 alpha", "折扣 gamma",
                           "初始探索率", "探索率下限",   "衰减乘数", "静态死格终止", "势能函数奖励塑形"};
    const char *fields[] = {"train_episodes", "max_steps", "seed",        "alpha",
                            "gamma",          "epsilon",   "epsilon_min", "epsilon_decay"};
    int i = 0;
    bool editing = false;
    string input, note;
    while (true) {
        Frame f("训练设置", "FROM SCRATCH");
        const auto &c = o.cfg;
        string vals[] = {to_string(c.train_episodes),
                         to_string(c.max_steps),
                         to_string(c.seed),
                         num(c.alpha, 5),
                         num(c.gamma, 5),
                         num(c.epsilon, 5),
                         num(c.epsilon_min, 5),
                         num(c.epsilon_decay, 5),
                         o.prune ? "开" : "关",
                         o.shape ? "开" : "关"};
        for (int j = 0; j < 10; ++j) {
            f.put(5, 3 + j, (i == j ? " > " : "   ") + string(names[j]), i == j ? Aqua : Base);
            f.put(33, 3 + j, editing && i == j ? input + "_" : vals[j], i == j ? Gold : Snow);
        }
        f.put(5, 14, "基础奖励    每次尝试 -1   通关另加 100   死亡或死锁另扣 100", Aqua);
        f.put(5, 15, "势能 = -2 x 各箱到最近目标的最少推数之和，单箱不可达按 20 计。");
        f.put(5, 16, "终态势能为 0，步数截断保留势能。J 切换，按 T 从空表训练。");
        f.put(5, 17, o.shape ? "势能开    训练奖励 = 基础奖励 + gamma x 后势能 - 前势能"
                            : "势能关    训练奖励 = 基础奖励，塑形项为 0", Gold);
        if (!note.empty())
            f.put(5, 18, note, Rose);
        f.put(4, 21,
              editing ? "输入新数值    退格删除    空格确认    Q 取消"
                      : "W S 选择    空格编辑 / 切换    R 恢复默认    Q 返回",
              Snow);
        f.show();
        int k = key();
        note.clear();
        if (editing) {
            if (k == 'q')
                editing = false;
            else if (k == 8 && !input.empty())
                input.pop_back();
            else if (((k >= '0' && k <= '9') || k == '.') && input.size() < 12)
                input += char(k);
            else if (k == ' ' || k == 13) {
                Config trial = o.cfg;
                string err;
                if (applyConfigEntry(trial, fields[i], input, "", err) && validateConfig(trial, "", err)) {
                    o.cfg = trial;
                    editing = false;
                } else
                    note = "无效参数，请检查数值范围和探索率下限。";
            }
        } else if (k == 'q')
            return;
        else if (k == 'r')
            o = Options{};
        else if (k == 'j')
            o.shape = !o.shape;
        else if (k == Up || k == 'w')
            i = (i + 9) % 10;
        else if (k == Down || k == 's')
            i = (i + 1) % 10;
        else if (k == ' ' || k == 13) {
            if (i == 8)
                o.prune = !o.prune;
            else if (i == 9)
                o.shape = !o.shape;
            else {
                editing = true;
                input.clear();
            }
        }
    }
}

void drawBoard(Frame &f, const Game &game, const DeadCells *marks, const Policy *policy, int choice) {
    const Board &b = game.board;
    const Turn &t = game.now;
    int x = (62 - b.width * 2) / 2 + 1, y = 2 + (16 - b.height) / 2;
    for (int p = 1; p < int(b.tile.size()); ++p) {
        char c = b.tile[p];
        Color color = c == '#'               ? Wall
                      : c == '!'             ? Danger
                      : c == '%'             ? Portal
                      : c == '.' || c == 'O' ? Mint
                                             : Muted;
        if (c == ' ' && marks && marks->distance[p] < 0) {
            c = 'x';
            color = Muted;
        }
        for (int i = 0; i <= int(b.duel()); ++i) {
            const State &s = t.side[i];
            if (s[0] == p) {
                c = i ? 'Y' : '@';
                color = i ? Violet : Player;
            }
            for (int j = 1; j <= b.count[i]; ++j)
                if (s[j] == p) {
                    bool ok = b.tile[p] == (i ? 'O' : '.');
                    c = ok ? '*' : i ? 'M' : '$';
                    color = ok ? Goal : i ? Violet : Box;
                }
        }
        string cell = c == '#' ? "##" : string(1, c) + " ";
        f.put(x + 2 * ((p - 1) % b.width), y + (p - 1) / b.width, cell, color);
    }
    for (int i = 0; i <= int(b.duel()); ++i) {
        int pos = 3 + 7 * i;
        f.put(63, pos, i ? "P2   Y / M" : "P1   @ / $", i ? Violet : Aqua);
        f.put(63, pos + 1, "步数 " + to_string(t.steps[i]), Snow);
        f.put(63, pos + 2, "推箱 " + to_string(t.pushes[i]), Gold);
        f.put(63, pos + 3, "归位 " + to_string(b.goals(t.side[i], i)) + "/" + to_string(b.count[i]), Mint);
    }
    if (policy) {
        f.put(63, 9, "Q / 贪心", Aqua);
        const auto *q = policy->values(t.side[0]);
        for (int a = 0; a < 4; ++a) {
            State s = t.side[0];
            bool legal = game.winner() < 0 && b.step(s, a) != Move::Blocked;
            string v = !legal ? "--" : q ? num((*q)[a], 2) : "?";
            f.put(63, 10 + a, string(direction[a]) + " " + v, a == choice ? Focus : Base);
        }
        f.put(63, 15, "策略 " + shaping(policy->options().shape), Gold);
    }
    f.put(2, 18,
          b.duel() ? "@ 推 $ 到 .    Y 推 M 到 O    * 已归位    ! 陷阱    % 传送"
                   : "@ 你    $ 箱子    . 目标    * 已归位    ! 陷阱    % 传送    # 墙",
          Base);
}

struct TrainingCancelled {};

void batchView(Frame &f, const Stats &stats, const Options &o, size_t selected) {
    f.put(4, 8, "批次   训练通关率（含探索）", Aqua);
    for (size_t i = 0; i < stats.rates.size(); ++i) {
        f.put(4, 9 + i, to_string(i + 1), i == selected ? Focus : Base);
        f.put(9, 9 + i, bar(stats.rates[i], 20) + "  " + num(stats.rates[i] * 100) + "%", Mint);
    }
    const auto &sample = stats.samples[selected];
    const auto &r = sample.reward;
    double gamma = o.cfg.gamma;
    f.put(41, 8, "第 " + to_string(selected + 1) + " 批   " + shaping(o.shape) +
                     "   gamma " + num(gamma, 5), Aqua);
    if (sample.action < 0) {
        f.put(41, 10, "本批没有合法动作更新。", Gold);
        return;
    }
    f.put(41, 10, "第 " + to_string(sample.episode) + " 回合   向" + direction[sample.action] +
                      (sample.push ? "推箱" : "移动"), Snow);
    f.put(41, 11, o.shape ? "势能     " + num(r.before, 0) + " -> " + num(r.after, 0)
                          : "势能     未参与计算");
    f.put(41, 12, "基础奖励 " + num(r.base, 0));
    double shapingTerm = r.total(gamma) - r.base;
    f.put(41, 13, "塑形项   " + signedNumber(shapingTerm), Gold);
    f.put(41, 14, "训练奖励 " + num(r.total(gamma), 2), Mint);
    f.put(41, 16, "Q  " + num(sample.oldQ, 3) + " -> " + num(sample.newQ, 3), Snow);
    if (o.shape) {
        f.put(41, 17, "同一旧表，Q(开) - Q(关) = " + signedNumber(o.cfg.alpha * shapingTerm, 3), Gold);
        f.put(41, 19, "塑形项 = gamma x 后势能 - 前势能");
    } else
        f.put(41, 18, "开启后，塑形项会加入训练奖励。");
}

struct Session {
    Board board;
    Game player;
    Search search;
    bool searched = false, loaded = false;
    std::unique_ptr<Policy> policy;
    Stats stats;
    Evaluation eval;
    double setup = 0, filmB = -1, filmQ = -1;
    int best = -1, pushes = 0;

    explicit Session(int id) : board(id), player(board) {}
    void solve() {
        message("BFS 搜索中，最多展开 120 万个状态...", 0);
        search = bfs(board);
        searched = true;
        filmB = -1;
    }
    void learn(const Options &o) {
        auto start = Clock::now();
        std::unique_ptr<Policy> model(new Policy(board, o));
        double prep = elapsed(start);
        bool paused = false, fast = false;
        auto log = model->train([&](const Stats &s) {
            if (fast)
                return;
            Frame f(title(board.id), "Q-LEARNING   /   TRAIN");
            f.put(5, 2,
                  "从空表训练     种子 " + to_string(o.cfg.seed) + "     第 " + to_string(s.episodes) +
                      " / " + to_string(o.cfg.train_episodes) + " 回合",
                  Snow);
            f.put(5, 4, bar(double(s.episodes) / o.cfg.train_episodes, 60), Aqua);
            f.put(5, 6,
                  "探索率 " + num(s.epsilon, 3) + "    状态 " + to_string(s.states) + "    训练通关 " +
                      to_string(s.wins),
                  Gold);
            batchView(f, s, o, s.rates.size() - 1);
            f.put(5, 21, "空格 暂停 / 继续    N 下一批    F 跳过等待    Q 取消训练", Snow);
            while (true) {
                Frame page = f;
                page.put(5, 22, paused ? "已暂停，按 N 推进一批。"
                                       : "右侧为本批一次实际更新，优先展示首次推箱。", Gold);
                page.show();
                int k = key(paused ? -1 : 450);
                if (k == 'q')
                    throw TrainingCancelled{};
                if (k == ' ')
                    paused = !paused;
                if (k == 'n' || k == Right) {
                    paused = true;
                    break;
                }
                if (k == 'f' || k == -1) {
                    fast = k == 'f';
                    break;
                }
            }
        });
        policy = std::move(model);
        stats = log;
        setup = prep;
        loaded = false;
        eval = policy->evaluate();
        filmQ = -1;
    }
    void load(bool local) {
        auto start = Clock::now();
        auto model = Policy::load(board, policyName(board, local));
        setup = elapsed(start);
        policy.reset(new Policy(std::move(model)));
        stats = Stats{};
        loaded = true;
        eval = policy->evaluate();
        filmQ = -1;
    }
};

string resultB(const Session &s) {
    if (!s.searched)
        return "未搜索";
    if (s.search.status == Status::Limit)
        return "超限";
    if (s.search.status == Status::Unsolvable)
        return "无解";
    return to_string(s.search.path.size()) + " 步";
}

void history(const Session &s) {
    const auto &stats = s.stats;
    size_t selected = 0;
    for (;;) {
        Frame f(title(s.board.id), "TRAINING   /   分批统计");
        f.put(4, 2, "训练尝试 " + to_string(stats.attempts) + "   末轮探索率 " + num(stats.epsilon, 4));
        f.put(4, 4, "关闭探索，单独评估    " + string(endNames[int(s.eval.outcome)]) +
                      "    实际移动 " + to_string(s.eval.path.size()) + " 步", Gold);
        f.put(4, 6, "右侧取本批首次推箱的 Q 更新。没有推箱时取首次合法更新。");
        batchView(f, stats, s.policy->options(), selected);
        f.put(4, 21, "左右方向键 切换批次    其他键 返回成绩单", Snow);
        f.show();
        int k = key();
        size_t n = stats.rates.size();
        if (k == Left || k == Right)
            selected = (selected + (k == Left ? n - 1 : 1)) % n;
        else
            return;
    }
}

void compare(const Session &s) {
    Frame f(title(s.board.id), "SCORE   /   同一起点");
    f.put(4, 3, "解法", Muted);
    f.put(20, 3, "结果", Muted);
    f.put(34, 3, "推箱", Muted);
    f.put(44, 3, "计算耗时", Muted);
    f.put(63, 3, "回放耗时", Muted);
    f.put(4, 5, "玩家最佳", Snow);
    f.put(20, 5, s.best < 0 ? "未通关" : to_string(s.best) + " 步", Snow);
    if (s.best >= 0)
        f.put(34, 5, to_string(s.pushes));
    f.put(4, 7, "BFS", Aqua);
    f.put(20, 7, resultB(s), Aqua);
    if (s.searched) {
        if (s.search.pushes >= 0)
            f.put(34, 7, to_string(s.search.pushes));
        f.put(44, 7, num(s.search.ms, 3) + " ms");
        if (s.filmB >= 0)
            f.put(63, 7, num(s.filmB / 1000, 2) + " s");
    }
    f.put(4, 9, s.policy && s.policy->options().algo == ExtAlgo::Sarsa ? "SARSA" : "Q-learning", Gold);
    bool won = s.eval.outcome == Outcome::Won;
    f.put(20, 9,
          !s.policy ? "未评估"
          : won     ? to_string(s.eval.path.size()) + " 步"
                    : endNames[int(s.eval.outcome)],
          Gold);
    if (s.policy) {
        if (won)
            f.put(34, 9, to_string(s.eval.pushes));
        f.put(44, 9, num(s.eval.us, 2) + " us");
        if (s.filmQ >= 0)
            f.put(63, 9, num(s.filmQ / 1000, 2) + " s");
        auto &o = s.policy->options();
        f.put(4, 12,
              "种子 " + to_string(o.cfg.seed) + "   回合 " + to_string(o.cfg.train_episodes) + "   表行 " +
                  to_string(s.policy->size()) + (o.prune ? "   死格开" : "   死格关") +
                  "   " + shaping(o.shape),
              Snow);
        f.put(4, 13,
              s.loaded ? "读取策略 " + num(s.setup, 2) + " ms，本次没有训练。"
                       : "准备 " + num(s.setup, 2) + " ms    训练 " + num(s.stats.ms, 2) + " ms    首胜 " +
                             (s.stats.first < 0 ? "无" : to_string(s.stats.first)),
              Base);
        if (!s.loaded)
            f.put(4, 14,
                  "训练    胜 " + to_string(s.stats.wins) + "    死亡 " + to_string(s.stats.dead) +
                      "    死锁 " + to_string(s.stats.locks) + "    截断 " + to_string(s.stats.truncated),
                  Base);
    }
    if (s.searched)
        f.put(4, 16,
              "BFS   展开 " + to_string(s.search.expanded) + "    访问 " + to_string(s.search.seen) +
                  "    死格剪枝 " + to_string(s.search.pruned),
              Aqua);
    if (s.search.status == Status::Solved && won)
        f.put(4, 18, "策略比最短路多走 " + to_string(s.eval.path.size() - s.search.path.size()) + " 步",
              Mint);
    else if (s.search.status == Status::Solved && s.policy &&
             s.search.path.size() > size_t(s.policy->options().cfg.max_steps))
        f.put(4, 18, "步数上限低于最短路，增大每回合上限后重新训练。", Rose);
    else if (s.policy && !s.loaded && !won)
        f.put(4, 18, s.stats.wins ? "训练曾通关，冻结后失败。按 P 检查实际动作。"
                                  : "训练中未出现通关。可按 X 对照奖励和死格设置。", Gold);
    bool hasLog = s.policy && !s.loaded;
    f.put(4, 21,
          hasLog ? "计算为搜索 / 冻结执行。回放含暂停。H 训练曲线，其他键返回。"
                 : "计算为搜索 / 冻结执行。回放含暂停。按任意键返回。",
          Snow);
    while (true) {
        f.show();
        if (key() != 'h' || !hasLog)
            break;
        history(s);
    }
}

void animate(Session &s, bool ai, bool paused = false) {
    const string &path = ai ? s.eval.path : s.search.path;
    if (path.empty()) {
        message("初始即终止，无动作可回放。");
        return;
    }
    Game g(s.board);
    const int delays[] = {2000, 1400, 900, 600, 400, 260, 135, 65, 25};
    int speed = ai ? 2 : 5;
    size_t i = 0;
    auto at = Clock::now();
    while (true) {
        string name = ai ? (s.policy->options().algo == ExtAlgo::Sarsa ? "SARSA" : "Q-LEARNING") : "BFS";
        Frame f(title(s.board.id), name + "   /   REPLAY");
        int action = i == path.size() ? -1 : int(keys.find(path[i]));
        drawBoard(f, g, nullptr, ai ? s.policy.get() : nullptr, action);
        string state = action < 0 ? (ai ? endNames[int(s.eval.outcome)] : "最短路通关")
                       : paused   ? "已暂停"
                                  : "播放中";
        f.put(3, 19,
              state + "   " + to_string(i) + " / " + to_string(path.size()) + "   " +
                  bar(double(i) / path.size(), 24) + "   " + to_string(delays[speed]) + " ms",
              Gold);
        f.put(3, 21, action < 0 ? "回放结束    左键 回退    空格 / Q 返回"
                                : "空格 暂停 / 继续    N / 右键 前进    左键 回退    + - 变速    Q 停止", Snow);
        if (ai && action >= 0) {
            const auto &o = s.policy->options();
            auto r = s.policy->preview(g.now.side[0], action);
            string phi = o.shape ? "  势能 " + num(r.before, 0) + " -> " + num(r.after, 0) : "  势能关";
            f.put(3, 22, "下一步 " + string(direction[action]) + phi + "  基础 " + num(r.base, 0) +
                             "  塑形 " + signedNumber(r.total(o.cfg.gamma) - r.base) +
                             "  奖励 " + num(r.total(o.cfg.gamma), 2), Aqua);
            f.put(63, 16, "冻结不更新 Q", Base);
        }
        f.show();
        if (action < 0) {
            (ai ? s.filmQ : s.filmB) = elapsed(at);
            int k = key(paused ? -1 : ai ? 1400 : 420);
            if (k != Left || !i)
                return;
            paused = true;
            g.undo();
            --i;
            continue;
        }
        int k = key(paused ? -1 : delays[speed]);
        if (k == 'q')
            return;
        if (k == Left) {
            paused = true;
            if (i) {
                g.undo();
                --i;
            }
        }
        if (k == ' ')
            paused = !paused;
        if (k == '+' || k == '=')
            speed = std::min(int(sizeof(delays) / sizeof(delays[0])) - 1, speed + 1);
        if (k == '-')
            speed = std::max(0, speed - 1);
        if (k == -1 || k == 'n' || k == Right) {
            if (k != -1)
                paused = true;
            if (!g.play(action))
                throw std::logic_error("animation disagrees with game");
            ++i;
        }
    }
}

// 每组独立计算，退出后不替换手动进度、成绩或已训练的策略。
void experiments(const Board &board, const Options &base) {
    int k = 0;
    for (;;) {
        Frame f(title(board.id), "EXPERIMENT   /   同关对照");
        f.put(4, 3, "1  BFS 剪枝关 / 开     2  Q-learning / SARSA", Aqua);
        f.put(4, 5, "3  势能塑形关 / 开     4  训练死格终止关 / 开", Aqua);
        f.put(4, 7, "BFS 上限 243 万。学习组从空表训练，按 U 设置的参数执行。");
        f.put(4, 8, "种子 " + to_string(base.cfg.seed) + "  回合 " + to_string(base.cfg.train_episodes) +
                    "  步限 " + to_string(base.cfg.max_steps) +
                    (k == '3' ? "  势能关 / 开" : "  " + shaping(base.shape)) +
                    (k == '4' ? "  死格关 / 开" : base.prune ? "  死格开" : "  死格关"), Gold);
        f.put(4, 18, "仅改变所选项。单次结果不能代表多种子通关率。", Muted);
        f.put(4, 21, "数字 1 - 4 运行对照    Q 返回关卡，保留当前策略与成绩", Snow);
        if (!k) {
            f.show();
            k = key();
            continue;
        }
        if (k == 'q')
            return;
        if (k < '1' || k > '4') {
            k = 0;
            continue;
        }
        f.put(4, 10, k == '1' ? "组别          结果          展开量        搜索 ms"
                              : "组别          冻结结果      训练胜局      表行数       训练 ms", Snow);
        for (int i = 0; i < 2; ++i) {
            int y = 12 + i * 2;
            Frame busy = f;
            busy.put(4, y, "正在计算第 " + to_string(i + 1) + " 组...", Gold);
            busy.show();
            Color col = i ? Mint : Aqua;
            if (k == '1') {
                Search r = bfs(board, 2430000, i != 0);
                f.put(4, y, i ? "剪枝开" : "剪枝关", col);
                f.put(18, y, r.status == Status::Solved ? to_string(r.path.size()) + " 步"
                             : r.status == Status::Limit ? "超限" : "无解", col);
                f.put(32, y, to_string(r.expanded));
                f.put(46, y, num(r.ms, 3));
                continue;
            }
            Options o = base;
            if (k == '2')
                o.algo = i ? ExtAlgo::Sarsa : ExtAlgo::QLearning;
            if (k == '3')
                o.shape = i != 0;
            if (k == '4')
                o.prune = i != 0;
            f.put(4, y, k == '2' ? (i ? "SARSA" : "Q-learning")
                                 : string(k == '3' ? "塑形" : "死格") + (i ? "开" : "关"), col);
            try {
                Policy model(board, o);
                Stats st = model.train();
                Evaluation ev = model.evaluate();
                f.put(18, y, ev.outcome == Outcome::Won ? to_string(ev.path.size()) + " 步"
                                                       : endNames[int(ev.outcome)], col);
                f.put(32, y, to_string(st.wins));
                f.put(46, y, to_string(st.states));
                f.put(59, y, num(st.ms, 2));
                if (k == '3') {
                    string first = st.first < 0 ? "无" : "第 " + to_string(st.first) + " 回合";
                    f.put(8, y + 1, "首胜 " + first + "    训练通关率  首批 " +
                                        num(100 * st.rates.front()) + "%   末批 " +
                                        num(100 * st.rates.back()) + "%", col);
                }
            } catch (const std::length_error &) {
                f.put(18, y, "已达百万行上限，训练中止", Rose);
            }
        }
        f.put(4, 16, k == '1' ? "超限表示预算用尽，不能判定无解。"
                              : "冻结评估关闭探索。训练时间不含建表准备与回放复核。", Base);
        f.show();
        k = key();
    }
}

bool play(int id, Options &o) {
    Session s(id);
    Game &g = s.player;
    bool duel = s.board.duel();
    std::unique_ptr<DeadCells> marks;
    string note;
    while (true) {
        Frame f(title(id), duel ? "VERSUS   /   同屏竞技" : "PLAY   /   手动挑战");
        drawBoard(f, g, marks.get(), s.policy.get(), -1);
        if (!duel) {
            f.put(63, 7, "下次 " + shaping(o.shape), o.shape ? Mint : Base);
            f.put(63, 8, "J 切换势能", Aqua);
        }
        if (note.empty()) {
            if (g.winner() >= 0) {
                if (duel)
                    note = "玩家 " + to_string(g.winner() + 1) + " 获胜！";
                else
                    note = g.winner() == 0 ? "通关！按 V 查看成绩，按 N 进入下一关。"
                                           : "踩中陷阱！按 Z 撤销。";
            } else if (marks && marks->bad(g.now.side[0]))
                note = "箱子陷入静态死格，按 Z 撤销。";
            else if (marks)
                note = "x 表示箱子无法再推到目标的格子。";
            else if (duel)
                note = "WASD 控制 @，方向键控制 Y。踩中陷阱对手获胜。";
            else
                note = "BFS " + resultB(s) + "    策略 " +
                       (!s.policy                        ? "未训练"
                        : s.eval.outcome == Outcome::Won ? to_string(s.eval.path.size()) + " 步"
                                                         : string(endNames[int(s.eval.outcome)])) +
                       "    玩家最佳 " + (s.best < 0 ? "--" : to_string(s.best) + " 步");
        }
        f.put(2, 19, note, Gold);
        f.put(2, 21, "移动 WASD / 方向键   Z 撤销   R 重来   N 下一关   Q 选关", Snow);
        if (!duel)
            f.put(2, 22, "B 搜索 T 训练 L 预置 K 存 O 读 P 回放 V 成绩 G 死格 U 设置 X 实验", Aqua);
        f.show();
        int k = key();
        note.clear();
        if (k == 'q')
            return false;
        if (k == 'n')
            return true;
        if (k == 'r')
            g.reset();
        if (k == 'z')
            g.undo();
        bool arrow = k >= Up && k <= Right;
        auto pos = keys.find(char(k));
        if (arrow || pos != string::npos) {
            if (g.winner() < 0 && !g.play(arrow ? k - Up : int(pos), duel && arrow))
                note = "受阻，步数不变。";
            if (g.winner() >= 0)
                g.verify();
            if (!duel && g.winner() == 0 && (s.best < 0 || g.now.steps[0] < s.best)) {
                s.best = g.now.steps[0];
                s.pushes = g.now.pushes[0];
            }
        }
        if (duel)
            continue;
        if (k == 'j') {
            o.shape = !o.shape;
            note = "下次训练" + shaping(o.shape) + "，按 T 重新训练。当前策略不变。";
        }
        if (k == 'g') {
            if (marks)
                marks.reset();
            else
                marks.reset(new DeadCells(s.board));
        }
        if (k == 'u')
            settings(o);
        if (k == 'v')
            compare(s);
        if (k == 'x')
            experiments(s.board, o);
        if (k == 'b') {
            s.solve();
            if (s.search.status == Status::Solved)
                animate(s, false);
            else
                note = s.search.status == Status::Limit ? "展开预算用尽，仍无法判定有无解。"
                                                        : "穷尽搜索，确定无解。";
        }
        if (k == 'k' && s.policy) {
            try {
                s.policy->save(policyName(s.board, true), true);
                note = "已更新本关本地存档。按 O 可重新加载。";
            } catch (const std::runtime_error &) {
                note = "保存失败，请检查程序目录写权限。";
            }
        }
        if ((k == 'p' || k == 'k') && !s.policy)
            note = "尚无策略，先按 T 训练或 L 加载。";
        if (k == 't' || k == 'o' || k == 'l' || (k == 'p' && s.policy)) {
            try {
                if (k == 't')
                    s.learn(o);
                if (k == 'o' || k == 'l')
                    s.load(k == 'o');
            } catch (const TrainingCancelled &) {
                note = "已取消训练，原策略保留。";
                continue;
            } catch (const std::length_error &) {
                note = "Q 表达到百万行上限，已停止。请减少回合数。";
                continue;
            } catch (const std::runtime_error &) {
                note = "没有可用存档或校验失败。预置仅覆盖 AI 教学区。";
                continue;
            }
            if (s.eval.outcome == Outcome::Won || k == 'p')
                animate(s, true, k == 'p');
            else if (s.eval.path.empty())
                note = "初始即死锁，无动作可回放。按 V 查成绩。";
            else
                note = "策略未通关，" + string(endNames[int(s.eval.outcome)]) +
                       "。按 P 回放失败轨迹，V 查成绩。";
        }
    }
}
} // namespace

int runUI() {
    wchar_t path[MAX_PATH];
    DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (len && len < MAX_PATH) {
        std::wstring exe(path, len);
        SetCurrentDirectoryW(exe.substr(0, exe.find_last_of(L"\\/")).c_str());
    }
    Terminal term;
    Options o;
    while (int item = menu()) {
        if (item == 5)
            settings(o);
        else if (item == 6)
            help();
        else {
            int area = item - 1, index = 0;
            while ((index = selectLevel(area, index)) >= 0) {
                while (play(zones[area][index], o))
                    index = (index + 1) % zones[area].size();
            }
        }
    }
    return 0;
}
} // namespace ui
