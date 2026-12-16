/* Menu pages. GPL v3 or later; see LICENSE.txt. */
#include "menu.h"
#include "features.h"
#include "spawnlist.h"
#include <algorithm>
using namespace feat;

static int giveTo, itemCat, spawnCat, skillSel, spotSel;
static double giveCount = 1, xpAmount = 1000;
static std::string playerSel;

static void Tog(const char* id) { Toggle& t = T(id); AddToggle(t.label, t.on); }
static bool InWorld() { if (Me()) return true; AddInfo("Load into a world first", ""); return false; }

static void Main() {
    AddTitle("Abiotic Menyoo");
    AddOption("Player Options", SUB::PLAYEROPS);
    AddOption("Weapon & Gear Options", SUB::WEAPONOPS);
    AddOption("Item Spawner", SUB::ITEMS);
    AddOption("Crafting & Building", SUB::CRAFTING);
    AddOption("Skills", SUB::SKILLS);
    AddOption("Teleport", SUB::TELEPORT);
    AddOption("Players (friends)", SUB::PLAYERS);
    AddOption("Creature & Vehicle Spawner", SUB::SPAWNER);
    AddOption("World Options", SUB::WORLD);
    AddOption("Settings", SUB::SETTINGS);
}
static void PlayerOps() {
    AddTitle("Player Options");
    Tog("god");
    if (AddOption("Restore Health") && Me()) { RestoreHealth(Me()); Menu::Notify("Health restored"); }
    if (AddOption("Restore Food, Water & Energy") && Me()) { RestoreNeeds(Me()); Menu::Notify("Needs restored"); }
    AddOption("Survival", SUB::SURVIVAL);
    AddOption("Movement & Flying", SUB::MOVEMENT);
    AddOption("Money", SUB::MONEY);
    Tog("invisible"); Tog("fall"); Tog("weight"); Tog("key");
}
static void Survival() {
    AddTitle("Survival");
    for (auto id : { "stamina", "hunger", "thirst", "fatigue", "toilet", "poop", "rad", "temp", "oxygen", "debuffs" }) Tog(id);
    AddNumber("Health Regeneration", regen, 5, 0, 100, 0, " hp/s");
}
static void Movement() {
    AddTitle("Movement");
    Tog("noclip");
    AddNumber("Fly Speed", flySpeed, 200, 200, 10000, 0);
    AddNumber("Walk & Run Speed", walkMult, 0.25, 0.25, 10, 2, "x");
    AddNumber("Swim Speed", swimMult, 0.5, 0.5, 10, 1, "x");
    AddNumber("Jump Height", jumpMult, 0.25, 0.25, 10, 2, "x");
    AddNumber("Gravity", gravity, 0.1, 0.1, 2, 1, "x");
    Tog("roll");
    if (AddOption("Reset Movement To Normal")) { walkMult = swimMult = jumpMult = gravity = 1; T("noclip").on = false; }
}
static void Money() {
    AddTitle("Money");
    ue::UObject* me = Me(); if (!InWorld()) return;
    double m = ue::Ref(me).num("CurrentMoney");
    AddInfo("You have", std::to_string((long long)m));
    for (int a : { 100, 1000, 10000, 100000 }) if (AddOption("Add " + std::to_string(a))) SetMoney(me, m + a);
    if (AddOption("Set To 0")) SetMoney(me, 0);
}
static void WeaponOps() {
    AddTitle("Weapons & Gear");
    if (AddOption("Repair Held Weapon / Item")) {
        int r = RepairHeld();
        Menu::Notify(r > 0 ? "Repaired" : r == 0 ? "Nothing to repair on that item" : "Hold an item from your hotbar first", r > 0);
    }
    if (AddOption("Repair Everything I Carry")) { int n = RepairAll(Me()); Menu::Notify(std::to_string(n) + " items repaired"); }
    if (AddOption("Refill Ammo Now")) { int r = RefillAmmo(); Menu::Notify(r > 0 ? "Magazine refilled" : r == 0 ? "Already full" : "Hold a gun that uses ammo first", r >= 0); }
    if (AddOption("Recharge Laser / Battery Weapon")) { int r = ChargeHeld(); Menu::Notify(r > 0 ? "Fully charged" : r == 0 ? "Already full" : "Hold a laser or battery powered item first", r >= 0); }
    for (auto id : { "dura", "ammo", "recoil", "sway", "energy", "heat" }) Tog(id);
}

