// 沿用 extarchive 的版本号、地图绑定、稀疏行和临时文件提交方式。
#include "learning.h"
#include <fstream>
#include <iomanip>
#include <cmath>
#include <sstream>
#include <stdexcept>
#include <windows.h>

namespace {
uint64_t checksum(const std::string &data) {
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : data)
        hash = (hash ^ c) * 1099511628211ULL;
    return hash;
}

uint64_t fingerprint(const Board &b) {
    std::ostringstream out;
    out << b.id << '/' << b.width << '/' << b.tile;
    for (int v : b.start[0])
        out << '/' << v;
    return checksum(out.str());
}

void require(bool ok) {
    if (!ok)
        throw std::runtime_error("Policy invalid or incompatible");
}
} // namespace

void Policy::save(const std::string &file, bool replace) const {
    require(!rows.empty());
    const Config &c = opt.cfg;
    std::ostringstream out;
    out << std::setprecision(17) << "QSB1 " << fingerprint(board) << " " << rows.size() << '\n'
        << c.seed << ' ' << c.train_episodes << ' ' << c.max_steps << ' ' << c.alpha << ' ' << c.gamma
        << ' ' << c.epsilon << ' ' << c.epsilon_min << ' ' << c.epsilon_decay << ' ' << opt.prune << ' '
        << opt.shape << ' ' << (opt.algo == ExtAlgo::Sarsa) << '\n';
    for (const Row &row : rows) {
        for (auto x : row.key)
            out << x << ' ';
        for (double q : row.q)
            out << q << ' ';
        out << '\n';
    }
    std::string data = out.str();
    data += std::to_string(checksum(data)) + "\n";
    std::string tmp = file + "." + std::to_string(GetCurrentProcessId()) + ".tmp";
    HANDLE h = CreateFileA(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        throw std::runtime_error("Cannot create policy file");
    DWORD written = 0;
    bool ok = WriteFile(h, data.data(), DWORD(data.size()), &written, nullptr) && written == data.size();
    if (!CloseHandle(h) || !ok ||
        !MoveFileExA(tmp.c_str(), file.c_str(), replace ? MOVEFILE_REPLACE_EXISTING : 0)) {
        DeleteFileA(tmp.c_str());
        throw std::runtime_error("Cannot save policy (exists or read-only)");
    }
}

Policy Policy::load(const Board &b, const std::string &file) {
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in)
        throw std::runtime_error("No policy file");
    auto bytes = in.tellg();
    require(bytes > 2 && bytes <= 160000000);
    std::string data(size_t(bytes), ' ');
    in.seekg(0);
    require(bool(in.read(&data[0], bytes)) && data.back() == '\n');
    auto cut = data.rfind('\n', data.size() - 2);
    require(cut != std::string::npos);
    std::string stamp = data.substr(cut + 1);
    data.resize(cut + 1);
    require(stamp == std::to_string(checksum(data)) + "\n");
    std::istringstream text(data);
    Options o;
    Config &c = o.cfg;
    std::string version;
    uint64_t hash;
    int count;
    bool sarsa;
    require(bool(text >> version >> hash >> count) && version == "QSB1" && hash == fingerprint(b) &&
            count > 0 && count <= 1000000);
    require(bool(text >> c.seed >> c.train_episodes >> c.max_steps >> c.alpha >> c.gamma >> c.epsilon >>
                 c.epsilon_min >> c.epsilon_decay >> o.prune >> o.shape >> sarsa));
    o.algo = sarsa ? ExtAlgo::Sarsa : ExtAlgo::QLearning;
    Policy model(b, o);
    for (int i = 0; i < count; ++i) {
        State s;
        for (auto &v : s)
            require(bool(text >> v));
        for (int j = 0; j < int(s.size()); ++j) {
            if (j > b.count[0])
                require(!s[j]);
            else {
                require(s[j] < b.tile.size() && b.tile[s[j]] != '#');
                if (j)
                    require(s[j] != s[0] && (j == 1 || s[j] > s[j - 1]));
            }
        }
        require((i || s == b.start[0]) && model.id(s) == i);
        for (double &v : model.rows[i].q)
            require(bool(text >> v) && std::isfinite(v));
    }
    text >> std::ws;
    require(text.eof());
    return model;
}
