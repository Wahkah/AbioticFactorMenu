// Copyright (c) 2026 Wahkah. All rights reserved. See LICENSE.txt.
#include "ui.h"
#include <algorithm>
#include <cmath>

namespace ui {
Look look;
Entry entry;

// ---------------------------------------------------------------- writing rows
void Sheet::button(const std::string& label, Action run) { rows.push_back({ Row::Button, label, "", false, std::move(run), nullptr }); }
void Sheet::link(const std::string& label, Page to) { rows.push_back({ Row::Link, label, "", false, [to] { open(to); }, nullptr }); }
void Sheet::confirm(const std::string& label, const std::string& question, Action run) {
    link(label, [question, run](Sheet& s) {
        s.title = "Are You Sure?";
        s.info(question);
        s.button("No, Go Back", back);
        s.button("Yes, Do It", [run] { back(); run(); });
    });
}
void Sheet::toggle(const std::string& label, bool on, std::function<void(bool)> set) { rows.push_back({ Row::Switch, label, "", on, [on, set] { set(!on); }, nullptr }); }
void Sheet::number(const std::string& label, double value, double step, double lo, double hi, int decimals, const char* unit, std::function<void(double)> set) {
    char text[64]; snprintf(text, sizeof text, "%.*f%s", decimals, value, unit);
    rows.push_back({ Row::Value, label, text, false, nullptr, [=](int dir) {
        double next = std::clamp(std::round(value / step + dir) * step, lo, hi);      // stay on round steps
        if (next != value) set(next);
    } });
}
void Sheet::number(const std::string& label, double& value, double step, double lo, double hi, int decimals, const char* unit) {
    double* p = &value;
    number(label, value, step, lo, hi, decimals, unit, [p](double v) { *p = v; });
}
void Sheet::choice(const std::string& label, int& index, const std::vector<std::string>& options) {
    int n = (int)options.size(), *p = &index;
    if (n) index = std::clamp(index, 0, n - 1);
    rows.push_back({ Row::Value, label, n ? options[index] : "-", false, nullptr, [p, n](int dir) { if (n) *p = (*p + dir + n) % n; } });
}
void Sheet::heading(const std::string& text) { rows.push_back({ Row::Heading, text }); }
void Sheet::info(const std::string& label, const std::string& value) { rows.push_back({ Row::Info, label, value }); }

// ---------------------------------------------------------------- keys
namespace {
enum KeyId { KToggle, KUp, KDown, KLeft, KRight, KSelect, KBack, KeyCount };

struct PadKey {
    int code, plain;                        // plain: what Windows sends for it with Num Lock off
    bool down = false, fired = false, repeated = false;
    ULONGLONG pressed = 0, due = 0;

