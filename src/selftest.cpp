// Test builds only (build.bat test): runs commands from AbioticMenyoo\test.txt so the
// menu can be driven by a script. Not compiled into the normal DLL.
#ifdef MENYOO_TEST
#include "menu.h"
#include "features.h"
#include <deque>
#include <fstream>
#include <sstream>
extern std::vector<std::string> g_labels;
namespace MenuPressTimer { extern bool inject[8]; }
using namespace ue;
void TestTick() {
    static std::deque<std::string> q; static int wait = 0; static int poll = 0;
    if (wait > 0) { wait--; return; }
    if (q.empty()) {
        if (++poll < 15) return; poll = 0;
        std::wstring p = g_dir + L"\\test.txt"; std::ifstream f(p); if (!f) return;
        std::string l; while (std::getline(f, l)) { if (!l.empty() && l.back() == '\r') l.pop_back(); if (!l.empty()) q.push_back(l); }
        f.close(); DeleteFileW(p.c_str()); return;
    }
    std::string l = q.front(); q.pop_front(); std::stringstream ss(l); std::string c, a; ss >> c; std::getline(ss >> std::ws, a); wait = 3;
    UObject* me = feat::Me();
    if (c == "press") { int k = a == "*" ? 7 : a == "8" ? 1 : a == "2" ? 2 : a == "4" ? 3 : a == "6" ? 4 : a == "0" ? 5 : 6; MenuPressTimer::inject[k] = true; }
    else if (c == "wait") wait = atoi(a.c_str());
    else if (c == "menu") { Log("TEST menu sub=%d op=%d/%d", Menu::currentsub, Menu::currentop, Menu::totalop); int i = 0; for (auto& s : g_labels) if (++i <= 40) Log("   %d %s", i, s.c_str()); }
    else if (c == "pick" || c == "sel") {
        int i = 0, hit = 0; for (auto& s : g_labels) { i++; if (!hit && !s.compare(0, a.size(), a)) hit = i; }
        if (!hit) Log("TEST no option '%s' in sub %d", a.c_str(), Menu::currentsub);
        else { Menu::currentop = hit; if (c == "pick") q.push_front("press 5"); }
    }
    else if (c == "home") { if (!Menu::IsOpen()) Menu::currentsub = SUB::MAINMENU; Menu::currentsub = SUB::MAINMENU; Menu::currentsub_ar_index = 0; Menu::currentop = 1; Menu::totalop = 0; }
    else if (c == "type") { Menu::typing = false; Menu::typed = a; }
    else if (c == "val") { Ref r(me); Log("TEST %s = %g", a.c_str(), me ? r.num(a.c_str()) : -1); }
    else if (c == "set") { std::stringstream t(a); std::string n; double v; t >> n >> v; if (me) Ref(me).set(n.c_str(), v); Log("TEST set %s", a.c_str()); }
    else if (c == "mv") { UObject* m = me ? Ref(me).obj("CharacterMovement") : nullptr; Log("TEST move.%s = %g", a.c_str(), m ? Ref(m).num(a.c_str()) : -1); }
    else if (c == "loc") { if (me) { Call k(me, "K2_GetActorLocation"); k.run(); Vec v = k.p.get<Vec>("ReturnValue"); Log("TEST loc %.0f %.0f %.0f", v.x, v.y, v.z); } }
    else if (c == "count") Log("TEST %s: %d live", a.c_str(), (int)AllOf(a.c_str()).size());
    else if (c == "sig") {          // sig Class Function
        std::stringstream t(a); std::string k, fn; t >> k; std::getline(t >> std::ws, fn); UObject* o = k == "me" ? me : FirstOf(k.c_str()); if (!o) o = Find(k.c_str());
        UFunction* f = o ? FindFn(o, fn.c_str()) : nullptr; if (!f) { Log("TEST sig none"); return; }
        std::string r; for (FProperty* p = f->propLink; p; p = p->linkNext) if (p->propFlags & 0x80) r += Str(p->cls->name) + " " + Str(p->name) + ":" + std::to_string(p->elemSize) + ", "; Log("TEST sig %s(%s)", fn.c_str(), r.c_str());
    }
    else if (c == "spawn") feat::Spawn(a.c_str(), "test object");
    else if (c == "arr") { UObject* g = me ? Ref(me).obj("CharacterProgressionComponent") : nullptr; Log("TEST %s has %d", a.c_str(), g ? Arr(Ref(g), a.c_str()).size() : -1); }
    else if (c == "cfg") { std::string on; for (auto& t : feat::All()) if (t.on) on += std::string(t.id) + " "; Log("TEST cfg x%.2f y%.2f size%.2f colour %d,%d,%d skipIntro %d walk %.2f swim %.1f jump %.2f grav %.1f fly %.0f regen %.0f on: %s", menuPosX, menuPosY, menuScale, titlebox.R, titlebox.G, titlebox.B, feat::skipIntro, feat::walkMult, feat::swimMult, feat::jumpMult, feat::gravity, feat::flySpeed, feat::regen, on.c_str()); }
    else if (c == "inv") {
        for (const char* w : { "CharacterInventory", "CharacterHotbarInventory", "CharacterEquipSlotInventory" }) { UObject* i = me ? Ref(me).obj(w) : nullptr; if (!i) { Log("TEST no %s", w); continue; } Arr x(Ref(i), "CurrentInventory");
            for (int n = 0; n < x.size(); n++) { Ref s = x.ref(n), d = s.sub("ChangeableData"); std::string nm = Str(s.sub("ItemDataTable").name("RowName")); if (nm != "None" && nm != "Empty") Log("TEST %s[%d] %s x%g dur %g/%g ammo %g liquid %g:%g", w, n, nm.c_str(), d.num("CurrentStack"), d.num("CurrentItemDurability"), d.num("MaxItemDurability"), d.num("CurrentAmmoInMagazine"), d.num("CurrentLiquid"), d.num("LiquidLevel")); } }
    }
    else if (c == "wear") {         // damage every item so repairs can be checked
        for (const char* w : { "CharacterInventory", "CharacterHotbarInventory", "CharacterEquipSlotInventory" }) if (UObject* i = me ? Ref(me).obj(w) : nullptr) { Arr x(Ref(i), "CurrentInventory"); for (int n = 0; n < x.size(); n++) { Ref d = x.ref(n).sub("ChangeableData"); if (d.num("MaxItemDurability") > 0) d.set("CurrentItemDurability", d.num("MaxItemDurability") / 4); if (d.num("LiquidLevel") > 0) d.set("LiquidLevel", 1); } } Log("TEST items worn");
    }
    else Log("TEST unknown '%s'", c.c_str());
}
#endif