// ---- items
static std::vector<Player> Targets(std::vector<std::string>& names) {
    auto p = Players(); names = { "Me" };
    std::vector<Player> r; Player me; me.pawn = Me(); me.me = true; me.name = "you"; r.push_back(me);
    for (auto& x : p) if (!x.me && x.pawn) { r.push_back(x); names.push_back(x.name); }
    names.push_back("Everyone");
    return r;
}
static void GiveRow(const ItemInfo& it) {
    if (!AddOption(it.label)) return;
    std::vector<std::string> names; auto t = Targets(names); int left = 0; std::string who;
    if (giveTo >= (int)t.size()) { for (auto& p : t) left += GiveItem(p.pawn, it, (int)giveCount); who = "everyone"; }
    else { left = GiveItem(t[giveTo].pawn, it, (int)giveCount); who = t[giveTo].name; }
    if (!Host()) return;
    if (left) Menu::Notify(std::to_string(left) + " did not fit (inventory full?)", false);
    else Menu::Notify("Gave " + std::to_string((int)giveCount) + " x " + it.label + " to " + who);
}
static void GiveHeader() {
    std::vector<std::string> names; Targets(names);
    AddNumber("Amount", giveCount, giveCount >= 100 ? 50 : giveCount >= 10 ? 10 : 1, 1, 1000, 0);
    AddTexter("Give To", giveTo, names);
}
static void ItemsMain() {
    AddTitle("Item Spawner"); if (!InWorld()) return;
    GiveHeader();
    if (AddOption("Search...", SUB::ITEMS_SEARCH)) Menu::BeginTyping();
    AddBreak("Categories");
    auto& c = ItemCats(); for (int i = 0; i < (int)c.size(); i++) if (AddOption(c[i], SUB::ITEMS_INCAT)) itemCat = i;
}
static void ItemsInCat() {
    AddTitle(ItemCats()[itemCat]); if (!InWorld()) return;
    GiveHeader();
    for (auto& it : Items()) if (it.cat == itemCat) GiveRow(it);
}
static void ItemsSearch() {
    AddTitle("Item Search"); if (!InWorld()) return;
    if (Menu::typing) AddInfo("Type a name: " + Menu::typed + "_", "Enter = done");
    else if (AddOption("Search: " + (Menu::typed.empty() ? "(press 5 to type)" : Menu::typed))) Menu::BeginTyping(Menu::typed);
    GiveHeader();
    if (Menu::typed.size() < 2) return;
    for (auto& it : Items()) if (it.key.find(Menu::typed) != std::string::npos) GiveRow(it);
}
static void Crafting() {
    AddTitle("Crafting & Building");
    for (auto id : { "craft", "instant", "build", "power", "shore" }) Tog(id);
    if (AddOption("Grow All Plants Now")) GrowPlants();
    if (AddOption("Unlock All Recipes", -1, true)) Menu::Confirm("Unlock every recipe? This is saved and can't be undone.", UnlockRecipes);
    if (AddOption("Unlock Whole Journal", -1, true)) Menu::Confirm("Unlock the journal? This is saved and can't be undone.", UnlockJournal);
}
static void SkillsMain() {
    AddTitle("Skills"); if (!InWorld()) return;
    if (AddOption("Max All Skills", -1, true)) Menu::Confirm("Set every skill to max level?", [] { MaxSkills(Me()); Menu::Notify("Skills maxed"); });
    if (AddOption("Reset All Skills", -1, true)) Menu::Confirm("Wipe ALL your skill levels? Can't be undone.", [] { ResetSkills(Me()); Menu::Notify("Skills reset"); });
    AddBreak("Single Skill");
    for (int i = 0; i < (int)Skills.size(); i++) if (AddOption(Skills[i].name, SUB::SKILL_IN)) skillSel = i;
}
static void SkillIn() {
    const Skill& s = Skills[skillSel]; AddTitle(s.name); if (!InWorld()) return;
    AddNumber("XP Amount", xpAmount, 500, 500, 100000, 0);
    if (AddOption("Add XP") && Host()) { AddXP(Me(), s.id, xpAmount); Menu::Notify("XP added"); }
    if (AddOption("Remove All XP", -1, true)) { int id = s.id; Menu::Confirm(std::string("Wipe your ") + s.name + " skill?", [id] { ClearXP(Me(), id); Menu::Notify("XP removed"); }); }
}