    void poll(bool held, ULONGLONG now) {
        fired = held && !down; repeated = false;
        if (fired) { pressed = now; due = now + 400; }
        else if (held && now >= due) {      // repeat while held, faster the longer it lasts
            ULONGLONG age = now - pressed;
            due = now + (age < 1200 ? 80 : age < 2500 ? 40 : 18);
            repeated = true;
        }
        down = held;
    }
    bool step() const { return fired || repeated; }
};
PadKey keys[KeyCount] = { { VK_MULTIPLY, 0 }, { VK_NUMPAD8, VK_UP }, { VK_NUMPAD2, VK_DOWN }, { VK_NUMPAD4, VK_LEFT }, { VK_NUMPAD6, VK_RIGHT }, { VK_NUMPAD5, VK_CLEAR }, { VK_NUMPAD0, VK_INSERT } };
#ifdef MENYOO_TEST
bool scripted[KeyCount];
#endif

bool isDown(int code) { return code && GetAsyncKeyState(code) < 0; }
bool gameFocused() { DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid); return pid == GetCurrentProcessId(); }

void readKeys() {
    const bool focus = gameFocused(), numLock = GetKeyState(VK_NUMLOCK) & 1;
    const ULONGLONG now = GetTickCount64();
    for (auto& k : keys) k.poll(focus && (isDown(k.code) || (!numLock && isDown(k.plain))), now);
#ifdef MENYOO_TEST
    for (int i = 0; i < KeyCount; i++) if (scripted[i]) { scripted[i] = false; keys[i].fired = true; }
#endif
}

void readTyping() {
    static bool before[256]; static bool wasActive = false;
    const bool first = !wasActive; wasActive = entry.active;
    if (!entry.active) return;
    auto typed = [&](int code) { bool now = isDown(code), hit = now && !before[code] && !first; before[code] = now; return hit; };
    auto add = [&](char c) { if (entry.text.size() < 30) entry.text += c; };
    for (int c = 'A'; c <= 'Z'; c++) if (typed(c)) add((char)tolower(c));
    for (int c = '0'; c <= '9'; c++) if (typed(c)) add((char)c);
    if (typed(VK_SPACE)) add(' ');
    if (typed(VK_BACK) && !entry.text.empty()) entry.text.pop_back();
    const bool enter = typed(VK_RETURN), escape = typed(VK_ESCAPE);
    if (enter || escape) entry.active = wasActive = false;
}

// ---------------------------------------------------------------- the trail of open pages
struct Stop { Page page; int cursor = 0; };
std::vector<Stop> trail;
bool shown = false;
Sheet current;
int lastMove = 1;

// Keeps the cursor on the page and off headings.
void settle(Stop& s) {
    const int n = (int)current.rows.size();
    if (!n) { s.cursor = 0; return; }
    s.cursor = std::clamp(s.cursor, 0, n - 1);
    for (int tries = 0; tries < n && current.rows[s.cursor].type == Row::Heading; tries++) s.cursor = (s.cursor + lastMove + n) % n;
}
void describe() {
    current = Sheet();
    trail.back().page(current);
    settle(trail.back());
}
void move(int by) {
    const int n = (int)current.rows.size(); if (!n) return;
    lastMove = by;
    trail.back().cursor = (trail.back().cursor + by + n) % n;
    settle(trail.back());
}
void handleKeys() {
    if (keys[KBack].fired) { back(); return; }
    if (keys[KUp].step()) move(-1);
    if (keys[KDown].step()) move(+1);
    if (current.rows.empty()) return;
    const Row row = current.rows[trail.back().cursor];      // a copy: running it may change the page
    if (row.adjust) { if (keys[KRight].step()) row.adjust(+1); else if (keys[KLeft].step()) row.adjust(-1); }
    if (row.select && keys[KSelect].fired) row.select();
}

// ---------------------------------------------------------------- laying a page out
// Everything is in units of a 1080-high screen and scaled by the painter.
struct Shape { bool text; float x, y, w, h; Colour c; std::string s; int align = -1; bool bold = false, centred = false; };
std::vector<Shape> frame;                   // what paint() shows
std::string toastText; bool toastGood = true; ULONGLONG toastEnds = 0;

constexpr float Width = 430, RowH = 37.8f, HeadH = 89.6f, Pad = 12;
constexpr int PageRows = 14, Anchor = 7;    // long pages scroll once the cursor reaches this row
const Colour White{ 255, 255, 255 }, Black{ 0, 0, 0 };

struct Layout {
    std::vector<Shape> out;
    void box(float x, float y, float w, float h, Colour c) { out.push_back({ false, x, y, w, h, c }); }
    void text(const std::string& s, float x, float y, float size, Colour c, int align, float maxWidth = 0, bool bold = false) { out.push_back({ true, x, y, maxWidth, size, c, s, align, bold }); }
    void fade(float y, float h) {           // the accent colour, darkening to the right
        const int strips = (int)Width / 10; const Colour a = look.accent;
        for (int i = 0; i < strips; i++) {
            const float dim = 1 - 0.55f * i / (strips - 1), w = Width / strips;
            box(i * w, y, w + 0.5f, h, { (int)(a.r * dim), (int)(a.g * dim), (int)(a.b * dim), a.a });
        }
    }
    void arrow(float x, float y, bool up, bool lit) {
        const int steps = 12; const float h = 8;        // thin slices, so the edges stay smooth when the menu is enlarged
        for (int i = 0; i < steps; i++) {
            const float w = 14.f * (i + 1) / steps, top = y - h / 2 + (up ? i : steps - 1 - i) * h / steps;
            box(x - w / 2, top, w, h / steps, { 255, 255, 255, lit ? 255 : 70 });
        }
    }
    void row(const Row& r, float y, bool selected) {
        const Colour ink = selected ? Black : White;
        switch (r.type) {
        case Row::Heading: text("- " + r.label + " -", Width / 2, y, 17, { 160, 225, 235, 240 }, 0); return;
        case Row::Info: text(r.label, Pad, y, 18, ink, -1); text(r.value, Width - Pad, y, 18, ink, 1); return;
        case Row::Value:
            text(r.label, Pad, y, 20, ink, -1, Width - 36 - r.value.size() * 10.5f);
            text(selected ? "< " + r.value + " >" : r.value, Width - Pad, y, 19, ink, 1); return;
        case Row::Switch:
            text(r.label, Pad, y, 20, ink, -1, Width - 80);
            box(Width - 56, y - 10, 42, 20, r.on ? Colour{ 60, 200, 90, 250 } : Colour{ 225, 80, 80, 250 });
            text(r.on ? "ON" : "OFF", Width - 35, y, 14, White, 0); return;
        case Row::Link: text(">", Width - 14, y, 20, selected ? Colour{ 0, 90, 160 } : Colour{ 93, 182, 229 }, 1); [[fallthrough]];
        default: text(r.label, Pad, y, 20, ink, -1, Width - 50);
        }
    }
    void page(const Sheet& s, int cursor) {
        const int total = (int)s.rows.size(), seen = (std::min)(total, PageRows), first = std::clamp(cursor - Anchor, 0, total - seen);
        const float bodyH = seen * RowH, footY = HeadH + bodyH;
        fade(0, HeadH);
        const size_t len = s.title.size();
        text(s.title, Width / 2, HeadH * 0.52f, len < 15 ? 42.f : len < 19 ? 36.f : len < 23 ? 30.f : 24.f, White, 0, Width - 20, true);
        box(0, HeadH, Width, bodyH, { 10, 10, 10, 205 });
        for (int i = 0; i < seen; i++) {
            const bool selected = first + i == cursor; const float y = HeadH + i * RowH;
            if (selected) box(0, y, Width, RowH, { 255, 255, 255, 225 });
            row(s.rows[first + i], y + RowH / 2, selected);
        }
        fade(footY, RowH - 0.5f);
        box(0, footY, Width, 1.2f, White);
        text("4/6/8/2   5 select   0 back", Pad, footY + RowH / 2, 13, { 255, 255, 255, 170 }, -1);
        if (total > seen) {                 // more rows above / below: the arrow that leads somewhere is lit
            arrow(Width / 2 - 11, footY + RowH / 2, true, first > 0);
            arrow(Width / 2 + 11, footY + RowH / 2, false, first + seen < total);
        }
        text(std::to_string(total ? cursor + 1 : 0) + " / " + std::to_string(total), Width - Pad, footY + RowH / 2, 17, White, 1);
    }
    void message() {                        // centred near the bottom of the screen
        const float y = 864, w = toastText.size() * 10.5f + 50;
        box(-w / 2, y, w, 44, { 10, 10, 10, 215 }); out.back().centred = true;
        text(toastText, 0, y + 22, 20, toastGood ? Colour{ 130, 255, 170 } : Colour{ 255, 130, 120 }, 0); out.back().centred = true;
    }
};

// ---------------------------------------------------------------- drawing through the game's canvas
class Painter {
    ue::UObject *canvas, *blank = nullptr, *font = nullptr; ue::Ref face;
    float screenW, screenH;
    static float pointsPerUnit; static double normalSize; static ue::FName normalFace;      // read once, before anything changes them

