#include "nhc/features.h"

#include <atomic>

namespace nhc {

// eWeaponType ids of GTA SA (1-46).
const std::vector<CatalogItem>& WeaponCatalog() {
    static const std::vector<CatalogItem> v = {
        {1, "Brass Knuckles", 1}, {2, "Golf Club", 1}, {3, "Nightstick", 1}, {4, "Knife", 1},
        {5, "Baseball Bat", 1}, {6, "Shovel", 1}, {7, "Pool Cue", 1}, {8, "Katana", 1}, {9, "Chainsaw", 1},
        {14, "Flowers", 1}, {15, "Cane", 1},
        {16, "Grenade", 25}, {17, "Tear Gas", 25}, {18, "Molotov Cocktail", 25},
        {22, "Pistol", 150}, {23, "Silenced Pistol", 150}, {24, "Desert Eagle", 100},
        {25, "Shotgun", 60}, {26, "Sawn-Off Shotgun", 60}, {27, "Combat Shotgun", 60},
        {28, "Micro SMG", 300}, {29, "MP5", 300}, {30, "AK-47", 300}, {31, "M4", 300}, {32, "Tec-9", 300},
        {33, "Country Rifle", 50}, {34, "Sniper Rifle", 50},
        {35, "RPG", 10}, {36, "HS Rocket", 10}, {37, "Flamethrower", 500}, {38, "Minigun", 1000},
        {39, "Satchel Charge", 10}, {40, "Detonator", 1},
        {41, "Spraycan", 500}, {42, "Fire Extinguisher", 500}, {43, "Camera", 50},
        {44, "Night Vision", 1}, {45, "Thermal Vision", 1}, {46, "Parachute", 1},
    };
    return v;
}

namespace weapons {
namespace {
std::atomic<bool> g_infiniteAmmo{false};          // menu's requested state
std::atomic<bool> g_infiniteAmmoApplied{false};   // whether this plugin turned the native flag on
}

void SetInfiniteAmmo(bool on) { g_infiniteAmmo = on; }
bool InfiniteAmmo() { return g_infiniteAmmo; }
bool InfiniteAmmoApplied() { return g_infiniteAmmoApplied; }
void ResetInfiniteAmmoState() {
    g_infiniteAmmo = false;
    g_infiniteAmmoApplied = false;
}

void SyncInfiniteAmmo(const GameApi& api, std::string& msg) {
    if (!api.CheatAmmoActive) return;
    if (g_infiniteAmmo.load()) {
        // CWeapon::Fire and CWeapon::FireFromCar both skip ammo decrement while AMMO_CHEAT is active.
        // Re-assert every frame: ResetCheats() or another script may clear the game's array.
        if (*api.CheatAmmoActive == 0) {
            *api.CheatAmmoActive = 1;
            msg = "Infinite Ammo ON (native FULLCLIP ammo flag set)";
        }
        g_infiniteAmmoApplied = true;
    } else if (g_infiniteAmmoApplied.load()) {
        // Only clear a flag that this plugin enabled. A FULLCLIP flag already active before the
        // menu touched it remains owned by the game/player when the NHC toggle is OFF.
        if (*api.CheatAmmoActive != 0) *api.CheatAmmoActive = 0;
        g_infiniteAmmoApplied = false;
        msg = "Infinite Ammo OFF (native FULLCLIP ammo flag cleared)";
    }
}

bool GiveNow(const GameApi& api, int weapon, int ammo, std::string& msg) {
    bool known = false;
    for (const CatalogItem& it : WeaponCatalog())
        if (it.id == weapon) { known = true; break; }
    if (!known) { msg = "Weapon: unknown weapon id " + std::to_string(weapon); return false; }
    if (ammo < 1) ammo = 1;
    if (ammo > 9999) ammo = 9999;
    if (!api.FindPlayerPed || !api.GiveWeapon) { msg = "Weapon: game functions unavailable"; return false; }
    void* ped = api.FindPlayerPed(0);
    if (!ped) { msg = "Weapon: no player in the world (menu or loading?)"; return false; }
    api.GiveWeapon(ped, weapon, static_cast<unsigned>(ammo), true);
    msg = "Weapon: game function called for weapon " + std::to_string(weapon) + " with " + std::to_string(ammo) + " ammo";
    return true;
}

} // namespace weapons
} // namespace nhc
