/*
* Copyright (C) 2019  MAFINS
* Modified 2026 for Abiotic Factor.
*
* This program is free software: you can redistribute it and/or modify it under the
* terms of the GNU General Public License as published by the Free Software Foundation,
* either version 3 of the License, or (at your option) any later version.
*/
#include "menu.h"
#include <algorithm>
#include <cmath>

RGBA titlebox{ 0, 130, 150, 247 }, BG{ 10, 10, 10, 205 }, titletext{ 255, 255, 255, 255 }, optiontext{ 255, 255, 255, 255 },
     selectedtext{ 0, 0, 0, 255 }, optioncount{ 255, 255, 255, 255 }, selectionhi{ 255, 255, 255, 225 };
float menuPosX = 0.03f, menuPosY = 0.03f, menuScale = 1.0f;
std::function<void()> g_confirmAction; std::string g_confirmText;

int Menu::currentsub = SUB::CLOSED, Menu::LOOCsub = SUB::MAINMENU, Menu::currentop = 1, Menu::totalop = 0, Menu::printingop = 0, Menu::SetSub_delayed = -1;
int Menu::currentsub_ar_index = 0, Menu::currentsub_ar[100] = {}, Menu::currentop_ar[100] = {};
std::vector<DrawCmd> Menu::back, Menu::front;
bool Menu::typing = false; std::string Menu::typed;

// Layout, in pixels of a 1080-high screen
static const float W = 430, ROW = 37.8f, TITLE = 89.6f;
static std::string toast; static ULONGLONG toastUntil; static bool toastGood;

//--------------------------------MenuPressTimer-------------------------------------------------
namespace MenuPressTimer {
static bool down[8], tapped[8], repeat[8]; static ULONGLONG since[8], last[8];
static bool Focused() { DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid); return pid == GetCurrentProcessId(); }
static bool Key(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }
#ifdef MENYOO_TEST
bool inject[8];
#endif
void Update() {
    bool f = Focused(), numlock = (GetKeyState(VK_NUMLOCK) & 1) != 0;
    // With Num Lock off Windows reports the numpad as arrows / Clear / Insert.
    auto pad = [&](int vk, int off) { return f && (Key(vk) || (!numlock && Key(off))); };
    bool now[8] = { false, pad(VK_NUMPAD8, VK_UP), pad(VK_NUMPAD2, VK_DOWN), pad(VK_NUMPAD4, VK_LEFT), pad(VK_NUMPAD6, VK_RIGHT),
        pad(VK_NUMPAD0, VK_INSERT), pad(VK_NUMPAD5, VK_CLEAR), f && Key(VK_MULTIPLY) };
    ULONGLONG t = GetTickCount64();
#ifdef MENYOO_TEST
    for (int i = 1; i < 8; i++) { if (inject[i]) { now[i] = true; down[i] = false; inject[i] = false; } }
#endif
    for (int i = 1; i < 8; i++) {
        tapped[i] = now[i] && !down[i]; repeat[i] = false;
        if (tapped[i]) since[i] = last[i] = t;
        else if (now[i] && t - since[i] > 400) {
            ULONGLONG gap = t - since[i] > 2500 ? 18 : t - since[i] > 1200 ? 40 : 80;     // hold to speed up
            if (t - last[i] >= gap) { repeat[i] = true; last[i] = t; }
        }
        down[i] = now[i];
    }
}
bool IsButtonTapped(Button b) { return tapped[(int)b]; }
bool IsButtonHeldOrTapped(Button b) { return tapped[(int)b] || repeat[(int)b]; }
}
using MenuPressTimer::Button; using MenuPressTimer::IsButtonTapped; using MenuPressTimer::IsButtonHeldOrTapped;