    static ue::Color linear(Colour c) {
        auto f = [](int v) { return powf(std::clamp(v, 0, 255) / 255.f, 2.2f); };
        return { f(c.r), f(c.g), f(c.b), c.a / 255.f };
    }
    ue::Vec2 measure(const std::string& s) {
        ue::Call c(canvas, "K2_TextSize"); c.ob("RenderFont", font).s("RenderText", s).r("Scale", ue::Vec2{ 1, 1 }); c.run();
        return c.p.get<ue::Vec2>("ReturnValue");
    }
public:
    bool ready = false;
    explicit Painter(ue::UObject* c) : canvas(c) {
        screenW = *(float*)((uint8_t*)c + 0x30); screenH = *(float*)((uint8_t*)c + 0x34);      // UCanvas::ClipX, ClipY
        if (screenW < 100 || screenH < 100) return;
        blank = ue::Load("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture");
        font = ue::Load("/Engine/EngineFonts/Roboto.Roboto"); if (!blank || !font) return;
        face = ue::Ref(font);
        if (pointsPerUnit <= 0) {
            normalSize = face.num("LegacyFontSize"); normalFace = face.name("LegacyFontName");
            const double h = measure("Ag").y; if (h <= 0 || normalSize <= 0) return;
            pointsPerUnit = (float)(1.25 * normalSize / h); Log("canvas %.0fx%.0f, font size %.0f, height %.1f", screenW, screenH, normalSize, h);
        }
        ready = true;
    }
    ~Painter() { if (ready) { face.set("LegacyFontSize", normalSize); face.setName("LegacyFontName", normalFace); } }

