// Copyright (c) 2026 Wahkah. All rights reserved. See LICENSE.txt.
//
// Every page of the menu.
#include "pages.h"
#include "features.h"
#include "spawnlist.h"
#include <map>
using namespace feat;
using ui::Sheet;
using std::string;
using std::to_string;

namespace {
// Choices that stay put while moving between pages
struct { double amount = 1, xp = 1000, hop = 5, pickup = 10, hour = 12; int giveTo = 0; } pref;

void cheats(Sheet& s, std::initializer_list<const char*> ids) {
    for (const char* id : ids) { Toggle* t = &T(id); s.toggle(t->label, t->on, [t](bool on) { t->on = on; }); }
}
// Pages that need a character show one line until there is one.
ui::Page inWorld(const string& title, ui::Page page) {
    return [title, page](Sheet& s) { s.title = title; if (Me()) page(s); else s.info("Load into a world first"); };
}
string count(int n, const char* what) { return to_string(n) + " " + what; }

// ---------------------------------------------------------------- player
void survival(Sheet& s) {
    s.title = "Survival";
    cheats(s, { "stamina", "hunger", "thirst", "fatigue", "toilet", "poop", "rad", "temp", "oxygen", "debuffs" });
    s.number("Health Regeneration", regen, 5, 0, 100, 0, " hp/s");
}
void movement(Sheet& s) {
    s.title = "Movement";
    cheats(s, { "noclip" });
    s.number("Fly Speed", flySpeed, 200, 200, 10000);
    s.number("Walk & Run Speed", walkMult, 0.25, 0.25, 10, 2, "x");
    s.number("Swim Speed", swimMult, 0.5, 0.5, 10, 1, "x");
    s.number("Jump Height", jumpMult, 0.25, 0.25, 10, 2, "x");
    s.number("Gravity", gravity, 0.1, 0.1, 2, 1, "x");
    cheats(s, { "roll" });
    s.button("Reset Movement To Normal", [] { walkMult = swimMult = jumpMult = gravity = 1; T("noclip").on = false; });
}
void money(Sheet& s) {
    const double have = ue::Ref(Me()).num("CurrentMoney");
    s.info("You have", to_string((long long)have));
    for (int more : { 100, 1000, 10000, 100000 }) s.button("Add " + to_string(more), [=] { SetMoney(Me(), have + more); });
    s.button("Set To 0", [] { SetMoney(Me(), 0); });
}
void player(Sheet& s) {
    s.title = "Player Options";
    cheats(s, { "god" });
    s.button("Restore Health", [] { if (Me()) { RestoreHealth(Me()); ui::toast("Health restored"); } });
    s.button("Restore Food, Water & Energy", [] { if (Me()) { RestoreNeeds(Me()); ui::toast("Needs restored"); } });
    s.link("Survival", survival);
    s.link("Movement & Flying", movement);
    s.link("Money", inWorld("Money", money));
    cheats(s, { "invisible", "fall", "weight", "key" });
}

// ---------------------------------------------------------------- weapons and gear
void report(int result, const char* done, const char* full, const char* wrong) { ui::toast(result > 0 ? done : result == 0 ? full : wrong, result >= 0); }
void gear(Sheet& s) {
    s.title = "Weapons & Gear";
    s.button("Repair Held Weapon / Item", [] { report(RepairHeld(), "Repaired", "Nothing to repair on that item", "Hold an item from your hotbar first"); });
    s.button("Repair Everything I Carry", [] { ui::toast(count(RepairAll(Me()), "items repaired")); });
    s.button("Refill Ammo Now", [] { report(RefillAmmo(), "Magazine refilled", "Already full", "Hold a gun that uses ammo first"); });
    s.button("Recharge Laser / Battery Weapon", [] { report(ChargeHeld(), "Fully charged", "Already full", "Hold a laser or battery powered item first"); });
    cheats(s, { "dura", "ammo", "recoil", "sway", "energy", "heat" });
}

// ---------------------------------------------------------------- items
std::vector<Player> receivers() {                   // me, then everyone else who is here
    std::vector<Player> r(1); r[0].pawn = Me(); r[0].name = "you"; r[0].me = true;
    for (auto& p : Players()) if (!p.me && p.pawn) r.push_back(p);
    return r;
}
void give(const ItemInfo& item) {
    const auto here = receivers(); const bool all = pref.giveTo >= (int)here.size();
    const int n = (int)pref.amount; int left = 0;
    for (int i = 0; i < (int)here.size(); i++) if (all || i == pref.giveTo) left += GiveItem(here[i].pawn, item, n);
    if (!Host()) return;                            // GiveItem has already said why
    if (left) ui::toast(to_string(left) + " did not fit (inventory full?)", false);
    else ui::toast("Gave " + to_string(n) + " x " + item.label + " to " + (all ? "everyone" : here[pref.giveTo].name));
}
void giveOptions(Sheet& s) {
    std::vector<string> names{ "Me" };
    for (auto& p : receivers()) if (!p.me) names.push_back(p.name);
    names.push_back("Everyone");
    s.number("Amount", pref.amount, pref.amount >= 100 ? 50 : pref.amount >= 10 ? 10 : 1, 1, 1000);
    s.choice("Give To", pref.giveTo, names);
}
void itemRows(Sheet& s, const std::function<bool(const ItemInfo&)>& wanted) {
    for (auto& item : Items()) if (wanted(item)) { const ItemInfo* i = &item; s.button(item.label, [i] { give(*i); }); }
}
void itemSearch(Sheet& s) {
    const string& text = ui::entry.text;
    if (ui::entry.active) s.info("Type a name: " + text + "_", "Enter = done");
    else s.button("Search: " + (text.empty() ? "(press 5 to type)" : text), [] { ui::entry.active = true; });
    giveOptions(s);
    if (text.size() >= 2) itemRows(s, [&](const ItemInfo& i) { return i.key.find(text) != string::npos; });
}
void items(Sheet& s) {
    giveOptions(s);
    s.link("Search...", nullptr);
    s.rows.back().select = [] { ui::open(inWorld("Item Search", itemSearch)); ui::entry = { true, "" }; };
    s.heading("Categories");
    auto& names = ItemCats();
    for (int c = 0; c < (int)names.size(); c++)
        s.link(names[c], inWorld(names[c], [c](Sheet& p) { giveOptions(p); itemRows(p, [c](const ItemInfo& i) { return i.cat == c; }); }));
}

// ---------------------------------------------------------------- crafting and skills
void crafting(Sheet& s) {
    s.title = "Crafting & Building";
    cheats(s, { "craft", "instant", "build", "power", "shore" });
    s.button("Grow All Plants Now", GrowPlants);
    s.confirm("Unlock All Recipes", "Unlock every recipe? This is permanent.", UnlockRecipes);
    s.confirm("Unlock Whole Journal", "Unlock the journal? This is permanent.", UnlockJournal);
}
ui::Page skill(const Skill& k) {
    const int id = k.id; const string name = k.name;
    return inWorld(name, [id, name](Sheet& s) {
        s.number("XP Amount", pref.xp, 500, 500, 100000);
        s.button("Add XP", [id] { AddXP(Me(), id, pref.xp); if (Host()) ui::toast("XP added"); });
        s.confirm("Remove All XP", "Wipe your " + name + " skill?", [id] { ClearXP(Me(), id); ui::toast("XP removed"); });
    });
}
void skills(Sheet& s) {
    s.confirm("Max All Skills", "Set every skill to max level?", [] { MaxSkills(Me()); ui::toast("Skills maxed"); });
    s.confirm("Reset All Skills", "Wipe ALL your skill levels? Can't be undone.", [] { ResetSkills(Me()); ui::toast("Skills reset"); });
    s.heading("Single Skill");
    for (auto& k : Skills) s.link(k.name, skill(k));
}

// ---------------------------------------------------------------- teleport
void locations(Sheet& s) {
    auto& areas = Areas(); if (areas.empty()) s.info("No areas found");
    s.button("Cafeteria (where you start)", [] { Goto({ "the Cafeteria", "Facility_Office1", { -19273, 13533, 228 }, 0 }); });
    for (auto& a : areas) { const Area* to = &a; s.button(a.name, [to] { TravelTo(*to); }); }
}
ui::Page savedSpot(const string& name) {
    return [name](Sheet& s) {
        s.title = name;
        for (auto& p : Spots()) if (p.name == name) {
            s.button("Go There", [p] { Goto(p); });
            s.button("Delete This Spot", [name] { DeleteSpot(name); ui::back(); });
            return;
        }
        s.info("Deleted");
    };
}
void savedSpots(Sheet& s) {
    s.title = "Saved Spots";
    if (Spots().empty()) s.info("Nothing saved yet");
    for (auto& p : Spots()) s.link(p.name + "  (" + p.level + ")", savedSpot(p.name));
}
void teleport(Sheet& s) {
    s.link("Locations", inWorld("Locations", locations));
    s.link("My Saved Spots", savedSpots);
    s.button("Save This Spot", [] { if (SaveSpot()) ui::toast("Saved as " + Spots().back().name); });
    s.number("Distance", pref.hop, 1, 1, 100, 0, " m");
    s.button("Teleport Forward", [] { TeleportForward(pref.hop); });
    s.heading("To A Player");
    for (auto& p : Players()) if (!p.me) s.button(p.name, [p] { const bool ok = TeleportTo(Me(), p.pawn); ui::toast(ok ? "Teleported" : "Could not teleport there", ok); });
}

// ---------------------------------------------------------------- players
ui::Page friendPage(const string& name) {
    return inWorld(name, [name](Sheet& s) {
        Player p; for (auto& q : Players()) if (q.name == name) p = q;
        if (!p.state) { s.info("They left the game"); return; }
        ue::UObject* body = p.pawn; if (!body) { s.info("Not spawned yet"); return; }
        if (!p.me) s.toggle("God Mode", FriendGod(name), [p](bool on) { SetFriendGod(p, on); });
        s.button("Restore Health", [=] { RestoreHealth(body); ui::toast("Healed " + name); });
        s.button("Restore Food, Water & Energy", [=] { RestoreNeeds(body); ui::toast("Done"); });
        s.button("Repair Their Items", [=] { ui::toast(count(RepairAll(body), "items repaired")); });
        s.button("Revive", [=] { Revive(body); });
        if (!p.me) {
            s.button("Teleport To Them", [=] { TeleportTo(Me(), body); });
            s.button("Bring Them To Me", [=] { TeleportTo(body, Me()); });
        }
        s.button("Give 10000 Money", [=] { SetMoney(body, ue::Ref(body).num("CurrentMoney") + 10000); });
        s.confirm("Max Their Skills", "Max all skills for " + name + "?", [=] { if (ue::Valid(body)) { MaxSkills(body); ui::toast("Skills maxed"); } });
        s.confirm("Kill", "Kill " + name + "?", [=] { if (ue::Valid(body)) Kill(body); });
    });
}
void players(Sheet& s) {
    for (auto& p : Players()) s.link(p.name + (p.me ? " (you)" : ""), friendPage(p.name));
    s.heading("Everyone");
    s.button("Restore Everyone's Health", [] { for (auto& p : Players()) RestoreHealth(p.pawn); ui::toast("Everyone healed"); });
    s.button("Bring Everyone To Me", [] { for (auto& p : Players()) if (!p.me) TeleportTo(p.pawn, Me()); });
    if (!Host()) s.info("Most of this needs you to be the host");
}

// ---------------------------------------------------------------- spawner
void spawner(Sheet& s) {
    std::map<string, std::vector<const SpawnEntry*>> groups;
    for (auto& e : SpawnList) groups[e.cat].push_back(&e);
    for (auto& g : groups) {
        auto list = g.second;
        s.link(g.first, inWorld(g.first, [list](Sheet& p) { for (auto* e : list) p.button(e->name, [e] { Spawn(e->path, e->name); }); }));
    }
    s.heading("Spawned things are not saved");
}

// ---------------------------------------------------------------- world
struct Sky { const char *name, *row; bool tomorrow; };
const Sky skies[] = { { "Clear", "", true }, { "Fog", "Fog", true }, { "Radiation Leak", "RadLeak", true }, { "Spores", "Spores", true }, { "Cold Snap", "ColdSnap", false }, { "Blackout", "Blackout", false }, { "Black Fog", "BlackFog", false } };
void weather(Sheet& s) {
    s.heading("Right Now");
    for (auto& w : skies) { const char* row = w.row; s.button(w.name, [row] { Weather(row); }); }
    s.heading("Tomorrow");
    for (auto& w : skies) if (w.tomorrow) { const char* row = w.row; s.button(w.name, [row] { NextWeather(row); }); }
}
void timeOfDay(Sheet& s) {
    s.number("Hour", pref.hour, 1, 0, 23, 0, ":00");
    s.button("Set Time", [] { SetTime((int)pref.hour); });
    s.heading("Quick");
    s.button("Morning (8:00)", [] { SetTime(8); });
    s.button("Noon", [] { SetTime(12); });
    s.button("Night (21:00)", [] { SetTime(21); });
}
void entities(Sheet& s) {
    for (bool krasue : { false, true }) {
        const string who = krasue ? "Krasue" : "Leyak";
        s.button("Trap The " + who, [=] { TrapEntity(krasue); });
        s.button("Free The " + who, [=] { FreeEntity(krasue); });
    }
}
void world(Sheet& s) {
    s.link("Weather", inWorld("Weather", weather));
    s.link("Time Of Day", inWorld("Time Of Day", timeOfDay));
    s.number("Game Speed", gameSpeed, 0.25, 0.25, 5, 2, "x", [](double v) { gameSpeed = v; SetGameSpeed(); });
    s.link("Leyak & Krasue", inWorld("Leyak & Krasue", entities));
    s.button("Kill All Enemies", [] { KillEnemies(false); });
    s.button("Kill All Enemies (drop loot)", [] { KillEnemies(true); });
    s.button("Respawn All Enemies", RespawnEnemies);
    s.number("Pickup Radius", pref.pickup, 5, 5, 100, 0, " m");
    s.button("Pick Up Items Around Me", [] { Vacuum(pref.pickup); });
    s.confirm("Reset Portal Worlds", "Reset every portal world?", ResetPortals);
    s.confirm("Destroy All Dropped Items", "Destroy every dropped item, yours too?", DestroyDrops);
    s.confirm("Delete What I'm Looking At", "Delete what you're aiming at for good?", DeleteAimed);
}

// ---------------------------------------------------------------- settings
const struct { const char* name; ui::Colour c; } palette[] = { { "GATE Teal", { 0, 130, 150, 247 } }, { "Cyan", { 0, 200, 220, 247 } }, { "Blood Red", { 170, 25, 25, 247 } }, { "Toxic Green", { 40, 140, 40, 247 } },
    { "Purple", { 110, 50, 170, 247 } }, { "Orange", { 210, 110, 20, 247 } }, { "Pink", { 210, 60, 140, 247 } }, { "Graphite", { 60, 60, 65, 247 } } };
void colours(Sheet& s) {
    s.title = "Menu Colour";
    for (auto& e : palette) { const ui::Colour c = e.c; s.button(e.name, [c] { ui::look.accent = c; }); }
}
void about(Sheet& s) {
    s.title = "About";
    s.info("Abiotic Menyoo", VERSION);
    s.info("Made by", "Wahkah");
    s.info("Please don't reupload");
    s.info("Hosting", !Me() ? "not in a world" : Host() ? "yes" : "no, guest");
}
void settings(Sheet& s) {
    s.title = "Settings";
    s.number("Menu Left / Right", ui::look.x * 100, 1, 0, 78, 0, "%", [](double v) { ui::look.x = (float)(v / 100); });
    s.number("Menu Up / Down", ui::look.y * 100, 1, 0, 40, 0, "%", [](double v) { ui::look.y = (float)(v / 100); });
    s.number("Menu Size", ui::look.size, 0.05, 0.6, 1.6, 2, "x", [](double v) { ui::look.size = (float)v; });
    s.link("Menu Colour", colours);
    s.toggle("Skip Intro & Title (next start)", skipIntro, [](bool on) { skipIntro = on; });
    s.button("Turn Every Cheat Off", [] { CheatsOff(); ui::toast("Everything is off"); });
    s.confirm("Reset Everything To Default", "Reset menu settings and turn cheats off?", [] { ResetSettings(); ui::toast("Everything is back to default"); });
    s.link("About", about);
    s.heading("Settings save by themselves");
}
}

void homePage(Sheet& s) {
    s.title = "Abiotic Menyoo";
    s.link("Player Options", player);
    s.link("Weapon & Gear Options", gear);
    s.link("Item Spawner", inWorld("Item Spawner", items));
    s.link("Crafting & Building", crafting);
    s.link("Skills", inWorld("Skills", skills));
    s.link("Teleport", inWorld("Teleport", teleport));
    s.link("Players (friends)", inWorld("Players", players));
    s.link("Creature & Vehicle Spawner", inWorld("Spawner", spawner));
    s.link("World Options", inWorld("World Options", world));
    s.link("Settings", settings);
}