//--------------------------------Drawing--------------------------------------------------------
static void Rect(float x, float y, float w, float h, RGBA c) { Menu::back.push_back({ DrawCmd::Rect, x, y, w, h, c, "", 0, false }); }
static void Text(const std::string& s, float x, float y, float size, RGBA c, int align, bool outline = false, float maxw = 0) {
    Menu::back.push_back({ DrawCmd::Text, x, y, maxw, size, c, s, align, outline });
}
static void Gradient(float x, float y, float w, float h, RGBA c) {
    const int n = 43;
    for (int i = 0; i < n; i++) { float k = 1.0f - 0.55f * i / (n - 1); Rect(x + w * i / n, y, w / n + 0.5f, h, { (int)(c.R * k), (int)(c.G * k), (int)(c.B * k), c.A }); }
}
static void background() {
    float rows = (float)(std::min)(Menu::totalop, MENU_MAXOP);
    Rect(0, TITLE, W, rows * ROW, BG);
    Gradient(0, TITLE + rows * ROW, W, ROW - 0.5f, titlebox);
    Rect(0, TITLE + rows * ROW, W, 1.2f, { 255, 255, 255, 255 });
    if (Menu::totalop > MENU_MAXOP) Text("^ v", W / 2, TITLE + (rows + 0.5f) * ROW, 17, optioncount, 1);
    Text(std::to_string(Menu::totalop ? Menu::currentop : 0) + " / " + std::to_string(Menu::totalop), W - 12, TITLE + (rows + 0.5f) * ROW, 17, optioncount, 2);
    Text("4/6/8/2   5 select   0 back", 12, TITLE + (rows + 0.5f) * ROW, 13, { 255, 255, 255, 170 }, 0);
}
static void optionhi() {
    if (Menu::totalop < 1) return;
    float y = (float)Menu::currentop;
    if (Menu::currentop > MENU_SCROLLOP && Menu::totalop > MENU_MAXOP) {
        y = MENU_SCROLLOP;
        if (Menu::currentop > Menu::totalop - MENU_BETOP) y = (float)(MENU_SCROLLOP + Menu::currentop - Menu::totalop + MENU_BETOP);
    }
    Rect(0, TITLE + (y - 1) * ROW, W, ROW, selectionhi);
}

//--------------------------------Navigation-----------------------------------------------------
static int breakscroll = 1;             // direction of the last move, so breaks are stepped over
void Menu::Up() { breakscroll = -1; currentop = currentop <= 1 ? totalop : currentop - 1; }
void Menu::Down() { breakscroll = 1; currentop = currentop >= totalop ? 1 : currentop + 1; }
void Menu::SetSub_previous() {
    if (currentsub_ar_index <= 0) { SetSub_closed(); return; }
    currentsub = currentsub_ar[currentsub_ar_index]; currentop = currentop_ar[currentsub_ar_index];
    currentsub_ar_index--; printingop = 0; totalop = 0;
}
void Menu::SetSub_new(int sub) {
    if (currentsub_ar_index >= 98) return;
    currentsub_ar_index++;
    currentsub_ar[currentsub_ar_index] = currentsub; currentop_ar[currentsub_ar_index] = currentop;
    currentsub = sub; currentop = 1; printingop = 0; totalop = 0;
}
void Menu::SetSub_closed() { LOOCsub = currentsub; currentsub = SUB::CLOSED; typing = false; }
void Menu::Notify(const std::string& t, bool good) { toast = t; toastGood = good; toastUntil = GetTickCount64() + 3500; Log("> %s", t.c_str()); }
void Menu::BeginTyping(const std::string& s) { typing = true; typed = s; }
void Menu::Confirm(const std::string& what, std::function<void()> yes) { g_confirmText = what; g_confirmAction = yes; SetSub_delayed = SUB::CONFIRM; }

static void TypingTick() {
    static bool was[256]; static bool fresh = true;
    if (!Menu::typing) { fresh = true; return; }
    auto edge = [&](int vk) { bool n = (GetAsyncKeyState(vk) & 0x8000) != 0, e = n && !was[vk] && !fresh; was[vk] = n; return e; };
    for (int vk = 'A'; vk <= 'Z'; vk++) if (edge(vk) && Menu::typed.size() < 30) Menu::typed += (char)(vk + 32);
    for (int vk = '0'; vk <= '9'; vk++) if (edge(vk) && Menu::typed.size() < 30) Menu::typed += (char)vk;
    if (edge(VK_SPACE) && Menu::typed.size() < 30) Menu::typed += ' ';
    if (edge(VK_BACK) && !Menu::typed.empty()) Menu::typed.pop_back();
    if (edge(VK_RETURN) || edge(VK_ESCAPE)) Menu::typing = false;
    fresh = false;
}

void Menu::Tick() {
    MenuPressTimer::Update();
    back.clear();
    if (IsButtonTapped(Button::Open)) {
        if (IsOpen()) SetSub_closed();              // hides the menu; the submenu, option and way back are all kept
        else { currentsub = LOOCsub; totalop = 0; }
    } else if (IsOpen()) {
        TypingTick();
        background(); optionhi();
        printingop = 0;
        submenu_switch();
        bool resized = totalop != printingop;
        totalop = printingop;
        if (currentop > totalop) currentop = (std::max)(1, totalop);
        if (currentop < 1) currentop = 1;
        if (resized) back.clear();          // the row count changed; the next tick draws it right
        if (SetSub_delayed != -1) { int s = SetSub_delayed; SetSub_delayed = -1; SetSub_new(s); }
        else if (IsButtonTapped(Button::Back)) { typing = false; SetSub_previous(); }
        else if (totalop > 0) {
            if (IsButtonHeldOrTapped(Button::Up)) Up();
            if (IsButtonHeldOrTapped(Button::Down)) Down();
        }
        if (resized && IsOpen()) return;    // keep showing the last complete frame
    }
    if (GetTickCount64() < toastUntil) {
        float y = 1080 * 0.80f;
        back.push_back({ DrawCmd::Rect, -1, y, (float)toast.size() * 10.5f + 50, 44, { 10, 10, 10, 215 }, "toast", 0, false });
        back.push_back({ DrawCmd::Text, -1, y + 22, 0, 20, toastGood ? RGBA{ 130, 255, 170, 255 } : RGBA{ 255, 130, 120, 255 }, toast, 1, false });
    }
    front.swap(back);
}