// ---- teleport and players
static void TeleportMain() {
    AddTitle("Teleport"); if (!InWorld()) return;
    AddOption("Locations", SUB::TP_PLACES);
    AddOption("My Saved Spots", SUB::TP_SAVED);
    if (AddOption("Save This Spot")) { SaveSpot(); Menu::Notify("Saved as " + Spots().back().name); }
    static double dist = 5; AddNumber("Distance", dist, 1, 1, 100, 0, " m");
    if (AddOption("Teleport Forward")) TeleportForward(dist);
    AddBreak("To A Player");
    for (auto& p : Players()) if (!p.me && AddOption(p.name)) Menu::Notify(TeleportTo(Me(), p.pawn) ? "Teleported" : "Could not teleport there", true);
}
static void PlacesSub() { AddTitle("Locations"); if (!InWorld()) return; for (auto& s : Places) if (AddOption(s.name)) Goto(s); }
static void SavedSub() {
    AddTitle("Saved Spots"); auto& v = Spots(); if (v.empty()) AddInfo("Nothing saved yet", "");
    for (int i = 0; i < (int)v.size(); i++) if (AddOption(v[i].name + "  (" + v[i].level + ")", SUB::TP_SAVED_IN)) spotSel = i;
}
static void SavedIn() {
    auto& v = Spots(); if (spotSel >= (int)v.size()) { AddTitle("Saved Spots"); AddInfo("Deleted", ""); return; }
    AddTitle(v[spotSel].name);
    if (AddOption("Go There")) Goto(v[spotSel]);
    if (AddOption("Delete This Spot")) { v.erase(v.begin() + spotSel); StoreSpots(); Menu::SetSub_previous(); }
}
static void PlayersMain() {
    AddTitle("Players"); if (!InWorld()) return;
    for (auto& p : Players()) if (AddOption(p.name + (p.me ? " (you)" : ""), SUB::PLAYER_IN)) playerSel = p.name;
    AddBreak("Everyone");
    if (AddOption("Restore Everyone's Health")) { for (auto& p : Players()) if (p.pawn) RestoreHealth(p.pawn); Menu::Notify("Everyone healed"); }
    if (AddOption("Bring Everyone To Me")) for (auto& p : Players()) if (!p.me) TeleportTo(p.pawn, Me());
    if (!Host()) AddInfo("Most of this needs you to be the host", "");
}
static void PlayerIn() {
    AddTitle(playerSel); if (!InWorld()) return;
    for (auto& p : Players()) {
        if (p.name != playerSel) continue;
        ue::UObject* o = p.pawn; if (!o) { AddInfo("Not spawned yet", ""); return; }
        if (!p.me) { bool g = FriendGod(p.name); if (AddToggle("God Mode", g)) SetFriendGod(p, g); }
        if (AddOption("Restore Health")) { RestoreHealth(o); Menu::Notify("Healed " + p.name); }
        if (AddOption("Restore Food, Water & Energy")) { RestoreNeeds(o); Menu::Notify("Done"); }
        if (AddOption("Repair Their Items")) Menu::Notify(std::to_string(RepairAll(o)) + " items repaired");
        if (AddOption("Revive")) Revive(o);
        if (!p.me) {
            if (AddOption("Teleport To Them")) TeleportTo(Me(), o);
            if (AddOption("Bring Them To Me")) TeleportTo(o, Me());
        }
        if (AddOption("Give 10000 Money")) SetMoney(o, ue::Ref(o).num("CurrentMoney") + 10000);
        if (AddOption("Max Their Skills", -1, true)) { std::string n = p.name; Menu::Confirm("Max all skills for " + n + "?", [n] { for (auto& q : Players()) if (q.name == n) MaxSkills(q.pawn); Menu::Notify("Skills maxed"); }); }
        if (AddOption("Kill", -1, true)) { std::string n = p.name; Menu::Confirm("Kill " + n + "?", [n] { for (auto& q : Players()) if (q.name == n) Kill(q.pawn); }); }
        return;
    }
    AddInfo("They left the game", "");
}

