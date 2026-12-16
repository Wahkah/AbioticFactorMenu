/*
* Copyright (C) 2019  MAFINS
* Modified 2026 for Abiotic Factor.
*
* This program is free software: you can redistribute it and/or modify it under the
* terms of the GNU General Public License as published by the Free Software Foundation,
* either version 3 of the License, or (at your option) any later version.
*/
#pragma once
#include "ue.h"
#include <functional>
#include <string>
#include <vector>

#define MENU_SCROLLOP 8
#define MENU_BETOP 6
#define MENU_MAXOP 14

struct RGBA { int R, G, B, A; };

namespace SUB {
enum : int {
    CLOSED, MAINMENU,
    PLAYEROPS, SURVIVAL, MOVEMENT, MONEY, WEAPONOPS, ITEMS, ITEMS_INCAT, ITEMS_SEARCH, CRAFTING, SKILLS, SKILL_IN,
    TELEPORT, TP_PLACES, TP_SAVED, TP_SAVED_IN, PLAYERS, PLAYER_IN, SPAWNER, SPAWNER_INCAT,
    WORLD, WEATHER, TIMEOPS, ENTITY, SETTINGS, COLOURS, ABOUT, CONFIRM
};
}

namespace MenuPressTimer {
enum class Button { None, Up, Down, Left, Right, Back, Accept, Open };
void Update();
bool IsButtonTapped(Button b);
bool IsButtonHeldOrTapped(Button b);
}

struct DrawCmd { enum { Rect, Text } kind; float x, y, w, h; RGBA c; std::string text; int align; bool outline; };

class Menu final {
public:
    static int currentsub, LOOCsub, currentop, totalop, printingop, SetSub_delayed;
    static int currentsub_ar_index, currentsub_ar[100], currentop_ar[100];
    static std::vector<DrawCmd> back, front;
    static bool typing; static std::string typed;

    static bool IsOpen() { return currentsub != SUB::CLOSED; }
    static void Tick();                 // input and menu logic, once per game tick
    static void Draw(ue::UObject* canvas);
    static void SetSub_new(int sub);
    static void SetSub_previous();
    static void SetSub_closed();
    static void Up(); static void Down();
    static void Notify(const std::string& text, bool good = true);
    static void BeginTyping(const std::string& initial = "");
    static void Confirm(const std::string& what, std::function<void()> yes);
};

extern RGBA titlebox, BG, titletext, optiontext, selectedtext, optioncount, selectionhi;
extern float menuPosX, menuPosY, menuScale;
extern std::function<void()> g_confirmAction; extern std::string g_confirmText;

void submenu_switch();
void AddTitle(const std::string& text);
bool AddOption(const std::string& text, int submenu = -1, bool arrow = false);   // true when pressed
bool AddToggle(const std::string& text, bool& value);                            // true when changed
void AddBreak(const std::string& text);
void AddInfo(const std::string& label, const std::string& value);
bool AddNumber(const std::string& text, double& v, double step, double lo, double hi, int decimals, const char* unit = "");   // true when changed
bool AddTexter(const std::string& text, int& index, const std::vector<std::string>& choices, bool* pressed = nullptr);  // true when changed
