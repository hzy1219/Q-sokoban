#include "learning.h"
#include "terminal.h"
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <sstream>

namespace {
int number(const std::string &s) {
    size_t end;
    int v = std::stoi(s, &end);
    if (end != s.size() || v < 0)
        throw std::invalid_argument("expected nonnegative integer");
    return v;
}

void searchRow(const Board &b, int limit, bool prune) {
    Search r = bfs(b, limit, prune);
    const char *name = r.status == Status::Solved  ? "won"
                       : r.status == Status::Limit ? "limit"
                                                   : "unsolvable";
    std::cout << b.id << ',' << limit << ',' << prune << ',' << name << ',' << r.expanded << ',' << r.seen
              << ',' << r.pruned << ',' << r.prep << ',' << r.ms << ','
              << (r.pushes < 0 ? -1 : int(r.path.size())) << ',' << r.pushes << ',' << r.path << std::endl;
}

void learnRow(const Board &b, Options o, const std::string &load, const std::string &save) {
    auto start = Clock::now();
    Policy model = load.empty() ? Policy(b, o) : Policy::load(b, load);
    double setup = elapsed(start);
    Stats st;
    if (load.empty())
        st = model.train();
    auto ev = model.evaluate();
    if (!save.empty())
        model.save(save);
    o = model.options();
    const auto &c = o.cfg;
    const char *names[] = {"running", "won", "dead", "deadlock", "truncated"};
    std::cout << b.id << ',' << (o.algo == ExtAlgo::Sarsa ? "sarsa" : "q") << ',' << c.seed << ','
              << c.train_episodes << ',' << c.max_steps << ',' << c.alpha << ',' << c.gamma << ','
              << c.epsilon << ',' << c.epsilon_min << ',' << c.epsilon_decay << ',' << o.prune << ','
              << o.shape << ',' << st.wins << ',' << st.dead << ',' << st.locks << ',' << st.truncated
              << ',' << st.first << ',' << st.attempts << ',' << model.size() << ',' << setup << ','
              << st.ms << ',' << st.verifyMs << ',' << ev.us << ',' << names[int(ev.outcome)] << ','
              << (ev.outcome == Outcome::Won ? int(ev.path.size()) : -1) << ',' << ev.pushes << ','
              << ev.path << ',' << !load.empty() << std::endl;
}
} // namespace

int main(int argc, char **argv) try {
    if (argc == 1)
        return ui::runUI();
    std::string cmd = argv[1];
    if (cmd == "--help") {
        std::cout
            << "sokoban [--bfs ID [limit [0|1]] | --load ID FILE | --train ID [key=value ...]]\n"
               "seed train_episodes max_steps alpha gamma epsilon epsilon_min epsilon_decay\n"
               "prune=0|1 shape=0|1 algo=q|sarsa save=FILE seeds=N (sequential seeds)\n";
        return 0;
    }
    if (argc < 3)
        throw std::invalid_argument("missing level ID");
    Board b(number(argv[2]));
    std::cout << std::setprecision(12);
    if (cmd == "--bfs" && argc <= 5) {
        int limit = argc > 3 ? number(argv[3]) : 1200000;
        int prune = argc > 4 ? number(argv[4]) : 1;
        if (prune > 1)
            throw std::invalid_argument("prune=0|1");
        std::cout << "map,limit,prune,result,expanded,seen,pruned,prep_ms,search_ms,steps,pushes,path\n";
        searchRow(b, limit, prune);
        return 0;
    }
    Options o;
    int runs = 1;
    std::string load, save, err;
    if (cmd == "--load" && argc == 4)
        load = argv[3];
    else if (cmd == "--train") {
        for (int i = 3; i < argc; ++i) {
            std::string arg = argv[i];
            size_t eq = arg.find('=');
            if (eq == std::string::npos || eq + 1 == arg.size())
                throw std::invalid_argument("expected key=value");
            std::string k = arg.substr(0, eq), v = arg.substr(eq + 1);
            if (k == "save")
                save = v;
            else if (k == "seeds")
                runs = number(v);
            else if (k == "algo" && (v == "sarsa" || v == "q"))
                o.algo = v == "q" ? ExtAlgo::QLearning : ExtAlgo::Sarsa;
            else if (k == "prune" && (v == "0" || v == "1"))
                o.prune = v == "1";
            else if (k == "shape" && (v == "0" || v == "1"))
                o.shape = v == "1";
            else if (!applyConfigEntry(o.cfg, k, v, "CLI", err))
                throw std::invalid_argument(err);
        }
    } else
        throw std::invalid_argument("see --help");
    if (runs < 1 || runs > 1000 || (runs > 1 && !save.empty()) || o.cfg.seed + runs - 1 > 2147483647u)
        throw std::invalid_argument("invalid seed range or save");
    std::cout << "map,algo,seed,episodes,max_steps,alpha,gamma,epsilon,minimum,decay,prune,shape,"
                 "wins,deaths,locks,truncated,first,attempts,states,setup_ms,train_ms,verify_ms,"
                 "eval_us,result,steps,pushes,path,loaded\n";
    for (int i = 0; i < runs; ++i, ++o.cfg.seed)
        learnRow(b, o, load, save);
    return 0;
} catch (const std::exception &e) {
    std::cerr << "Error: " << e.what() << '\n';
    return 1;
}