void Menu::Draw(ue::UObject* canvas) {
    using namespace ue;
    if (front.empty() || !canvas) return;
    Ref cv(canvas);
    float sx = *(float*)((uint8_t*)canvas + 0x30), sy = *(float*)((uint8_t*)canvas + 0x34);       // ClipX, ClipY
    if (sx < 100 || sy < 100) return;
    static UObject *white, *font; static float fontH, baseSize; static FName baseFace;
    if (!Valid(white)) white = Load("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture");
    if (!Valid(font)) { font = Load("/Engine/EngineFonts/Roboto.Roboto"); fontH = 0; }
    if (!white || !font) return;
    auto measure = [&](const std::string& s) {
        Call c(canvas, "K2_TextSize"); c.ob("RenderFont", font).s("RenderText", s).r("Scale", Vec2{ 1, 1 }); c.run(); return c.p.get<Vec2>("ReturnValue");
    };
    // Letters are rasterised at the exact size they are shown at (stretching a small
    // font is what makes canvas text blurry), then placed on whole pixels.
    Ref face(font);
    if (fontH <= 0) {
        baseSize = (float)face.num("LegacyFontSize"); baseFace = face.name("LegacyFontName"); fontH = (float)measure("Ag").y;
        Log("canvas %.0fx%.0f, font size %.0f, height %.1f", sx, sy, baseSize, fontH); if (fontH <= 0 || baseSize <= 0) { fontH = 0; return; }
    }
    float k = sy / 1080.0f, ms = k * menuScale, ox = menuPosX * sx, oy = menuPosY * sy;
    auto col = [](RGBA c) { auto l = [](int v) { return powf((std::min)((std::max)(v, 0), 255) / 255.0f, 2.2f); }; return Color{ l(c.R), l(c.G), l(c.B), c.A / 255.0f }; };
    for (auto& d : front) {
        bool isToast = d.x == -1; float s = isToast ? k : ms;
        if (d.kind == DrawCmd::Rect) {
            float x = isToast ? (sx - d.w * s) / 2 : ox + d.x * s, y = isToast ? d.y * s : oy + d.y * s;
            Call c(canvas, "K2_DrawTexture");
            c.ob("RenderTexture", white).r("ScreenPosition", Vec2{ x, y }).r("ScreenSize", Vec2{ d.w * s, d.h * s }).r("CoordinatePosition", Vec2{ 0, 0 })
             .r("CoordinateSize", Vec2{ 1, 1 }).r("RenderColor", col(d.c)).n("BlendMode", 2).n("Rotation", 0).r("PivotPoint", Vec2{ 0.5, 0.5 });
            c.run();
        } else {
            face.set("LegacyFontSize", (std::max)(6.0f, roundf(d.h * s * 1.25f / (fontH / baseSize))));
            face.setName("LegacyFontName", d.outline ? Name("Bold") : baseFace);
            std::string t = d.text; Vec2 sz = measure(t);
            if (d.w > 0 && sz.x > d.w * s) {        // shorten text that would run over its value
                while (t.size() > 4 && sz.x > d.w * s) { t.pop_back(); while (!t.empty() && (t.back() & 0xC0) == 0x80) t.pop_back(); sz = measure(t + ".."); }
                t += "..";
            }
            float x = isToast ? sx / 2 : ox + d.x * s, y = (isToast ? d.y * s : oy + d.y * s) - (float)sz.y / 2;
            if (d.align == 1) x -= (float)sz.x / 2; else if (d.align == 2) x -= (float)sz.x;
            Call c(canvas, "K2_DrawText");
            c.ob("RenderFont", font).s("RenderText", t).r("ScreenPosition", Vec2{ round(x), round(y) }).r("Scale", Vec2{ 1, 1 }).r("RenderColor", col(d.c)).n("Kerning", 0)
             .r("ShadowColor", Color{ 0, 0, 0, 0 }).r("ShadowOffset", Vec2{ 0, 0 }).n("bCentreX", 0).n("bCentreY", 0).n("bOutlined", 0).r("OutlineColor", Color{ 0, 0, 0, 0.8f });
            c.run();
        }
    }
    face.set("LegacyFontSize", baseSize); face.setName("LegacyFontName", baseFace);
}

//--------------------------------Options--------------------------------------------------------
static float OptionY; static bool sel;

