// Copyright (c) 2026 Wahkah. All rights reserved. See LICENSE.txt.
//
// The menu. A page is a function that describes its rows; it has no state and no side
// effects. The navigator keeps a trail of open pages, sends key presses to the selected
// row, and turns the finished page into shapes for the painter.
#pragma once
#include "ue.h"
#include <functional>
#include <string>
#include <vector>

namespace ui {

struct Colour { int r, g, b, a = 255; };

// Saved in settings.ini
struct Look { float x = 0.03f, y = 0.03f, size = 1; Colour accent{ 0, 130, 150, 247 }; };
extern Look look;

class Sheet;
using Page = std::function<void(Sheet&)>;
using Action = std::function<void()>;

struct Row {
    enum Type { Button, Link, Switch, Value, Heading, Info } type;
    std::string label, value;
    bool on = false;
    Action select;
    std::function<void(int)> adjust;        // -1 or +1
};

// What a page writes its rows to
class Sheet {
public:
    std::string title;
    std::vector<Row> rows;

    void button(const std::string& label, Action run);
    void link(const std::string& label, Page to);
    void confirm(const std::string& label, const std::string& question, Action run);     // asks first
    void toggle(const std::string& label, bool on, std::function<void(bool)> set);
    void number(const std::string& label, double value, double step, double lo, double hi, int decimals, const char* unit, std::function<void(double)> set);
    void number(const std::string& label, double& value, double step, double lo, double hi, int decimals = 0, const char* unit = "");
    void choice(const std::string& label, int& index, const std::vector<std::string>& options);
    void heading(const std::string& text);
    void info(const std::string& label, const std::string& value = "");
};

void start(Page home);
void tick();                                // once per game tick: keys, then the page
void paint(ue::UObject* canvas);            // once per frame
bool visible();
void open(Page page);
void back();
void toast(const std::string& text, bool good = true);
std::string where();                        // for the fault log

// Typing into a search row
struct Entry { bool active = false; std::string text; };
extern Entry entry;

#ifdef MENYOO_TEST
enum Press { PressToggle, PressUp, PressDown, PressLeft, PressRight, PressSelect, PressBack };
void press(Press p);
void home();
void pick(int row);
int cursor();
const Sheet& sheet();
#endif
}
