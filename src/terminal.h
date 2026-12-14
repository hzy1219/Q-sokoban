#pragma once
#include <string>
#include <vector>

namespace ui {
enum Color { Base, Muted, Snow, Aqua, Gold, Rose, Mint, Violet, Wall, Focus, Danger, Box, Goal, Player, Portal };
enum Key { Up = 256, Down, Left, Right };

class Frame {
    std::vector<std::string> lines;
    std::vector<int> ends;
public:
    Frame(const std::string &title, const std::string &section);
    void put(int x, int y, const std::string &text, Color color = Base);
    void rule(int y);
    void show() const;
};
class Terminal {
    unsigned long mode = 0;
public:
    Terminal();
    ~Terminal();
};
int key(int waitMs = -1);
std::string num(double x, int precision = 1);
std::string bar(double fraction, int length);
int runUI();
}