    void draw(const Shape& s) {
        const float base = screenH / 1080, k = s.centred ? base : base * look.size;
        const float x = (s.centred ? screenW / 2 : look.x * screenW) + s.x * k, y = (s.centred ? 0 : look.y * screenH) + s.y * k;
        if (!s.text) {
            ue::Call c(canvas, "K2_DrawTexture");
            c.ob("RenderTexture", blank).r("ScreenPosition", ue::Vec2{ x, y }).r("ScreenSize", ue::Vec2{ s.w * k, s.h * k }).r("CoordinatePosition", ue::Vec2{ 0, 0 })
             .r("CoordinateSize", ue::Vec2{ 1, 1 }).r("RenderColor", linear(s.c)).n("BlendMode", 2).n("Rotation", 0).r("PivotPoint", ue::Vec2{ 0.5, 0.5 });
            c.run(); return;
        }
        if (s.s.empty()) return;
        // Rasterise letters at the size they are shown at and place them on whole pixels: stretched text is blurry.
        face.set("LegacyFontSize", (std::max)(6.f, roundf(s.h * k * pointsPerUnit)));
        face.setName("LegacyFontName", s.bold ? ue::Name("Bold") : normalFace);
        std::string t = s.s; ue::Vec2 size = measure(t);
        for (std::string cut = t; s.w > 0 && size.x > s.w * k && cut.size() > 3;) {
            while (cut.size() > 1 && (cut.back() & 0xC0) == 0x80) cut.pop_back();              // never split a UTF-8 letter
            cut.pop_back(); t = cut + ".."; size = measure(t);
        }
        const double left = x - (s.align < 0 ? 0 : s.align == 0 ? size.x / 2 : size.x);
        ue::Call c(canvas, "K2_DrawText");
        c.ob("RenderFont", font).s("RenderText", t).r("ScreenPosition", ue::Vec2{ round(left), round(y - size.y / 2) }).r("Scale", ue::Vec2{ 1, 1 }).r("RenderColor", linear(s.c))
         .n("Kerning", 0).r("ShadowColor", ue::Color{ 0, 0, 0, 0 }).r("ShadowOffset", ue::Vec2{ 0, 0 }).n("bCentreX", 0).n("bCentreY", 0).n("bOutlined", 0).r("OutlineColor", ue::Color{ 0, 0, 0, 0 });
        c.run();
    }
};
float Painter::pointsPerUnit = 0; double Painter::normalSize = 0; ue::FName Painter::normalFace;
}

// ---------------------------------------------------------------- outside view
void start(Page page) { trail.clear(); trail.push_back({ std::move(page) }); }
bool visible() { return shown; }
void open(Page page) { trail.push_back({ std::move(page) }); lastMove = 1; }        // a new page starts at the top
void back() {                                                                       // the page below still has its cursor
    entry.active = false;
    if (trail.size() > 1) trail.pop_back(); else shown = false;
}
void toast(const std::string& text, bool good) { toastText = text; toastGood = good; toastEnds = GetTickCount64() + 3500; Log("> %s", text.c_str()); }
std::string where() { return (shown ? current.title : "closed") + " row " + std::to_string(trail.empty() ? 0 : trail.back().cursor + 1); }

void tick() {
    if (trail.empty()) return;
    readKeys(); readTyping();
    if (keys[KToggle].fired) { shown = !shown; entry.active = false; }              // hiding keeps the trail as it is
    if (shown) { describe(); handleKeys(); }
    Layout l;
    if (shown) { describe(); l.page(current, trail.back().cursor); }                // again, so a change shows at once
    if (GetTickCount64() < toastEnds) l.message();
    frame = std::move(l.out);
}
void paint(ue::UObject* canvas) {
    if (frame.empty() || !canvas) return;
    Painter p(canvas);
    if (p.ready) for (auto& s : frame) p.draw(s);
}

#ifdef MENYOO_TEST
void press(Press p) { scripted[p] = true; }
void home() { shown = true; while (trail.size() > 1) trail.pop_back(); trail[0].cursor = 0; lastMove = 1; }
void pick(int row) { trail.back().cursor = row; }
int cursor() { return trail.back().cursor; }
const Sheet& sheet() { return current; }
#endif
}
