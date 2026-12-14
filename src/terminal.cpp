#include "terminal.h"
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <windows.h>
#include <conio.h>

namespace ui {
namespace {
HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
const char *styles[] = {
    "37",       "90",    "97;1",   "96;1",   "93;1",   "91;1", "92;1", "95;1", "48;5;60;38;5;146",
    "30;106;1", "97;41", "30;103", "30;102", "30;106", "97;45"};
void write(const std::string &s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &w[0], n);
    DWORD done;
    WriteConsoleW(output, w.data(), DWORD(n), &done, nullptr);
}
int columns(const std::string &s) {
    int width = 0;
    for (unsigned char ch : s) {
        if (ch < 128)
            ++width;
        else if (ch >= 192)
            width += 2; // 界面只混排 ASCII 与全宽中文
    }
    return width;
}
} // namespace

Terminal::Terminal() {
    if (!GetConsoleMode(output, &mode) || !SetConsoleMode(output, mode | 0x0004 | ENABLE_PROCESSED_OUTPUT))
        throw std::runtime_error("Use Windows 10/11 console or Windows Terminal");
    write("\033[?1049h\033[?25l\033[2J\033[H");
}
Terminal::~Terminal() {
    write("\033[0m\033[?25h\033[?1049l");
    SetConsoleMode(output, mode);
}

Frame::Frame(const std::string &title, const std::string &section) : lines(23), ends(23) {
    put(2, 0, " Q / BOX ", Focus);
    put(13, 0, title, Snow);
    put(77 - columns(section), 0, section, Aqua);
    rule(1);
    rule(20);
}
void Frame::rule(int y) {
    put(2, y, std::string(75, '-'), Muted);
}

// 同一行按从左到右的顺序绘制。一次提交整帧，不清屏、不滚动。
void Frame::put(int x, int y, const std::string &s, Color color) {
    int end = x + columns(s);
    if (y < 0 || y >= int(lines.size()) || x < ends[y] || end > 79)
        throw std::logic_error("layout overflow: " + s);
    lines[y] += std::string(x - ends[y], ' ') + "\033[0;" + styles[color] + "m" + s + "\033[0m";
    ends[y] = end;
}
void Frame::show() const {
    CONSOLE_SCREEN_BUFFER_INFO info = {};
    if (GetConsoleScreenBufferInfo(output, &info) && (info.srWindow.Right - info.srWindow.Left + 1 < 80 ||
                                                      info.srWindow.Bottom - info.srWindow.Top + 1 < 23)) {
        write("\033[H\033[J请放大终端至 80 列、23 行以上，再按任意键。\r\nResize to 80 x 23 or larger.");
        return;
    }
    int margin = std::max(0, (info.srWindow.Right - info.srWindow.Left + 1 - 80) / 2);
    std::string buffer;
    for (size_t i = 0; i < lines.size(); ++i)
        buffer += "\033[" + std::to_string(i + 1) + ";1H" + std::string(margin, ' ') + lines[i] + "\033[K";
    write(buffer);
}

// 沿用 input.cpp 的即时按键，扩展键与大写 H/P/K/M 分开编码。
int key(int waitMs) {
    DWORD start = GetTickCount();
    while (waitMs >= 0 && !_kbhit()) {
        if (GetTickCount() - start >= static_cast<DWORD>(waitMs))
            return -1;
        Sleep(8);
    }
    int c = _getch();
    if (!c || c == 0xe0) {
        switch (_getch()) {
        case 72:
            return Up;
        case 80:
            return Down;
        case 75:
            return Left;
        case 77:
            return Right;
        default:
            return 0;
        }
    }
    if (c == 27)
        return 'q';
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

std::string num(double x, int precision) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(precision) << x;
    return out.str();
}
std::string bar(double fraction, int length) {
    int n = std::max(0, std::min(length, int(fraction * length + 0.5)));
    return std::string(n, '#') + std::string(length - n, '-');
}
} // namespace ui
