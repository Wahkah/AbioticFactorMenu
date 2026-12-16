// Copyright (c) 2026 Wahkah. All rights reserved. See LICENSE.txt.
#include "features.h"
#include "ui.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <unordered_map>
using namespace ue;

namespace feat {
UObject* viewport;
bool skipIntro = true;
double walkMult = 1, swimMult = 1, gravity = 1, jumpMult = 1, flySpeed = 1200, regen = 0, gameSpeed = 1;

// ---------------------------------------------------------------- finding things
static UObject* GameInstance() { return Valid(viewport) ? Ref(viewport).obj("GameInstance") : nullptr; }
static UObject* World() { return Valid(viewport) ? Ref(viewport).obj("World") : nullptr; }
static UObject* GameState() { UObject* w = World(); return w ? Ref(w).obj("GameState") : nullptr; }
UObject* PC() {
    UObject* gi = GameInstance(); if (!gi) return nullptr;
    Arr lp(Ref(gi), "LocalPlayers"); if (!lp.size()) return nullptr;
    UObject* l = lp.obj(0); return l ? Ref(l).obj("PlayerController") : nullptr;
}
UObject* Me() {
    UObject* pc = PC(); if (!pc) return nullptr;
    Ref r(pc);
    UObject* p = r.has("MyPlayerCharacter") ? r.obj("MyPlayerCharacter") : nullptr;     // stays set while driving
    if (!p) p = r.obj("Pawn");
    return p && IsA(p, "Abiotic_PlayerCharacter_C") ? p : nullptr;
}
static bool Run(UObject* o, const char* fn) { Call c(o, fn); return c.run(); }
bool Host() { UObject* m = Me(); if (!m) return false; Call c(m, "HasAuthority"); c.run(); return c.p.on("ReturnValue"); }
static bool NeedHost() { if (Host()) return true; ui::toast("Only works when you host the game", false); return false; }
static Ref Defaults(UObject* o) { return o ? Ref(*(UObject**)((uint8_t*)o->cls + 0x110)) : Ref(); }     // UClass::ClassDefaultObject
static UObject* Move(Ref p) { return p.obj("CharacterMovement"); }
static Vec Loc(UObject* a) { Call c(a, "K2_GetActorLocation"); c.run(); return c.p.get<Vec>("ReturnValue"); }
static Rot View() { UObject* pc = PC(); if (!pc) return {}; Call c(pc, "GetControlRotation"); c.run(); return c.p.get<Rot>("ReturnValue"); }
static Vec Dir(Rot r, bool flat) { double y = r.yaw * 3.14159265 / 180, p = flat ? 0 : r.pitch * 3.14159265 / 180; return { cos(p) * cos(y), cos(p) * sin(y), sin(p) }; }
static double Dist(Vec a, Vec b) { return sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
static UObject* Director() {
    UObject* w = World(); UObject* gm = w ? Ref(w).obj("AuthorityGameMode") : nullptr;
    return gm ? Ref(gm).obj("AI_Director") : nullptr;
}
static UObject* DayNight() { UObject* d = Director(); UObject* m = d ? Ref(d).obj("DayNightManager") : nullptr; return m ? m : FirstOf("DayNightManager_C"); }
static bool Focused() { DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid); return pid == GetCurrentProcessId(); }

static std::deque<std::function<void()>> jobs;
void Abort() { if (!jobs.empty()) { jobs.clear(); ui::toast("That stopped early - see AbioticMenyoo\\log.txt", false); } }
void Later(std::function<void()> f) { jobs.push_back(std::move(f)); }

// ---------------------------------------------------------------- answering for a Blueprint function
// Some rules are not a variable but a yes/no function. While such a cheat is on, the
// function's bytecode is swapped for "set the output to X and return".
struct ForceRet { const char *id, *path, *param; bool value; RawArray saved, ours; UFunction* fn; };
static ForceRet forces[] = {
    { "roll", "/Game/Blueprints/Characters/Abiotic_PlayerCharacter.Abiotic_PlayerCharacter_C:CanCrouchRoll?", "Can Roll", true },
    { "build", "/Game/Blueprints/DeployedObjects/DeployCollisions/DeployProxy_ParentBP.DeployProxy_ParentBP_C:RunOverlapChecks", "PlacementBlocked", false },
    { "shore", "/Game/Blueprints/DeployedObjects/Furniture/Deployed_Toilet_Portal.Deployed_Toilet_Portal_C:DistantShoreCheck", "DistantShore", true },
    { "power", "/Game/Blueprints/Environment/Electrical/PowerSocket_ParentBP.PowerSocket_ParentBP_C:IsPowered", "PowerOn", true },
};
static void Force(const char* id, bool on) {
    for (auto& f : forces) {
        if (strcmp(f.id, id)) continue;
        UFunction* fn = (UFunction*)Find(f.path);
        if (!fn) { f.fn = nullptr; continue; }                   // that class is not loaded right now
        bool patched = f.fn == fn && f.ours.data && fn->script.data == f.ours.data;
        if (on && !patched) {
            FProperty* p = Ref(fn, fn).prop(f.param); if (!p) continue;
            std::vector<uint8_t> b{ 0x14, 0x48 };                // EX_LetBool, EX_LocalOutVariable
            for (int i = 0; i < 8; i++) b.push_back((uint8_t)((uintptr_t)p >> (8 * i)));
            b.insert(b.end(), { (uint8_t)(f.value ? 0x27 : 0x28), 0x04, 0x0B, 0x53 });   // true/false, return, nothing, end
            uint8_t* m = (uint8_t*)Malloc(b.size()); memcpy(m, b.data(), b.size());       // engine heap: the engine may free it
            f.saved = fn->script; f.ours = { m, (int)b.size(), (int)b.size() }; f.fn = fn; fn->script = f.ours;
            Log("patched %s", f.path);
        } else if (!on && patched) { fn->script = f.saved; f.fn = nullptr; Log("restored %s", f.path); }
    }
}
// The two placement functions must still run (they work out the position), so only
// their "answer = false" instructions are flipped to true, in place.
static const struct { const char *path, *param; } lits[] = {
    { "/Game/Blueprints/DeployedObjects/DeployCollisions/DeployProxy_ParentBP.DeployProxy_ParentBP_C:CalculatePlacementOrientation", "CanBePlaced?" },
    { "/Game/Blueprints/DeployedObjects/DeployCollisions/DeployProxy_ParentBP.DeployProxy_ParentBP_C:TryUpdateDeployableHologram", "CanPlaceDeployable" } };
static void Literals(bool on) {
    static std::map<uint8_t*, std::vector<int>> done;            // by script buffer, so a reloaded class is patched again
    for (auto& l : lits) {
        UFunction* fn = (UFunction*)Find(l.path); if (!fn || !fn->script.data) continue;
        auto it = done.find(fn->script.data);
        if (on && it == done.end()) {
            FProperty* p = Ref(fn, fn).prop(l.param); if (!p) continue;
            std::vector<int> d;
            for (int i = 0; i + 11 <= fn->script.num; i++) {
                uint8_t* s = fn->script.data + i;
                if (s[0] == 0x14 && s[1] == 0x48 && *(FProperty**)(s + 2) == p && s[10] == 0x28) { s[10] = 0x27; d.push_back(i + 10); }
            }
            Log("%s: %d answer(s) flipped", l.param, (int)d.size()); done[fn->script.data] = d;
        } else if (!on && it != done.end()) {
            for (int i : it->second) if (i < fn->script.num && fn->script.data[i] == 0x27) fn->script.data[i] = 0x28;
            done.erase(it);
        }
    }
}

// ---------------------------------------------------------------- health, needs, repair
void RestoreHealth(UObject* pawn) {
    if (!pawn) return;
    Ref p(pawn);
    for (int i = 0; i < 6; i++) { Call c(pawn, "Server_HealRandomLimb"); c.n("AmountToHeal", 200); c.run(); }
    if (p.num("CurrentHealth_Head") < 70) p.set("CurrentHealth_Head", 70);
    for (const char* l : { "CurrentHealth_Torso", "CurrentHealth_LeftArm", "CurrentHealth_RightArm", "CurrentHealth_LeftLeg", "CurrentHealth_RightLeg" })
        if (p.num(l) < 100) p.set(l, 100);
    Run(pawn, "OnRep_CurrentHealth");
}
static void Need(Ref p, UObject* o, const char* has, const char* cur, double v, const char* rep) {
    if (has && p.on(has)) p.set(has, 0);
    if (fabs(p.num(cur) - v) > 0.01) { p.set(cur, v); Run(o, rep); }
}
void RestoreNeeds(UObject* o) {
    if (!o) return;
    Ref p(o);
    Need(p, o, nullptr, "CurrentHunger", p.num("MaxHunger"), "OnRep_CurrentHunger");
    Need(p, o, nullptr, "CurrentThirst", p.num("MaxThirst"), "OnRep_CurrentThirst");
    Need(p, o, nullptr, "CurrentFatigue", 0, "OnRep_CurrentFatigue");
    Need(p, o, nullptr, "CurrentContinence", p.num("MaxContinence"), "OnRep_CurrentContinence");
    Need(p, o, nullptr, "CurrentRadiation", 0, "OnRep_CurrentRadiation");
    Need(p, o, nullptr, "CurrentStamina", p.num("MaxStamina"), "OnRep_CurrentStamina");
}
void Kill(UObject* o) { if (o && NeedHost()) { Ref(o).set("IsDead", 1); Run(o, "OnRep_IsDead"); } }
void Revive(UObject* o) {
    if (!o || !NeedHost()) return;
    Ref p(o);
    if (p.on("IsDead")) { p.set("IsDead", 0); Run(o, "OnRep_IsDead"); }
    RestoreHealth(o);
}
static bool HeldSlot(UObject* pawn, UObject*& inv, int& idx) {
    Ref s = Ref(pawn).sub("CurrentHotbarSlotSelected"); if (!s) return false;
    inv = s.obj("Inventory"); idx = (int)s.num("Index");
    return inv != nullptr;
}
static Ref HeldData(UObject* pawn) {
    UObject* inv; int i; if (!HeldSlot(pawn, inv, i)) return Ref();
    Arr a(Ref(inv), "CurrentInventory"); return i >= 0 && i < a.size() ? a.ref(i).sub("ChangeableData") : Ref();
}
static bool RepairSlot(UObject* pawn, UObject* inv, int i) {
    Arr a(Ref(inv), "CurrentInventory"); if (i < 0 || i >= a.size()) return false;
    Ref s = a.ref(i); if (s.sub("ItemDataTable").name("RowName").none()) return false;
    Ref d = s.sub("ChangeableData"); double cur = d.num("CurrentItemDurability"), mx = d.num("MaxItemDurability");
    if (mx <= 0 || cur >= mx) return false;
    Call c(pawn, "Request_RepairItem");
    c.ob("Inventory", inv).n("SlotIndex", i).n("DurabilityGainAmount", mx - cur).n("ConsumeItemToRepair", 0);
    return c.run();
}
int RepairHeld() {
    UObject *m = Me(), *inv; int i;
    if (!m || !HeldSlot(m, inv, i)) return -1;
    return RepairSlot(m, inv, i) ? 1 : 0;
}
static int RepairInv(UObject* pawn, const char* which) {
    UObject* inv = Ref(pawn).obj(which); if (!inv) return 0;
    int n = 0, c = Arr(Ref(inv), "CurrentInventory").size();
    for (int i = 0; i < c; i++) n += RepairSlot(pawn, inv, i);
    return n;
}
int RepairAll(UObject* pawn) {
    return pawn ? RepairInv(pawn, "CharacterEquipSlotInventory") + RepairInv(pawn, "CharacterHotbarInventory") + RepairInv(pawn, "CharacterInventory") : 0;
}

static UObject* Weapon(Ref p) {
    UObject* w = p.obj("ItemInHand_BP");
    return w && IsA(w, "Abiotic_Weapon_ParentBP_C") && !IsA(w, "Weapon_FishingRod_C") ? w : nullptr;
}
int RefillAmmo() {
    UObject* m = Me(); UObject* w = m ? Weapon(Ref(m)) : nullptr; if (!w) return -1;
    Ref wr(w), wd = wr.sub("ItemData").sub("WeaponData"); if (!wd || !wd.on("RequireAmmo")) return -1;
    double mag = wd.num("MagazineSize"); Ref sd = HeldData(m);
    if (!sd) return -1;
    if (sd.num("CurrentAmmoInMagazine") >= mag) return 0;
    sd.set("CurrentAmmoInMagazine", mag); wr.sub("ChangeableData").set("CurrentAmmoInMagazine", mag); wr.set("CurrentRoundsInMagazine", mag);
    return 1;
}
// Only tops up things that run on power; a water bottle stays a water bottle.
static int Charge(UObject* item, Ref slotData) {        // 1 charged, 0 already full, -1 does not run on power
    if (!item) return -1;
    Ref it(item), l = it.sub("ItemData").sub("LiquidData"); if (!l) return -1;
    double mx = l.num("MaxLiquid"); int kind = 0, did = 0; if (mx <= 0) return -1;
    Arr a(l, "AllowedLiquids"); if (!a.size()) return -1;
    for (int i = 0; i < a.size(); i++) { kind = *a.at(i); if (kind != 7 && kind != 12) return -1; }       // Energy, LaserEnergy
    for (Ref d : { it.sub("ChangeableData"), slotData }) {
        if (!d) continue;
        if (d.num("CurrentLiquid") != 7 && d.num("CurrentLiquid") != 12) d.set("CurrentLiquid", kind);
        if (d.num("LiquidLevel") < mx) { d.set("LiquidLevel", mx); did = 1; }
    }
    return did;
}
int ChargeHeld() {
    UObject* m = Me(); if (!m) return -1;
    int r = Charge(Ref(m).obj("ItemInHand_BP"), HeldData(m)); if (r > 0) Run(m, "RefreshHotbarState");
    return r;
}
static void ChargeGear(Ref p, UObject* o) {
    Charge(p.obj("ItemInHand_BP"), HeldData(o));
    UObject* inv = p.obj("CharacterEquipSlotInventory"); if (!inv) return;
    Arr a(Ref(inv), "CurrentInventory");
    static const struct { int i; const char* bp; } g[] = { { 0, "Gear_TorsoBP" }, { 1, "Gear_HelmetBP" }, { 2, "Gear_LegsBP" }, { 3, "Gear_BackpackBP" }, { 4, "Gear_ArmsBP" },
        { 5, "Gear_SuitBP" }, { 6, "Gear_HeadlampBP" }, { 7, "Gear_TrinketBP" }, { 8, "Gear_WristwatchBP" }, { 10, "Gear_ShieldBP" }, { 11, "Gear_Trinket2_BP" } };
    for (auto& e : g) if (e.i < a.size()) Charge(p.obj(e.bp), a.ref(e.i).sub("ChangeableData"));
}
static void ClearDebuffs(Ref p) {
    UObject* bc = p.obj("BuffComponent"); if (!bc) return;
    Arr a(Ref(bc), "CurrentBuffs");
    struct B { uint8_t row[16]; int limb; };
    std::vector<B> kill;
    for (int i = 0; i < a.size(); i++) {
        Ref b = a.ref(i), row = b.sub("BuffRow"); if (!row || row.st->size != 16) return;
        std::string n = Str(row.name("RowName")); if (n.compare(0, 6, "Debuff") || n == "Debuff_Underwater") continue;
        B k{}; memcpy(k.row, row.base, 16); k.limb = -1;
        for (const char* ln : { "Limb", "BodyLimb", "AffectedLimb" }) if (b.has(ln)) { k.limb = (int)b.num(ln); break; }
        kill.push_back(k);
    }
    for (auto& k : kill) {
        Call c(bc, "Server_RemoveBuff"); if (!c.f) return;
        if (void* d = c.p.ptr(c.arg(0), 16)) memcpy(d, k.row, 16);
        c.n(c.arg(1), 1);
        if (k.limb >= 0) c.n(c.arg(2), k.limb);
        c.run();
    }
}

// ---------------------------------------------------------------- toggles
static void SetNoClip(Ref p, bool on) {
    UObject *mv = Move(p), *cap = p.obj("CapsuleComponent"); if (!mv || !cap) return;
    Ref(mv).set("bCheatFlying", on);
    Call m(mv, "SetMovementMode"); m.n("NewMovementMode", on ? 5 : 1).n("NewCustomMode", 0); m.run();
    if (!on) Ref(mv).set("MaxFlySpeed", Defaults(mv).num("MaxFlySpeed"));
    for (int ch = 0; ch < 3; ch++) { Call c(cap, "SetCollisionResponseToChannel"); c.n("Channel", ch).n("NewResponse", on ? 0 : 2); c.run(); }
}
static void Weight(Ref p, UObject* o, bool unlimited) {
    static double saved = 0; const double huge = 999999;     // the class default is not the real limit, so remember the live one
    if (unlimited) {
        if (p.num("MaxInventoryWeight") >= huge) return;
        if (p.num("DefaultMaxInventoryWeight") < huge) saved = p.num("DefaultMaxInventoryWeight");
        p.set("DefaultMaxInventoryWeight", huge); p.set("MaxInventoryWeight", huge); Run(o, "OnRep_MaxInventoryWeight");
    } else if (saved > 0) { p.set("DefaultMaxInventoryWeight", saved); Run(o, "Refresh Current Max Carry Weight"); }
}
static void Recoil(Ref p, bool off) {
    static double saved = 0;
    UObject* t = p.obj("ControllerRecoilTimeline"); if (!t) return;
    Ref tl = Ref(t).sub("TheTimeline"); double len = tl.num("Length");
    if (off) { if (len > 0) saved = len; tl.set("Length", 0); }
    else if (saved > 0) tl.set("Length", saved);
}
static void InstantCraft(Ref p) {
    UObject* inv = p.obj("InventoryReference"); if (!inv) return;
    UObject* area = Ref(inv).obj("W_Inventory_CraftingArea"); if (!area) return;
    Ref s = Ref(area).sub("SelectedRecipe"); if (s) s.set("CraftDuration", 0.01);
}
static void InstantToilet(Ref p, UObject* o) {
    UObject* pc = PC(); if (!pc || !Ref(pc).on("MinigameActive")) return;
    double full = p.num("MaxContinence") - 1;
    if (p.num("CurrentContinence") < full) { p.set("CurrentContinence", full); Run(o, "OnRep_CurrentContinence"); }
    Call c(pc, "Request_ContinenceReduction"); c.n("SuccessLevel", 0); c.run();
}
typedef std::function<void(Ref, UObject*)> Fn;
static Toggle Make(const char* id, const char* label, Fn apply, Fn off = [](Ref, UObject*) {}) { return { id, label, false, false, apply, off }; }
static Toggle Flag(const char* id, const char* label, const char* var, int value) {     // a single game variable
    return Make(id, label, [=](Ref p, UObject*) { p.set(var, value); }, [=](Ref p, UObject*) { p.set(var, !value); });
}
static Toggle Meter(const char* id, const char* label, const char* has, const char* cur, const char* max, const char* rep) {   // a need that is switched off and topped up
    return Make(id, label, [=](Ref p, UObject* o) { Need(p, o, has, cur, max ? p.num(max) : 0, rep); }, [=](Ref p, UObject*) { p.set(has, 1); });
}
static Toggle Rule(const char* id, const char* label) {
    return Make(id, label, [=](Ref, UObject*) { Force(id, true); }, [=](Ref, UObject*) { Force(id, false); });
}
std::vector<Toggle>& All() {
    static std::vector<Toggle> t = {
        Make("god", "God Mode", [](Ref p, UObject* o) { if (!p.on("Invincible")) { p.set("Invincible", 1); RestoreHealth(o); } }, [](Ref p, UObject*) { p.set("Invincible", 0); }),
        Make("stamina", "Infinite Stamina", [](Ref p, UObject* o) { p.set("InfiniteStamina", 1); Need(p, o, nullptr, "CurrentStamina", p.num("MaxStamina"), "OnRep_CurrentStamina"); }, [](Ref p, UObject*) { p.set("InfiniteStamina", 0); }),
        Meter("hunger", "No Hunger", "HasHunger", "CurrentHunger", "MaxHunger", "OnRep_CurrentHunger"),
        Meter("thirst", "No Thirst", "HasThirst", "CurrentThirst", "MaxThirst", "OnRep_CurrentThirst"),
        Meter("fatigue", "No Fatigue", "HasFatigue", "CurrentFatigue", nullptr, "OnRep_CurrentFatigue"),
        Meter("toilet", "Never Need The Toilet", "HasContinence", "CurrentContinence", "MaxContinence", "OnRep_CurrentContinence"),
        Meter("rad", "No Radiation", "CanReceiveRadiation", "CurrentRadiation", nullptr, "OnRep_CurrentRadiation"),
        Meter("temp", "Perfect Temperature", "HasBodyTemperature", "CurrentBodyTemperature", "PreferredBodyTemperature", "OnRep_CurrentBodyTemperature"),
        Make("oxygen", "Infinite Oxygen", [](Ref p, UObject*) { p.set("DrownTime", 999999); }, [](Ref p, UObject* o) { p.set("DrownTime", Defaults(o).num("DrownTime")); }),
        Make("debuffs", "No Debuffs", [](Ref p, UObject*) { ClearDebuffs(p); }),
        Flag("fall", "No Fall Damage", "TakeFallDamage", 0),
        Flag("invisible", "Invisible To Enemies", "NPC_Targetable", 0),
        Flag("key", "Master Key", "HasMasterKey", 1),
        Make("noclip", "No Clip (fly through walls)", [](Ref p, UObject*) {
            UObject* m = Move(p); if (!m) return;
            if (!Ref(m).on("bCheatFlying") || Ref(m).num("MovementMode") != 5) SetNoClip(p, true);
            Ref(m).set("MaxFlySpeed", flySpeed); }, [](Ref p, UObject*) { SetNoClip(p, false); }),
        Rule("roll", "Infinite Crouch Roll"),
        Make("ammo", "Infinite Ammo", [](Ref p, UObject*) { RefillAmmo(); if (UObject* w = Weapon(p)) Ref(w).set("ConsumeAmmoOnFire", 0); }, [](Ref p, UObject*) { if (UObject* w = Weapon(p)) Ref(w).set("ConsumeAmmoOnFire", 1); }),
        Make("recoil", "No Recoil", [](Ref p, UObject*) { Recoil(p, true); }, [](Ref p, UObject*) { Recoil(p, false); }),
        Make("sway", "No Weapon Sway", [](Ref p, UObject*) { p.set("BaseGunSway_Multiplier", 0); p.set("ScopeSwaySpeed", 0); },
            [](Ref p, UObject* o) { Ref d = Defaults(o); p.set("BaseGunSway_Multiplier", d.num("BaseGunSway_Multiplier")); p.set("ScopeSwaySpeed", d.num("ScopeSwaySpeed")); }),
        Make("dura", "Infinite Durability", [](Ref, UObject* o) { RepairInv(o, "CharacterEquipSlotInventory"); RepairInv(o, "CharacterHotbarInventory"); }),
        Make("energy", "Infinite Laser & Battery Energy", [](Ref p, UObject* o) { ChargeGear(p, o); }),
        Make("heat", "No Jetpack Overheat", [](Ref p, UObject*) { UObject* b = p.obj("Gear_BackpackBP"); if (b && Ref(b).has("CurrentOverheatLevel")) Ref(b).set("CurrentOverheatLevel", 0); }),
        Make("weight", "Infinite Carry Weight", [](Ref p, UObject* o) { Weight(p, o, true); }, [](Ref p, UObject* o) { Weight(p, o, false); }),
        Flag("craft", "Free Crafting", "Debug_FreeCrafting", 1),
        Make("instant", "Instant Crafting", [](Ref p, UObject*) { InstantCraft(p); }),
        Make("build", "Build Anywhere", [](Ref, UObject*) { Force("build", true); Literals(true); }, [](Ref, UObject*) { Force("build", false); Literals(false); }),
        Make("poop", "Instant Toilet", [](Ref p, UObject* o) { InstantToilet(p, o); }),
        Rule("shore", "Instant Distant Shore"),
        Rule("power", "Power Sockets Always On"),
    };
    return t;
}
Toggle& T(const char* id) {
    for (auto& t : All()) if (!strcmp(t.id, id)) return t;
    static Toggle none = Make("", "?", [](Ref, UObject*) {}); Log("no toggle named %s", id); return none;
}

// ---------------------------------------------------------------- players
std::vector<Player> Players() {
    std::vector<Player> r; UObject* gs = GameState(); if (!gs) return r;
    UObject* me = Me(); Arr a(Ref(gs), "PlayerArray");
    for (int i = 0; i < a.size(); i++) if (UObject* s = a.obj(i)) {
        Player p; p.state = s; p.pawn = Ref(s).obj("PawnPrivate"); p.name = Ref(s).str("PlayerNamePrivate");
        if (p.pawn && !IsA(p.pawn, "Abiotic_PlayerCharacter_C")) p.pawn = nullptr;
        p.me = p.pawn && p.pawn == me;
        if (p.name.empty()) p.name = "Player " + std::to_string(i + 1);
        r.push_back(p);
    }
    return r;
}
static std::set<std::string> godFriends;
bool FriendGod(const std::string& n) { return godFriends.count(n) > 0; }
void SetFriendGod(const Player& p, bool on) {
    if (!NeedHost()) return;
    if (on) godFriends.insert(p.name);
    else { godFriends.erase(p.name); if (p.pawn) Ref(p.pawn).set("Invincible", 0); }
}

// ---------------------------------------------------------------- every tick
static void Multipliers(Ref p, UObject* o) {
    static double lWalk = 1, lSwim = 1, lGrav = 1, lJump = 1, jumpBase = 0;
    UObject* mv = Move(p);
    if (walkMult != 1 || lWalk != walkMult) {
        Ref d = Defaults(o);
        if (Host()) { p.set("BaseWalkSpeed", d.num("BaseWalkSpeed") * walkMult); p.set("BaseSprintSpeed", d.num("BaseSprintSpeed") * walkMult); }
        else p.set("CustomTimeDilation", walkMult);
        lWalk = walkMult;
    }
    if (swimMult != 1 || lSwim != swimMult) { p.set("GlobalSwimSpeedModifier", swimMult); lSwim = swimMult; }
    if (mv && (gravity != 1 || lGrav != gravity)) {
        p.set("DefaultGravityScale", gravity);
        if (Ref(mv).num("GravityScale") > 0) Ref(mv).set("GravityScale", gravity);
        lGrav = gravity;
    }
    if (jumpMult != 1 || lJump != jumpMult) {
        if (jumpBase <= 0) jumpBase = p.num("CurrentJumpHeight");
        if (fabs(p.num("CurrentJumpHeight") - jumpBase * jumpMult) > 0.5) { p.set("CurrentJumpHeight", jumpBase * jumpMult); Run(o, "OnRep_CurrentJumpHeight"); }
        lJump = jumpMult;
    }
}
// Passes "Press anything to begin" once the title has finished loading, the same way a key press does.
static void PassTitle(float dt) {
    static bool done = false; static float acc = 0, total = 0;
    if (done || !skipIntro) return;
    acc += dt; total += dt; if (acc < 0.25f) return; acc = 0;
    if (total > 180) { done = true; return; }
    UObject* m = FirstOf("W_MainMenu_Master_C"); if (!m) return;
    Ref r(m); if (r.on("HasStartedSplashFade")) { done = true; return; }
    UObject* press = r.obj("Splash_PressAnything"); if (!press) return;
    Call v(press, "IsVisible"); v.run(); if (!v.p.on("ReturnValue")) return;        // still loading
    done = true; Run(m, "FadeOutSplash"); Log("title screen passed");
}
static void TravelTick(float dt);
static void TravelStop();
void Tick(float dt) {
    UObject* me = Me();
    if (me == nullptr) PassTitle(dt);
    static bool inWorld = false;
    if ((me != nullptr) != inWorld) {
        inWorld = me != nullptr;
        Log(inWorld ? "entered a world" : "left the world");
        if (!me) { TravelStop(); T("noclip").on = T("noclip").was = false; jobs.clear(); }
    }
    if (!me) return;
    TravelTick(dt);
    if (!jobs.empty()) {
        for (int i = 0; i < 8 && !jobs.empty(); i++) { auto f = std::move(jobs.front()); jobs.pop_front(); f(); }
        if (jobs.empty()) ui::toast("Done");
    }
    Ref p(me);
    if (T("noclip").on && Focused()) {       // Space rises, Ctrl sinks
        double v = (GetAsyncKeyState(VK_SPACE) < 0) - (GetAsyncKeyState(VK_CONTROL) < 0);
        if (v != 0) { Call c(me, "AddMovementInput"); c.r("WorldDirection", Vec{ 0, 0, v }).n("ScaleValue", 1).n("bForce", 1); c.run(); }
    }
    static float acc = 0; acc += dt;
    if (acc < 0.25f) return;
    float step = acc; acc = 0;
    for (auto& t : All()) {
        if (t.on) { t.apply(p, me); t.was = true; }
        else if (t.was) { t.was = false; t.off(p, me); }
    }
    Multipliers(p, me);
    if (regen > 0) { Call c(me, "Server_HealRandomLimb"); c.n("AmountToHeal", regen * step); c.run(); Run(me, "OnRep_CurrentHealth"); }
    if (!godFriends.empty() && Host())
        for (auto& f : Players()) if (f.pawn && !f.me && FriendGod(f.name) && !Ref(f.pawn).on("Invincible")) { Ref(f.pawn).set("Invincible", 1); RestoreHealth(f.pawn); }
}
void SetGameSpeed() {
    if (!NeedHost()) return;
    Call c(Find("/Script/Engine.Default__GameplayStatics"), "SetGlobalTimeDilation");
    c.ob("WorldContextObject", Me()).n("TimeDilation", gameSpeed); c.run();
}
void SetMoney(UObject* o, double v) { if (!o) return; Call c(o, "Request_ModifyMoney"); c.n("MoneyToAdd", v - Ref(o).num("CurrentMoney")); c.run(); }

// ---------------------------------------------------------------- teleport
bool Teleport(UObject* o, Vec to, Rot r) {
    if (!o) return false;
    Call c(o, "TeleportPlayer");
    c.r("DestLocation", to).r("DestRotation", r).n("Force", 1).n("SkipAdjustment", 0).n("ExitChairs", 1); c.run();
    return c.p.on("ReturnValue");
}
bool TeleportTo(UObject* o, UObject* t) {
    if (!o || !t || !NeedHost()) return false;
    Vec v = Loc(t); Call f(t, "GetActorForwardVector"); f.run(); Vec d = f.p.get<Vec>("ReturnValue");
    return Teleport(o, { v.x + d.x * 100, v.y + d.y * 100, v.z + 20 });
}
void TeleportForward(double m) {
    UObject* o = Me(); if (!o) return;
    Vec v = Loc(o), d = Dir(View(), false);
    Teleport(o, { v.x + d.x * m * 100, v.y + d.y * m * 100, v.z + d.z * m * 100 + 20 });
}
static std::string Level() { UObject* pc = PC(); return pc ? Ref(pc).str("ActiveLevelName") : ""; }
static void StreamIn(const std::string& level);
bool Goto(const Spot& s) {
    UObject *pc = PC(), *me = Me(); if (!pc || !me) return false;
    if (!s.level.empty() && Level() != s.level) {       // stream the destination in first
        StreamIn(s.level);
    }
    bool ok = Teleport(me, s.v);
    if (ok) { Call c(pc, "SetControlRotation"); c.r("NewRotation", Rot{ 0, s.yaw, 0 }); c.run(); }
    ui::toast(ok ? "Teleported to " + s.name : "The game refused that teleport", ok);
    return ok;
}
// Areas and their entrance portals come from the game's own level table, so new ones appear by themselves.
static const char* kPortal = "BP_Teleporter_ParentBP_C";
const std::vector<Area>& Areas() {
    static std::vector<Area> v; if (!v.empty()) return v;
    UObject* t = Load("/Game/Blueprints/DataTables/Environment/DT_Levels.DT_Levels"); UStruct* st = RowStruct(t); if (!st) return v;
    // sectors of the main map have no entrance of their own; these ones have portals inside
    static const std::set<std::string> inside = { "Facility_MFWest", "Facility_MFMines", "Facility_MFMaggot", "Facility_Pens", "Facility_Security", "Facility_Fracture" };
    std::map<std::string, int> names;
    for (auto& r : Rows(t)) {
        Ref d(st, r.data); Area a; a.name = TextToString(d, "SectorName");
        if (auto* path = (uint8_t*)d.ptr("Level")) a.level = Str(*(FName*)(path + 16));        // TSoftObjectPtr: weak pointer, package, asset
        FName door = d.name("EntranceTeleporter"); if (!door.none()) a.portal = Str(door);
        if (a.level.empty() || a.level == "None" || a.level == "V_Dummy" || (a.portal.empty() && !inside.count(a.level))) continue;
        if (a.name.empty()) a.name = Str(r.name);
        a.row = Str(r.name); names[a.name]++; v.push_back(a);
    }
    for (auto& a : v) if (names[a.name] > 1) a.name += " (" + a.row + ")";
    std::sort(v.begin(), v.end(), [](const Area& a, const Area& b) { return a.name < b.name; });
    Log("area list: %d areas", (int)v.size());
    return v;
}
static struct { bool on = false, landed = false; Area to; Vec at; float waited = 0, next = 0; } trip;
static void StreamIn(const std::string& level) {
    Call c(Find("/Script/AbioticFactor.Default__LevelStreamingCustom"), "LoadStreamLevel");
    c.ob("WorldContextObject", PC()).s("LevelName", level).n("bMakeVisibleAfterLoad", 1).n("bShouldBlockOnLoad", 0); c.run();
}
static UObject* Arrival(const Area& a) {
    for (UObject* o : AllOf(kPortal)) {
        if (!a.portal.empty()) { if (Ref(o).name("MyTeleporterID") == Name(a.portal.c_str())) return o; }
        else if (o->outer && o->outer->outer && Str(o->outer->outer->name) == a.level) return o;       // actor > level > map
    }
    return nullptr;
}
void TravelTo(const Area& a) {
    if (!Me()) return;
    trip.on = true; trip.landed = false; trip.to = a; trip.waited = trip.next = 0;
    if (Level() != a.level) StreamIn(a.level);
    ui::toast("Opening " + a.name + "...");
}
static void TravelStop() { trip.on = false; }
static void TravelTick(float dt) {          // waits for the area to load, then steps out of its portal
    if (!trip.on) return;
    trip.waited += dt; if (trip.waited < trip.next) return; trip.next = trip.waited + 0.5f;
    if (trip.landed) {                      // the game takes you back out of places you are not allowed into
        trip.on = false;
        if (Dist(Loc(Me()), trip.at) > 5000) ui::toast("The game sent you back: " + trip.to.name + " may need a DLC", false);
        else ui::toast("Teleported to " + trip.to.name);
        return;
    }
    UObject* door = Arrival(trip.to); UObject* out = door ? Ref(door).obj("ExitPoint") : nullptr;
    if (out) {
        Call c(out, "K2_GetComponentLocation"); c.run(); Vec v = c.p.get<Vec>("ReturnValue"); v.z += 20;
        const bool placed = fabs(v.x) > 1 || fabs(v.y) > 1;      // at the origin until its area is in position
        Call r(out, "K2_GetComponentRotation"); r.run(); const double yaw = r.p.get<Rot>("ReturnValue").yaw;
        if (placed && Teleport(Me(), v)) {
            Call f(PC(), "SetControlRotation"); f.r("NewRotation", Rot{ 0, yaw, 0 }); f.run();
            trip.landed = true; trip.at = v; trip.next = trip.waited + 1.5f; return;
        }
    }
    if (trip.waited > 20) { trip.on = false; ui::toast("Could not reach " + trip.to.name, false); }
}
std::vector<Spot>& Spots() {
    static std::vector<Spot> s; static bool loaded = false;
    if (!loaded) {
        loaded = true; std::ifstream f(g_dir + L"\\spots.txt"); std::string l;
        while (std::getline(f, l)) {
            std::stringstream ss(l); Spot p;
            if (std::getline(ss, p.name, '|') && std::getline(ss, p.level, '|') && (ss >> p.v.x >> p.v.y >> p.v.z >> p.yaw)) s.push_back(p);
        }
    }
    return s;
}
static void StoreSpots() {
    std::ofstream f(g_dir + L"\\spots.txt");
    for (auto& s : Spots()) f << s.name << '|' << s.level << '|' << (long long)s.v.x << ' ' << (long long)s.v.y << ' ' << (long long)s.v.z << ' ' << s.yaw << "\n";
}
bool SaveSpot() {
    UObject* me = Me(); if (!me) return false;
    Vec v = Loc(me); v.z += 20; int n = 1; auto& s = Spots();
    for (auto& e : s) if (!e.name.compare(0, 5, "Spot ")) n = (std::max)(n, atoi(e.name.c_str() + 5) + 1);
    s.push_back({ "Spot " + std::to_string(n), Level(), v, View().yaw }); StoreSpots();
    return true;
}

void DeleteSpot(const std::string& name) {
    auto& s = Spots(); s.erase(std::remove_if(s.begin(), s.end(), [&](const Spot& p) { return p.name == name; }), s.end()); StoreSpots();
}

// ---------------------------------------------------------------- items
static const char* kItemTable = "/Game/Blueprints/Items/ItemTable_Global.ItemTable_Global";
static const struct { const char *label, *table; } cats[] = {
    { "Weapons", "Weapons" }, { "Gear & Armor", "Gear" }, { "Food & Gibs", "FoodAndGibs" }, { "Materials & Pickups", "Pickups" }, { "Craftables", "Craftables" },
    { "Furniture & Deployables", "Deployables" }, { "Small Deployables", "Deployables_Small" }, { "Crafting Benches", "Deployables_CraftingBenches" },
    { "Plants & Seeds", "Plants" }, { "Pets", "Pets" }, { "Other", nullptr } };
static const int nCats = (int)(sizeof cats / sizeof *cats);
const std::vector<std::string>& ItemCats() { static std::vector<std::string> v; if (v.empty()) for (auto& c : cats) v.push_back(c.label); return v; }
const std::vector<ItemInfo>& Items() {
    static std::vector<ItemInfo> v; if (!v.empty()) return v;
    UObject* t = Load(kItemTable); UStruct* st = RowStruct(t); if (!st) { Log("item table not found"); return v; }
    std::unordered_map<std::string, int> where; std::map<std::string, int> names;
    for (int i = 0; i < nCats - 1; i++) {
        std::string n = std::string("ItemTable_") + cats[i].table;
        for (auto& r : Rows(Load(("/Game/Blueprints/Items/" + n + "." + n).c_str()))) where[Str(r.name)] = i;
    }
    for (auto& r : Rows(t)) {
        if (!r.data) continue;
        Ref d(st, r.data); ItemInfo it;
        it.row = Str(r.name); it.label = TextToString(d, "ItemName"); if (it.label.empty()) it.label = it.row;
        it.stack = (std::max)(1, (int)d.num("StackSize"));
        auto w = where.find(it.row); it.cat = w == where.end() ? nCats - 1 : w->second;
        names[it.label]++; v.push_back(it);
    }
    for (auto& it : v) {
        if (names[it.label] > 1) it.label += " (" + it.row + ")";
        it.key = it.label + " " + it.row; for (auto& c : it.key) c = (char)tolower((unsigned char)c);
    }
    std::sort(v.begin(), v.end(), [](const ItemInfo& a, const ItemInfo& b) { return a.key < b.key; });
    Log("item list: %d items", (int)v.size());
    return v;
}
int GiveItem(UObject* pawn, const ItemInfo& it, int count) {
    if (!pawn || !NeedHost()) return count;
    UObject* t = Load(kItemTable); UStruct* st = RowStruct(t); FName row = Name(it.row.c_str()); uint8_t* data = nullptr;
    for (auto& r : Rows(t)) if (r.name == row) { data = r.data; break; }
    UObject* lib = Load("/Game/Blueprints/Libraries/ItemFunctionLibrary.Default__ItemFunctionLibrary_C");
    if (!data || !lib) { Log("cannot give %s", it.row.c_str()); return count; }
    while (count > 0) {
        int n = (std::min)(count, it.stack);
        // the game's own helper fills in durability, ammo, liquid and a fresh item id
        Call mk(lib, "CreateDefaultChangeableData");
        void* dst = mk.p.ptr("ItemStruct", st->size); if (!dst) return count;
        memcpy(dst, data, st->size); mk.n("Stack", n).ob("__WorldContext", pawn); mk.run();
        Ref made = mk.p.sub("ReturnValue"); if (!made) return count;
        Call give(pawn, "TryPickupItemAndFindBestSlotForIt"); if (!give.p.sub("ItemRow").setName("RowName", row)) return count;
        void* cd = give.p.ptr("ChangeableData", made.st->size); if (!cd) return count;
        memcpy(cd, made.base, made.st->size); give.run();
        bool whole = give.p.on("PickedUpEntireStack"); int left = (int)give.p.num("NumberOfItemsLeftOver");
        Log("give %s x%d: whole=%d left=%d", it.row.c_str(), n, whole, left);
        if (!whole) return count - n + (left > 0 ? left : n);
        count -= n;
    }
    return 0;
}

// ---------------------------------------------------------------- skills and unlocks
const std::vector<Skill> Skills = { { 1, "Sprinting" }, { 15, "Strength" }, { 16, "Throwing" }, { 4, "Sneaking" }, { 6, "Blunt Melee" }, { 5, "Sharp Melee" }, { 2, "Accuracy" }, { 3, "Reloading" },
    { 14, "Fortitude" }, { 8, "Crafting" }, { 9, "Construction" }, { 10, "First Aid" }, { 12, "Cooking" }, { 11, "Agriculture" }, { 7, "Fishing" } };
static UObject* Prog(UObject* o) { return o ? Ref(o).obj("CharacterProgressionComponent") : nullptr; }
void AddXP(UObject* o, int s, double xp) { if (!NeedHost()) return; Call c(Prog(o), "Server_AddXPToSkill"); c.n("Skill", s).n("XPToAdd", xp).n("IgnoreModifiers", 1); c.run(); }
void ClearXP(UObject* o, int s) { if (!NeedHost()) return; Call c(Prog(o), "Server_RemoveAllXPFromSkill"); c.n("Skill", s); c.run(); }
void MaxSkills(UObject* o) { if (!NeedHost()) return; Call c(Prog(o), "Server_SetMaxLevelForAllSkills"); c.n("MaxLevel", 20); c.run(); }
void ResetSkills(UObject* o) { Call c(Prog(o), "Request_ResetAllSkills"); c.run(); }
void UnlockRecipes() {
    if (!NeedHost()) return;
    static const char* path = "/Game/Blueprints/DataTables/DT_Recipes.DT_Recipes"; int n = 0;
    for (auto& r : Rows(Load(path))) {
        FName row = r.name; n++;
        Later([row] {
            // the game's own converters build the "any recipe" reference this call wants
            Call mk(Find("/Script/AbioticFactor.Default__RecipeHandleFunctionLibrary"), "MakeRecipeRowHandle"); if (!mk.f) return;
            mk.nm(mk.arg(0), row).run(); Ref h = mk.p.sub("ReturnValue");
            Call any(Find("/Script/AbioticFactor.Default__AnyRecipeHandleFunctionLibrary"), "Conv_RecipeToAnyRecipe"); if (!any.f || !h) return;
            void* in = any.p.ptr(any.arg(0), h.st->size); if (!in) return;
            memcpy(in, h.base, h.st->size); any.run(); Ref r = any.p.sub("ReturnValue");
            Call c(Prog(Me()), "Server_TryUnlockRecipe"); if (!c.f || !r) return;
            void* dst = c.p.ptr("RecipeRowName", r.st->size); if (!dst) return;
            memcpy(dst, r.base, r.st->size); c.run();
        });
    }
    ui::toast("Unlocking " + std::to_string(n) + " recipes...");
}
void UnlockJournal() {
    int n = 0;
    for (auto& r : Rows(Load("/Game/Blueprints/DataTables/DT_Compendium.DT_Compendium"))) {
        FName row = r.name; n++;
        Later([row] { for (int k = 0; k < 4; k++) { Call c(Prog(Me()), "Request_UnlockCompendiumSection"); c.nm("CompendiumRow", row).n("UnlockType", k); c.run(); } });
    }
    ui::toast("Unlocking " + std::to_string(n) + " journal entries...");
}
void GrowPlants() {
    if (!NeedHost()) return;
    int n = 0;
    for (UObject* o : AllOf("FarmingPlot_BP_C")) {
        Call h(o, "HasPlant"); h.run(); if (!h.p.on("ReturnValue")) continue;
        Call a(o, "SetCurrentGrowthProgress"); a.n("NewProgress", Ref(o).num("PlantGrowthStageMax")); a.run();
        Call b(o, "SetCurrentGrowthStage"); b.n("NewGrowthStage", 4).n("SkipSave", 0); b.run(); n++;
    }
    ui::toast(std::to_string(n) + " plants grown", n > 0);
}

// ---------------------------------------------------------------- world
void SetTime(int h) {
    if (!NeedHost()) return;
    UObject* d = DayNight(); if (!d) { ui::toast("No day/night clock here", false); return; }
    Ref r(d); double t = h * 3600.0 + 10;
    r.set("CurrentTimeInSeconds", t); Run(d, "OnRep_CurrentTimeInSeconds");
    bool day = t < r.num("NightfallStartHour") * 3600 && t >= r.num("MorningStartHour") * 3600;
    if (r.on("IsNight") == day) { r.set("IsNight", !day); Run(d, "OnRep_IsNight"); }
    ui::toast("Time set to " + std::to_string(h) + ":00");
}
void Weather(const char* row) {
    if (!NeedHost()) return;
    UObject* d = DayNight(); if (!d) return;
    Call c(d, "TriggerWeatherEvent"); if (!c.f) return;
    Ref h = c.p.sub("EventRow");
    if (h.has("DataTable")) h.setObj("DataTable", Load("/Game/Blueprints/DataTables/DT_WeatherEvents.DT_WeatherEvents"));
    h.setName("RowName", *row ? Name(row) : FName{}); c.run();
    ui::toast(*row ? std::string("Weather: ") + row : "Weather cleared");
}
void NextWeather(const char* row) {
    if (!NeedHost()) return;
    UObject* d = DayNight(); if (!d) return;
    Ref(d).set("RequiredDaysBetweenWeather", 0);
    Ref(d).sub("Weather_RequestByPlayer").setName("RowName", *row ? Name(row) : FName{});
    ui::toast(std::string("Tomorrow's weather: ") + (*row ? row : "clear"));
}
void KillEnemies(bool loot) {
    if (!NeedHost()) return;
    int n = 0;
    for (UObject* o : AllOf("NPC_Base_ParentBP_C")) {
        if (!Valid(o)) continue;
        Ref r(o); if (r.on("IsDead") || r.on("Invincible") || r.on("IsDisabled") || r.num("Faction") <= 0) continue;
        r.set("IsDead", 1); Run(o, "OnRep_IsDead");
        if (loot && Valid(o)) Run(o, "DropLoot");
        n++;
    }
    ui::toast(std::to_string(n) + " enemies killed");
}
void RespawnEnemies() {
    if (!NeedHost()) return;
    int n = 0;
    for (UObject* o : AllOf("Abiotic_NPCSpawn_ParentBP_C")) {
        n++;
        Later([o] {
            if (!Valid(o) || !IsA(o, "Abiotic_NPCSpawn_ParentBP_C")) return;
            Call c(o, "TrySpawnNPCNew"); c.n("IsNight", Ref(o).num("AllowableSpawnHours") == 2).n("ForceSuccessByTrigger", 1).n("CheckOnlyNoSpawn", 0); c.run();
        });
    }
    ui::toast("Waking " + std::to_string(n) + " spawn points...");
}
void Vacuum(double m) {
    UObject* me = Me(); if (!me || !NeedHost()) return;
    Vec a = Loc(me); int n = 0;
    for (UObject* o : AllOf("Abiotic_Item_Dropped_C")) {
        if (!Valid(o) || Ref(o).on("HasBeenPickedUp") || Dist(a, Loc(o)) > m * 100) continue;
        Ref src = Ref(o).sub("ItemDataRow"), cd = Ref(o).sub("ChangeableData");
        Call c(me, "TryPickupItemAndFindBestSlotForIt"); if (!c.f || !src || !cd) return;
        void *x = c.p.ptr("ItemRow", src.st->size), *y = c.p.ptr("ChangeableData", cd.st->size); if (!x || !y) return;
        memcpy(x, src.base, src.st->size); memcpy(y, cd.base, cd.st->size); c.run();
        if (c.p.on("PickedUpEntireStack")) { Run(o, "K2_DestroyActor"); n++; }
    }
    ui::toast(std::to_string(n) + " items picked up");
}
void DestroyDrops() {
    if (!NeedHost()) return;
    int n = 0;
    for (UObject* o : AllOf("Abiotic_Item_Dropped_C")) if (Valid(o) && !Ref(o).on("HasBeenPickedUp")) { Run(o, "K2_DestroyActor"); n++; }
    ui::toast(std::to_string(n) + " dropped items destroyed");
}
void ResetPortals() { if (NeedHost()) { Run(GameInstance(), "ResetVignettes"); ui::toast("Portal worlds reset"); } }
void DeleteAimed() {
    UObject *me = Me(), *pc = PC(); if (!me || !pc || !NeedHost()) return;
    UObject* cm = Ref(pc).obj("PlayerCameraManager"); if (!cm) return;
    Call l(cm, "GetCameraLocation"); l.run(); Vec a = l.p.get<Vec>("ReturnValue"), d = Dir(View(), false);
    Call c(Find("/Script/Engine.Default__KismetSystemLibrary"), "LineTraceSingle");
    c.ob("WorldContextObject", me).r("Start", a).r("End", Vec{ a.x + d.x * 1000, a.y + d.y * 1000, a.z + d.z * 1000 }).n("TraceChannel", 3).n("bIgnoreSelf", 1); c.run();
    UObject* hit = nullptr;
    if (c.p.on("ReturnValue")) {
        Call b(Find("/Script/Engine.Default__GameplayStatics"), "BreakHitResult"); Ref h = c.p.sub("OutHit");
        void* p = h ? b.p.ptr("Hit", h.st->size) : nullptr;
        if (p) { memcpy(p, h.base, h.st->size); b.run(); hit = b.p.obj("HitActor"); }
    }
    if (!hit || IsA(hit, "Abiotic_PlayerCharacter_C")) { ui::toast("Nothing within 10 m of your crosshair", false); return; }
    std::string n = ClassName(hit); Run(hit, "K2_DestroyActor"); ui::toast("Deleted " + n);
}
static UObject* EntityDir(bool k) {           // one shares the other's base class, so match the exact name
    for (UObject* o : AllOf("LeyakDirectorComponent_C")) if (ClassName(o) == (k ? "KrasueDirectorComponent_C" : "LeyakDirectorComponent_C")) return o;
    return k ? FirstOf("KrasueDirectorComponent_C") : nullptr;
}
void TrapEntity(bool k) {
    if (!NeedHost()) return;
    UObject* dir = EntityDir(k); FName who = Name(k ? "Krasue" : "Leyak"); auto all = AllOf("Deployed_LeyakContainment_C");
    for (UObject* o : all) if (Ref(o).name("ContainsLeyak") == who) { ui::toast("Already contained", false); return; }
    for (UObject* o : all) {
        Ref r(o); if (!dir || r.on("DeployableDestroyed") || !r.name("ContainsLeyak").none()) continue;
        Call s(o, "ServerUpdateStabilityLevel"); s.n("Value", r.num("MaxStability")).nm("RowName", Name(k ? "food_milk" : "food_greyeb")); s.run();
        Call t(o, "TrapLeyak"); t.nm("LeyakRowName", who); t.run();
        Call i(dir, "SetLeyakContainmentID"); i.s("NewID", r.str("SpawnedAssetID")); i.run();
        ui::toast(std::string(k ? "Krasue" : "Leyak") + " trapped"); return;
    }
    ui::toast("Build an empty Containment Unit first", false);
}
void FreeEntity(bool k) {
    if (!NeedHost()) return;
    UObject* dir = EntityDir(k); FName who = Name(k ? "Krasue" : "Leyak");
    for (UObject* o : AllOf("Deployed_LeyakContainment_C")) if (dir && Ref(o).name("ContainsLeyak") == who) {
        Run(o, "Free Leyak"); Call i(dir, "SetLeyakContainmentID"); i.s("NewID", ""); i.run(); ui::toast("Released"); return;
    }
    ui::toast("Not contained", false);
}
bool Spawn(const char* path, const std::string& name) {
    UObject* me = Me(); if (!me || !NeedHost()) return false;
    UObject *cls = Load(path), *gs = Find("/Script/Engine.Default__GameplayStatics");
    if (!cls || !gs) { ui::toast("Could not load " + name, false); return false; }
    Rot v = View(); Vec a = Loc(me), d = Dir(v, true); double h = (v.yaw + 180) * 3.14159265 / 360;      // facing the player
    struct Xf { double q[4], t[4], s[4]; } x{ { 0, 0, sin(h), cos(h) }, { a.x + d.x * 400, a.y + d.y * 400, a.z + 60, 0 }, { 1, 1, 1, 0 } };
    Call b(gs, "BeginDeferredActorSpawnFromClass");
    b.ob("WorldContextObject", me).ob("ActorClass", cls).r("SpawnTransform", x).n("CollisionHandlingOverride", 2); b.run();
    UObject* act = b.p.obj("ReturnValue"); if (!act) { ui::toast("The game refused to spawn " + name, false); return false; }
    Call f(gs, "FinishSpawningActor"); f.ob("Actor", act).r("SpawnTransform", x); f.run();
    ui::toast("Spawned " + name); return true;
}

// ---------------------------------------------------------------- settings file
static std::vector<std::pair<const char*, double*>> Nums() {
    return { { "walk", &walkMult }, { "swim", &swimMult }, { "gravity", &gravity }, { "jump", &jumpMult }, { "fly", &flySpeed }, { "regen", &regen } };
}
static std::string saved;                // what the file holds now
static std::string Serialize() {
    std::ostringstream f;
    f << "menuX=" << ui::look.x << "\nmenuY=" << ui::look.y << "\nscale=" << ui::look.size << "\ncolour=" << ui::look.accent.r << ' ' << ui::look.accent.g << ' ' << ui::look.accent.b << "\nskipIntro=" << skipIntro << "\n";
    for (auto& n : Nums()) f << n.first << '=' << *n.second << "\n";
    for (auto& t : All()) if (strcmp(t.id, "noclip")) f << "cheat." << t.id << '=' << t.on << "\n";      // never start a session flying through the floor
    return f.str();
}
void AutoSave() {
    static ULONGLONG next = 0; ULONGLONG t = GetTickCount64(); if (t < next) return;
    next = t + 1000;
    std::string now = Serialize(); if (now == saved) return;
    std::wstring tmp = g_dir + L"\\settings.tmp", path = g_dir + L"\\settings.ini";
    { std::ofstream f(tmp); f << now; if (!f.flush()) return; }
    if (MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) saved = now;        // never leaves a half-written file
}
void CheatsOff() {
    for (auto& t : All()) t.on = false;
    walkMult = swimMult = jumpMult = gravity = 1; regen = 0; godFriends.clear();
    if (gameSpeed != 1) { gameSpeed = 1; if (Host()) SetGameSpeed(); }
}
void ResetSettings() {
    CheatsOff(); flySpeed = 1200; skipIntro = true;
    ui::look = ui::Look();
}
void LoadSettings() {
    std::ifstream f(g_dir + L"\\settings.ini"); std::string l;
    while (std::getline(f, l)) {
        size_t e = l.find('='); if (e == std::string::npos) continue;
        std::string k = l.substr(0, e), v = l.substr(e + 1); double d = atof(v.c_str());
        if (k == "menuX") ui::look.x = (float)d;
        else if (k == "menuY") ui::look.y = (float)d;
        else if (k == "scale") { if (d > 0.3) ui::look.size = (float)d; }
        else if (k == "skipIntro") skipIntro = d != 0;
        else if (k == "colour") sscanf_s(v.c_str(), "%d %d %d", &ui::look.accent.r, &ui::look.accent.g, &ui::look.accent.b);
        else if (!k.compare(0, 6, "cheat.")) { for (auto& t : All()) if (k.substr(6) == t.id) t.on = d != 0; }
        else for (auto& n : Nums()) if (k == n.first) *n.second = d;
    }
    saved = Serialize();
}
}
