// Copyright (c) 2026 Wahkah. All rights reserved. See LICENSE.txt.
//
// Test builds only (build.bat test): runs commands from AbioticMenyoo\test.txt so the
// menu can be driven by a script. Not compiled into the normal DLL.
#ifdef MENYOO_TEST
#include "ui.h"
#include "features.h"
#include <deque>
#include <fstream>
#include <sstream>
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
    if (c == "press") ui::press(a == "*" ? ui::PressToggle : a == "8" ? ui::PressUp : a == "2" ? ui::PressDown : a == "4" ? ui::PressLeft : a == "6" ? ui::PressRight : a == "0" ? ui::PressBack : ui::PressSelect);
    else if (c == "wait") wait = atoi(a.c_str());
    else if (c == "menu") { auto& m = ui::sheet(); Log("TEST page '%s' %s row %d of %d", m.title.c_str(), ui::visible() ? "shown" : "hidden", ui::cursor() + 1, (int)m.rows.size()); int i = 0; for (auto& r : m.rows) if (++i <= 40) Log("   %d %s%s%s", i, r.label.c_str(), r.value.empty() ? "" : " = ", r.value.c_str()); }
    else if (c == "pick" || c == "sel") {
        int hit = -1, i = 0; for (auto& r : ui::sheet().rows) { if (hit < 0 && !r.label.compare(0, a.size(), a)) hit = i; i++; }
        if (hit < 0) Log("TEST no option '%s' on '%s'", a.c_str(), ui::sheet().title.c_str());
        else { ui::pick(hit); if (c == "pick") q.push_front("press 5"); }
    }
    else if (c == "home") ui::home();
    else if (c == "type") ui::entry = { false, a };
    else if (c == "val") { Ref r(me); Log("TEST %s = %g", a.c_str(), me ? r.num(a.c_str()) : -1); }
    else if (c == "set") { std::stringstream t(a); std::string n; double v; t >> n >> v; if (me) Ref(me).set(n.c_str(), v); Log("TEST set %s", a.c_str()); }
    else if (c == "mv") { UObject* m = me ? Ref(me).obj("CharacterMovement") : nullptr; Log("TEST move.%s = %g", a.c_str(), m ? Ref(m).num(a.c_str()) : -1); }
    else if (c == "loc") { if (me) { Call k(me, "K2_GetActorLocation"); k.run(); Vec v = k.p.get<Vec>("ReturnValue"); Log("TEST loc %.0f %.0f %.0f", v.x, v.y, v.z); } }
    else if (c == "starts") for (UObject* o : AllOf("PlayerStart")) { Call k(o, "K2_GetActorLocation"); k.run(); Vec v = k.p.get<Vec>("ReturnValue"); Ref r(o); Log("TEST start %s %s tag=%s at %.0f %.0f %.0f map=%s", ClassName(o).c_str(), Str(o->name).c_str(), r.has("PlayerStartTag") ? Str(r.name("PlayerStartTag")).c_str() : "", v.x, v.y, v.z, o->outer && o->outer->outer ? Str(o->outer->outer->name).c_str() : ""); }
    else if (c == "count") Log("TEST %s: %d live", a.c_str(), (int)AllOf(a.c_str()).size());
    else if (c == "sig") {          // sig Class Function
        std::stringstream t(a); std::string k, fn; t >> k; std::getline(t >> std::ws, fn); UObject* o = k == "me" ? me : FirstOf(k.c_str()); if (!o) o = Find(k.c_str());
        UFunction* f = o ? FindFn(o, fn.c_str()) : nullptr; if (!f) { Log("TEST sig none"); return; }
        std::string r; for (FProperty* p = f->propLink; p; p = p->linkNext) if (p->propFlags & 0x80) r += Str(p->cls->name) + " " + Str(p->name) + ":" + std::to_string(p->elemSize) + ", "; Log("TEST sig %s(%s)", fn.c_str(), r.c_str());
    }
    else if (c == "spawn") feat::Spawn(a.c_str(), "test object");
    else if (c == "row") {          // row <table path> <row>: every field of one table row
        std::stringstream t(a); std::string path, want; t >> path >> want; UObject* o = Load(path.c_str()); UStruct* st = RowStruct(o);
        for (auto& r : Rows(o)) { std::string n = Str(r.name); if (!want.empty() && n != want) { if (want == "*") Log("TEST row %s", n.c_str()); continue; }
            Ref d(st, r.data); for (FProperty* p = st->propLink; p; p = p->linkNext) { std::string k = Str(p->name), ty = Str(p->cls->name), v;
                if (ty == "NameProperty") v = Str(d.name(k.c_str())); else if (ty == "TextProperty") v = TextToString(d, k.c_str()); else if (ty == "StrProperty") v = d.str(k.c_str()); else if (ty == "SoftObjectProperty") v = Str(*(FName*)(r.data + p->offset + 8)) + " / " + Str(*(FName*)(r.data + p->offset + 16));
                else if (ty == "BoolProperty" || ty == "IntProperty" || ty == "FloatProperty" || ty == "DoubleProperty") v = std::to_string(d.num(k.c_str())); else if (ty == "StructProperty" && d.sub(k.c_str()).has("RowName")) v = Str(d.sub(k.c_str()).name("RowName"));
                Log("TEST   %s.%s (%s:%d) = %s", n.c_str(), k.c_str(), ty.c_str(), p->elemSize, v.c_str()); } }
    }
    else if (c == "arr") { UObject* g = me ? Ref(me).obj("CharacterProgressionComponent") : nullptr; Log("TEST %s has %d", a.c_str(), g ? Arr(Ref(g), a.c_str()).size() : -1); }
    else if (c == "cfg") { std::string on; for (auto& t : feat::All()) if (t.on) on += std::string(t.id) + " "; Log("TEST cfg x%.2f y%.2f size%.2f colour %d,%d,%d skipIntro %d walk %.2f swim %.1f jump %.2f grav %.1f fly %.0f regen %.0f on: %s", ui::look.x, ui::look.y, ui::look.size, ui::look.accent.r, ui::look.accent.g, ui::look.accent.b, feat::skipIntro, feat::walkMult, feat::swimMult, feat::jumpMult, feat::gravity, feat::flySpeed, feat::regen, on.c_str()); }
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