// ---- spawner and world
static std::vector<std::string> SpawnCats() { std::vector<std::string> v; for (auto& e : SpawnList) if (v.empty() || v.back() != e.cat) v.push_back(e.cat); return v; }
static void SpawnerMain() {
    AddTitle("Spawner"); auto c = SpawnCats(); if (!InWorld()) return;
    for (int i = 0; i < (int)c.size(); i++) if (AddOption(c[i], SUB::SPAWNER_INCAT)) spawnCat = i;
    AddBreak("Spawned things are not saved");
}
static void SpawnerIn() {
    std::string c = SpawnCats()[spawnCat]; AddTitle(c); if (!InWorld()) return;
    for (auto& e : SpawnList) if (c == e.cat && AddOption(e.name)) Spawn(e.path, e.name);
}
static void World() {
    AddTitle("World Options"); if (!InWorld()) return;
    AddOption("Weather", SUB::WEATHER);
    AddOption("Time Of Day", SUB::TIMEOPS);
    if (AddNumber("Game Speed", gameSpeed, 0.25, 0.25, 5, 2, "x")) SetGameSpeed();
    AddOption("Leyak & Krasue", SUB::ENTITY);
    if (AddOption("Kill All Enemies")) KillEnemies(false);
    if (AddOption("Kill All Enemies (drop loot)")) KillEnemies(true);
    if (AddOption("Respawn All Enemies")) RespawnEnemies();
    static double r = 10; AddNumber("Pickup Radius", r, 5, 5, 100, 0, " m");
    if (AddOption("Pick Up Items Around Me")) Vacuum(r);
    if (AddOption("Reset Portal Worlds", -1, true)) Menu::Confirm("Reset every portal world?", ResetPortals);
    if (AddOption("Destroy All Dropped Items", -1, true)) Menu::Confirm("Destroy every dropped item nearby, yours too?", DestroyDrops);
    if (AddOption("Delete What I'm Looking At", -1, true)) Menu::Confirm("Delete what you're aiming at? It's gone for good.", DeleteAimed);
}
static const char* const weathers[][2] = { { "Clear", "" }, { "Fog", "Fog" }, { "Radiation Leak", "RadLeak" }, { "Spores", "Spores" }, { "Cold Snap", "ColdSnap" }, { "Blackout", "Blackout" }, { "Black Fog", "BlackFog" } };
static void WeatherSub() {
    AddTitle("Weather"); AddBreak("Right Now"); for (auto& w : weathers) if (AddOption(w[0])) Weather(w[1]);
    AddBreak("Tomorrow"); for (int i = 0; i < 4; i++) if (AddOption(weathers[i][0])) NextWeather(weathers[i][1]);
}
static void TimeSub() {
    AddTitle("Time Of Day"); static double h = 12; AddNumber("Hour", h, 1, 0, 23, 0, ":00");
    if (AddOption("Set Time")) SetTime((int)h);
    AddBreak("Quick"); if (AddOption("Morning (8:00)")) SetTime(8); if (AddOption("Noon")) SetTime(12); if (AddOption("Night (21:00)")) SetTime(21);
}
static void EntitySub() {
    AddTitle("Leyak & Krasue");
    if (AddOption("Trap The Leyak")) TrapEntity(false); if (AddOption("Free The Leyak")) FreeEntity(false);
    if (AddOption("Trap The Krasue")) TrapEntity(true); if (AddOption("Free The Krasue")) FreeEntity(true);
}
static void SettingsSub() {
    AddTitle("Settings");
    double x = menuPosX * 100, y = menuPosY * 100, s = menuScale;
    if (AddNumber("Menu Left / Right", x, 1, 0, 78, 0, "%")) menuPosX = (float)(x / 100);
    if (AddNumber("Menu Up / Down", y, 1, 0, 40, 0, "%")) menuPosY = (float)(y / 100);
    if (AddNumber("Menu Size", s, 0.05, 0.6, 1.6, 2, "x")) menuScale = (float)s;
    AddOption("Menu Colour", SUB::COLOURS);
    AddToggle("Skip Intro & Title (next start)", skipIntro);
    if (AddOption("Turn Every Cheat Off")) { CheatsOff(); Menu::Notify("Everything is off"); }
    if (AddOption("Reset Everything To Default", -1, true)) Menu::Confirm("Reset all menu settings and turn cheats off?", [] { ResetSettings(); Menu::Notify("Everything is back to default"); });
    AddOption("About", SUB::ABOUT);
    AddBreak("Settings save by themselves");
}
static void ColoursSub() {
    AddTitle("Menu Colour");
    static const struct { const char* n; RGBA c; } v[] = { { "GATE Teal", { 0, 130, 150, 247 } }, { "Menyoo Cyan", { 0, 200, 220, 247 } }, { "Blood Red", { 170, 25, 25, 247 } }, { "Toxic Green", { 40, 140, 40, 247 } },
        { "Purple", { 110, 50, 170, 247 } }, { "Orange", { 210, 110, 20, 247 } }, { "Pink", { 210, 60, 140, 247 } }, { "Graphite", { 60, 60, 65, 247 } } };
    for (auto& e : v) if (AddOption(e.n)) titlebox = e.c;
}
static void AboutSub() {
    AddTitle("About"); AddInfo("Abiotic Menyoo", "1.0.0"); AddInfo("Licence", "GPL v3, (C) 2019 MAFINS");
    AddInfo("Hosting", Me() ? (Host() ? "yes" : "no, guest") : "not in a world");
}
static void ConfirmSub() {
    AddTitle("Are You Sure?"); AddInfo(g_confirmText, "");
    if (AddOption("No, Go Back")) { Menu::SetSub_previous(); return; }
    if (AddOption("Yes, Do It")) { auto f = g_confirmAction; Menu::SetSub_previous(); if (f) f(); }
}