void AddTitle(const std::string& text) {
    Gradient(0, 0, W, TITLE, titlebox);
    size_t l = text.size();
    Text(text, W / 2, TITLE * 0.52f, l < 15 ? 42.0f : l < 19 ? 36.0f : l < 23 ? 30.0f : 24.0f, titletext, 1, true, W - 20);
}
#ifdef MENYOO_TEST
std::vector<std::string> g_labels;
#endif
static bool Row(const std::string& label) {             // false when the row is off screen
    Menu::printingop++;
#ifdef MENYOO_TEST
    if (Menu::printingop == 1) g_labels.clear();
    g_labels.push_back(label);
#else
    (void)label;
#endif
    int y = 0;
    if ((Menu::currentop <= MENU_SCROLLOP && Menu::printingop <= MENU_MAXOP) || Menu::totalop <= MENU_MAXOP) y = Menu::printingop;
    else if (Menu::currentop > MENU_SCROLLOP) {
        if (Menu::currentop > Menu::totalop - MENU_BETOP) y = MENU_SCROLLOP + MENU_BETOP - (Menu::totalop - Menu::printingop);
        else y = MENU_SCROLLOP + (Menu::printingop - Menu::currentop);
    }
    sel = Menu::printingop == Menu::currentop;
    if (y > MENU_MAXOP || y <= 0) return false;
    OptionY = TITLE + (y - 0.5f) * ROW;
    return true;
}
static bool Pressed() { return sel && Menu::totalop > 0 && IsButtonTapped(Button::Accept); }
static int Dir() { return !sel || Menu::totalop < 1 ? 0 : IsButtonHeldOrTapped(Button::Right) ? 1 : IsButtonHeldOrTapped(Button::Left) ? -1 : 0; }

bool AddOption(const std::string& text, int submenu, bool arrow) {
    if (!Row(text)) return false;
    Text(text, 12, OptionY, 20, sel ? selectedtext : optiontext, 0, false, W - 50);
    if (submenu != -1 || arrow) Text(">", W - 14, OptionY, 20, sel ? RGBA{ 0, 90, 160, 255 } : RGBA{ 93, 182, 229, 255 }, 2);
    bool p = Pressed();
    if (p && submenu != -1) Menu::SetSub_delayed = submenu;
    return p;
}
bool AddToggle(const std::string& text, bool& v) {
    if (!Row(text)) return false;
    Text(text, 12, OptionY, 20, sel ? selectedtext : optiontext, 0, false, W - 80);
    RGBA c = v ? RGBA{ 60, 200, 90, 250 } : RGBA{ 225, 80, 80, 250 };
    Rect(W - 56, OptionY - 10, 42, 20, c);
    Text(v ? "ON" : "OFF", W - 35, OptionY, 14, { 255, 255, 255, 255 }, 1);
    if (Pressed()) { v = !v; return true; }
    return false;
}
void AddBreak(const std::string& text) {
    if (!Row(text)) return;
    Text("- " + text + " -", W / 2, OptionY, 17, sel ? selectedtext : RGBA{ 160, 225, 235, 240 }, 1);
    if (sel && Menu::totalop > 1) {             // breaks are skipped while scrolling
        if (breakscroll < 0) Menu::Up(); else Menu::Down();
    }
}
void AddInfo(const std::string& a, const std::string& b) {
    if (!Row(a)) return;
    Text(a, 12, OptionY, 18, sel ? selectedtext : optiontext, 0);
    Text(b, W - 12, OptionY, 18, sel ? selectedtext : optiontext, 2);
}
static void Value(const std::string& text, const std::string& val) {
    Text(text, 12, OptionY, 20, sel ? selectedtext : optiontext, 0, false, W - 36 - (float)val.size() * 10.5f);
    Text(sel ? "< " + val + " >" : val, W - 12, OptionY, 19, sel ? selectedtext : optiontext, 2);
}
bool AddNumber(const std::string& text, double& v, double step, double lo, double hi, int dec, const char* unit) {
    if (!Row(text)) return false;
    char b[64]; snprintf(b, sizeof b, "%.*f%s", dec, v, unit);
    Value(text, b);
    if (int d = Dir()) {
        double n = std::round((v + d * step) / step) * step; n = (std::max)(lo, (std::min)(hi, n));
        if (n != v) { v = n; return true; }
    }
    return false;
}
bool AddTexter(const std::string& text, int& i, const std::vector<std::string>& c, bool* pressed) {
    if (!Row(text)) return false;
    int n = (int)c.size(); if (i >= n) i = n - 1; if (i < 0) i = 0;
    Value(text, n ? c[i] : "-");
    if (pressed) *pressed = Pressed();
    if (int d = Dir()) if (n > 1) { i = (i + d + n) % n; return true; }
    return false;
}
