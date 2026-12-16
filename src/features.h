// Copyright (c) 2026 Wahkah. All rights reserved. See LICENSE.txt.
//
// Cheat features for Abiotic Factor.
#pragma once
#include "ue.h"
#include <functional>
#include <string>
#include <vector>

namespace feat {
extern ue::UObject* viewport;           // set by the tick hook
ue::UObject* PC();
ue::UObject* Me();                      // my character, null when not in a world
bool Host();                            // true in single player and when hosting

struct Toggle {
    const char *id, *label; bool on, was;
    std::function<void(ue::Ref, ue::UObject*)> apply, off;
};
Toggle& T(const char* id);
std::vector<Toggle>& All();
extern bool skipIntro;                  // read by main.cpp at the next start
extern double walkMult, swimMult, gravity, jumpMult, flySpeed, regen, gameSpeed;

struct Player { ue::UObject *state = nullptr, *pawn = nullptr; std::string name; bool me = false; };
std::vector<Player> Players();
bool FriendGod(const std::string& name);
void SetFriendGod(const Player& p, bool on);

void Tick(float dt);                    // once per game tick
void Abort();                           // drop queued work after a fault
void Later(std::function<void()> f);    // run on a following tick, a few per tick

void RestoreHealth(ue::UObject* pawn);
void RestoreNeeds(ue::UObject* pawn);
void Kill(ue::UObject* pawn);
void Revive(ue::UObject* pawn);
int RepairHeld();                       // 1 repaired, 0 nothing to repair, -1 no item
int RepairAll(ue::UObject* pawn);
int RefillAmmo();                       // 1 filled, 0 already full, -1 not a gun that uses ammo
int ChargeHeld();                       // laser and battery items: 1 charged, 0 full, -1 does not use power
void SetMoney(ue::UObject* pawn, double v);

bool Teleport(ue::UObject* pawn, ue::Vec to, ue::Rot r = {});
bool TeleportTo(ue::UObject* pawn, ue::UObject* target);
void TeleportForward(double meters);
struct Spot { std::string name, level; ue::Vec v; double yaw = 0; };
bool Goto(const Spot& s);
struct Area { std::string name, level, portal, row; };    // from the game's own level table
const std::vector<Area>& Areas();
void TravelTo(const Area& a);
std::vector<Spot>& Spots();
bool SaveSpot();
void DeleteSpot(const std::string& name);

struct ItemInfo { std::string label, row, key; int cat = 0, stack = 1; };
const std::vector<std::string>& ItemCats();
const std::vector<ItemInfo>& Items();
int GiveItem(ue::UObject* pawn, const ItemInfo& it, int count);      // returns how many did not fit

struct Skill { int id; const char* name; };
extern const std::vector<Skill> Skills;
void AddXP(ue::UObject* pawn, int skill, double xp);
void ClearXP(ue::UObject* pawn, int skill);
void MaxSkills(ue::UObject* pawn);
void ResetSkills(ue::UObject* pawn);
void UnlockRecipes();
void UnlockJournal();
void GrowPlants();

void SetTime(int hour);
void Weather(const char* row);
void NextWeather(const char* row);
void KillEnemies(bool loot);
void RespawnEnemies();
void Vacuum(double meters);
void DestroyDrops();
void ResetPortals();
void DeleteAimed();
void TrapEntity(bool krasue);
void FreeEntity(bool krasue);
bool Spawn(const char* path, const std::string& name);
void SetGameSpeed();

void AutoSave();                        // writes settings.ini when something changed
void CheatsOff();
void ResetSettings();
void LoadSettings();
}