void submenu_switch() {
    switch (Menu::currentsub) {
    case SUB::PLAYEROPS: PlayerOps(); break; case SUB::SURVIVAL: Survival(); break; case SUB::MOVEMENT: Movement(); break; case SUB::MONEY: Money(); break;
    case SUB::WEAPONOPS: WeaponOps(); break; case SUB::ITEMS: ItemsMain(); break; case SUB::ITEMS_INCAT: ItemsInCat(); break; case SUB::ITEMS_SEARCH: ItemsSearch(); break;
    case SUB::CRAFTING: Crafting(); break; case SUB::SKILLS: SkillsMain(); break; case SUB::SKILL_IN: SkillIn(); break;
    case SUB::TELEPORT: TeleportMain(); break; case SUB::TP_PLACES: PlacesSub(); break; case SUB::TP_SAVED: SavedSub(); break; case SUB::TP_SAVED_IN: SavedIn(); break;
    case SUB::PLAYERS: PlayersMain(); break; case SUB::PLAYER_IN: PlayerIn(); break; case SUB::SPAWNER: SpawnerMain(); break; case SUB::SPAWNER_INCAT: SpawnerIn(); break;
    case SUB::WORLD: World(); break; case SUB::WEATHER: WeatherSub(); break; case SUB::TIMEOPS: TimeSub(); break; case SUB::ENTITY: EntitySub(); break;
    case SUB::SETTINGS: SettingsSub(); break; case SUB::COLOURS: ColoursSub(); break; case SUB::ABOUT: AboutSub(); break; case SUB::CONFIRM: ConfirmSub(); break;
    default: Main();
    }
}
