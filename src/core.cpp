#include "nhc/core.h"
#include "nhc/menu.h"
#include "nhc/platform.h"

#include <chrono>
#include <cstdio>
#include <deque>
#include <initializer_list>
#include <mutex>

namespace nhc {
namespace {

// Symbols are only *candidates*: they are used when the game library actually exports them.
// Nothing here is an address. Table entries (nhc.ini) always need a signature, see resolver.cpp.
const EntryDef kEntries[E_COUNT] = {
    {"FindPlayerPed", "FindPlayerPed(int)", "_Z13FindPlayerPedi"},
    {"CGame_Process", "CGame::Process()", "_ZN5CGame7ProcessEv"},
    {"CCheat_MoneyArmourHealthCheat", "CCheat::MoneyArmourHealthCheat()", "_ZN6CCheat22MoneyArmourHealthCheatEv"},
    {"CCheat_JetpackCheat", "CCheat::JetpackCheat()", "_ZN6CCheat12JetpackCheatEv"},
    {"CCheat_VehicleCheat", "CCheat::VehicleCheat(int)", "_ZN6CCheat12VehicleCheatEi,_ZN6CCheat12VehicleCheatE8eModelID"},
    {"CPed_GiveWeapon", "CPed::GiveWeapon(weapon, ammo, flag)", "_ZN4CPed10GiveWeaponE11eWeaponTypejb"},
    {"CCheat_TogglePlayerInvincibility", "CCheat::TogglePlayerInvincibility()", "_ZN6CCheat25TogglePlayerInvincibilityEv"},
    {"FindPlayerVehicle", "FindPlayerVehicle(int, bool)", "_Z17FindPlayerVehicleib"},
    {"CVehicle_InflictDamage", "CVehicle::InflictDamage(...)", "_ZN8CVehicle13InflictDamageEP7CEntity11eWeaponTypef7CVector"},
    {"CCheat_CheatsActive", "CCheat::m_aCheatsActive", "_ZN6CCheat15m_aCheatsActiveE"},
};

const char* const kFeatureNames[F_COUNT] = {
    "Infinite Money", "Invincibility", "Jetpack", "Vehicle Spawn", "Weapon Selector", "Vehicle Invincibility",
    "Infinite Ammo"
};

std::mutex g_mutex;
std::deque<Command> g_queue;
CompatReport g_compat;
Resolution g_res;
GameApi g_api;
bool g_available[F_COUNT] = {false, false, false, false, false, false, false};
std::string g_reason[F_COUNT];
std::string g_last = "Ready.";

void (*g_origProcess)() = nullptr;
void (*g_origVehicleInflict)(void*, void*, int, float, GameVector) = nullptr;
constexpr int kAmmoCheatIndex = 80;   // CCheat::AMMO_CHEAT in the 111-entry eCheat enum

void HookProcess() {
    if (g_origProcess) g_origProcess();
    Tick();
}

void HookVehicleInflict(void* self, void* damager, int weapon, float damage, GameVector at) {
    GameApi api;
    bool enabled;
    {
        std::lock_guard<std::mutex> lk(g_mutex);
        enabled = g_available[F_VEHICLE_GOD];
        api = g_api;
    }
    if (enabled && vehicles::ShouldBlockDamage(api, self)) return;
    if (g_origVehicleInflict) g_origVehicleInflict(self, damager, weapon, damage, at);
}

std::string Evaluate(const CompatReport& c, const Resolution& r, std::initializer_list<int> needs,
                     bool needFrameHook, bool needVehicleHook) {
    if (!c.canRun()) return "Prerequisites failed: " + c.FirstProblem();
    std::string missing;
    for (int id : needs) {
        if (r.entry[id].ok()) continue;
        if (!missing.empty()) missing += ", ";
        missing += kEntries[id].label;
    }
    if (!missing.empty())
        return "No verified game function for: " + missing + " (see About and NHC_diagnostics.txt)";
    if (needFrameHook && !r.frameHookOk) return "Frame hook on CGame::Process() could not be installed";
    if (needVehicleHook && !r.vehicleHookOk)
        return "Vehicle damage hook on CVehicle::InflictDamage() could not be installed";
    return "";
}

Feature FeatureOf(Command::Type t) {
    switch (t) {
        case Command::AddMoney: return F_MONEY;
        case Command::Jetpack: return F_JETPACK;
        case Command::SpawnVehicle: return F_VEHICLE;
        case Command::GiveWeapon: return F_WEAPON;
    }
    return F_MONEY;
}

void SetLast(const std::string& s) {
    std::lock_guard<std::mutex> lk(g_mutex);
    g_last = s;
}

} // namespace

const EntryDef& EntryDefOf(int id) { return kEntries[id]; }

void ApplyResolution(const CompatReport& c, const Resolution& res, const GameApi& api) {
    std::lock_guard<std::mutex> lk(g_mutex);
    g_compat = c;
    g_res = res;
    g_api = api;
    g_queue.clear();
    player::ResetInvincibleState();
    vehicles::SetInvincible(false);
    weapons::ResetInfiniteAmmoState();

    std::string r[F_COUNT];
    r[F_MONEY]       = Evaluate(c, res, {E_FPP, E_PROCESS, E_MONEY}, true, false);
    r[F_GOD]         = Evaluate(c, res, {E_PROCESS, E_INVINC}, true, false);
    r[F_JETPACK]     = Evaluate(c, res, {E_FPP, E_PROCESS, E_JETPACK}, true, false);
    r[F_VEHICLE]     = Evaluate(c, res, {E_FPP, E_PROCESS, E_VEHICLE}, true, false);
    r[F_WEAPON]      = Evaluate(c, res, {E_FPP, E_PROCESS, E_GIVEWEAPON}, true, false);
    r[F_VEHICLE_GOD] = Evaluate(c, res, {E_PLAYER_VEHICLE, E_VEHICLE_INFLICT}, false, true);
    r[F_INFINITE_AMMO] = Evaluate(c, res, {E_PROCESS, E_CHEAT_FLAGS}, true, false);
    for (int f = 0; f < F_COUNT; f++) {
        g_available[f] = r[f].empty();
        g_reason[f] = r[f];
    }
}

void Start() {
    CompatReport c = RunCompatCheck();
    plat::Log(plat::LOG_INFO, "Compatibility report:\n%s", c.Summary().c_str());

    Resolution res;
    GameApi api;
    if (c.canRun()) {
        const bool tableUsable = (c.build == BuildStatus::TableMatches);
        for (int i = 0; i < E_COUNT; i++)
            res.entry[i] = ResolveEntry(kEntries[i], c.libName, c.libBase, c.libLength, tableUsable);

        if (res.entry[E_FPP].ok())
            api.FindPlayerPed = reinterpret_cast<void* (*)(int)>(res.entry[E_FPP].address);
        if (res.entry[E_MONEY].ok())
            api.MoneyArmourHealthCheat = reinterpret_cast<void (*)()>(res.entry[E_MONEY].address);
        if (res.entry[E_JETPACK].ok())
            api.JetpackCheat = reinterpret_cast<void (*)()>(res.entry[E_JETPACK].address);
        if (res.entry[E_VEHICLE].ok())
            api.VehicleCheat = reinterpret_cast<void (*)(int)>(res.entry[E_VEHICLE].address);
        if (res.entry[E_GIVEWEAPON].ok())
            api.GiveWeapon = reinterpret_cast<int (*)(void*, int, unsigned, bool)>(res.entry[E_GIVEWEAPON].address);
        if (res.entry[E_INVINC].ok())
            api.TogglePlayerInvincibility = reinterpret_cast<void (*)()>(res.entry[E_INVINC].address);
        if (res.entry[E_PLAYER_VEHICLE].ok())
            api.FindPlayerVehicle = reinterpret_cast<void* (*)(int, bool)>(res.entry[E_PLAYER_VEHICLE].address);
        if (res.entry[E_CHEAT_FLAGS].ok())
            api.CheatAmmoActive = reinterpret_cast<unsigned char*>(
                res.entry[E_CHEAT_FLAGS].address + kAmmoCheatIndex);

        if (res.entry[E_PROCESS].ok())
            res.frameHookOk = plat::InstallHook(res.entry[E_PROCESS].address,
                                                reinterpret_cast<void*>(&HookProcess),
                                                reinterpret_cast<void**>(&g_origProcess));
        if (res.entry[E_VEHICLE_INFLICT].ok())
            res.vehicleHookOk = plat::InstallHook(res.entry[E_VEHICLE_INFLICT].address,
                                                  reinterpret_cast<void*>(&HookVehicleInflict),
                                                  reinterpret_cast<void**>(&g_origVehicleInflict));
    }
    ApplyResolution(c, res, api);

    // Writing the defaults creates nhc.ini, so the user can find the file and add [Build] / [Offsets_*].
    settings::Set("UiScale", settings::Get("UiScale", 100));
    settings::Set("Theme", settings::Get("Theme", 0));
    settings::Set("Visibility", settings::Get("Visibility", 0));

    const std::string diag = DiagnosticsText();
    plat::Log(plat::LOG_INFO, "%s", diag.c_str());
    std::string dir = c.host.dataPath;
    if (!dir.empty() && dir.back() != '/') dir += "/";
    if (!plat::WriteTextFile(dir + "NHC_diagnostics.txt", diag))
        plat::Log(plat::LOG_WARN, "Could not write NHC_diagnostics.txt");

    if (c.uiPossible()) menu::StartAsync();
    else plat::Log(plat::LOG_ERROR, "Menu disabled: %s", c.FirstProblem().c_str());
}

void Stop() { plat::Log(plat::LOG_INFO, "NHC unloaded"); }

const CompatReport& Compat() { return g_compat; }

bool FeatureAvailable(Feature f) {
    std::lock_guard<std::mutex> lk(g_mutex);
    return g_available[f];
}

std::string FeatureReason(Feature f) {
    std::lock_guard<std::mutex> lk(g_mutex);
    return g_reason[f];
}

bool FeatureEnabled(Feature f) {
    if (f == F_MONEY) return player::MoneyLoop();
    if (f == F_GOD) return player::Invincible();
    if (f == F_VEHICLE_GOD) return vehicles::Invincible();
    if (f == F_INFINITE_AMMO) return weapons::InfiniteAmmo();
    return false;
}

bool SetFeatureEnabled(Feature f, bool on) {
    if (f != F_MONEY && f != F_GOD && f != F_VEHICLE_GOD && f != F_INFINITE_AMMO) return false;
    if (on && !FeatureAvailable(f)) {
        SetLast(std::string("NOT IMPLEMENTED: ") + FeatureReason(f));
        return false;
    }
    if (f == F_MONEY) player::SetMoneyLoop(on);
    else if (f == F_GOD) player::SetInvincible(on);
    else if (f == F_VEHICLE_GOD) vehicles::SetInvincible(on);
    else weapons::SetInfiniteAmmo(on);
    if (f == F_GOD)
        SetLast(std::string("Invincibility ") + (on ? "ON" : "OFF") + " queued for game thread");
    else if (f == F_INFINITE_AMMO)
        SetLast(std::string("Infinite Ammo ") + (on ? "ON" : "OFF") + " queued for game thread");
    else
        SetLast(std::string(kFeatureNames[f]) + (on ? " ON" : " OFF"));
    return true;
}

bool Enqueue(const Command& c) {
    const Feature f = FeatureOf(c.type);
    std::lock_guard<std::mutex> lk(g_mutex);
    if (!g_available[f]) {
        g_last = "NOT IMPLEMENTED: " + g_reason[f];
        return false;
    }
    if (g_queue.size() >= 16) {
        g_last = "Busy: too many queued actions";
        return false;
    }
    g_queue.push_back(c);
    g_last = "Queued, runs on the next game frame";
    return true;
}

std::string LastResult() {
    std::lock_guard<std::mutex> lk(g_mutex);
    return g_last;
}

void Tick() {
    std::deque<Command> work;
    GameApi api;
    bool moneyAvailable;
    {
        std::lock_guard<std::mutex> lk(g_mutex);
        work.swap(g_queue);
        api = g_api;
        moneyAvailable = g_available[F_MONEY];
    }
    for (const Command& c : work) {
        std::string msg;
        switch (c.type) {
            case Command::AddMoney: player::AddMoneyNow(api, msg); break;
            case Command::Jetpack: player::JetpackNow(api, msg); break;
            case Command::SpawnVehicle: vehicles::SpawnNow(api, c.a, msg); break;
            case Command::GiveWeapon: weapons::GiveNow(api, c.a, c.b, msg); break;
        }
        if (!msg.empty()) SetLast(msg);
    }
    if (moneyAvailable) {
        std::string msg;
        player::TickMoney(api, std::chrono::steady_clock::now(), msg);
        if (!msg.empty()) SetLast(msg);
    }
    if (api.TogglePlayerInvincibility) {
        std::string msg;
        player::SyncInvincibility(api, msg);
        if (!msg.empty()) SetLast(msg);
    }
    if (api.CheatAmmoActive) {
        std::string msg;
        weapons::SyncInfiniteAmmo(api, msg);
        if (!msg.empty()) SetLast(msg);
    }
}

std::string DiagnosticsText() {
    std::string s = "NHC diagnostics\n===============\n";
    CompatReport c;
    Resolution res;
    bool avail[F_COUNT];
    std::string reason[F_COUNT];
    {
        std::lock_guard<std::mutex> lk(g_mutex);
        c = g_compat;
        res = g_res;
        for (int f = 0; f < F_COUNT; f++) { avail[f] = g_available[f]; reason[f] = g_reason[f]; }
    }
    s += c.Summary();
    s += "AML config path: " + c.host.configPath + " (file nhc.ini)\n";
    s += "\nGame functions (nhc.ini section Offsets_<Name>, or exported symbol):\n";
    for (int i = 0; i < E_COUNT; i++) {
        const Resolved& r = res.entry[i];
        s += std::string("- ") + kEntries[i].name + " = " + kEntries[i].label + ": ";
        if (r.ok()) {
            char buf[64];
            snprintf(buf, sizeof(buf), " (rva 0x%llx)", static_cast<unsigned long long>(r.address - c.libBase));
            s += "OK via " + r.how + (r.how.rfind("exported", 0) == 0 ? "" : buf);
        } else {
            s += std::string(StateName(r.state)) + " - " + r.detail;
        }
        s += "\n";
    }
    s += std::string("Frame hook installed: ") + (res.frameHookOk ? "yes" : "no") + "\n";
    s += std::string("Vehicle damage hook installed: ") + (res.vehicleHookOk ? "yes" : "no") + "\n";
    s += std::string("Invincibility built-in toggle: requested ") +
         (player::Invincible() ? "ON" : "OFF") + ", applied " +
         (player::InvincibleApplied() ? "ON" : "OFF") + "\n";
    s += std::string("Vehicle invincibility: ") + (vehicles::Invincible() ? "ON" : "OFF") + "\n";
    s += std::string("Infinite ammo native FULLCLIP flag: requested ") +
         (weapons::InfiniteAmmo() ? "ON" : "OFF") + ", owned/applied " +
         (weapons::InfiniteAmmoApplied() ? "ON" : "OFF") + "\n";
    s += "\nFeatures:\n";
    for (int f = 0; f < F_COUNT; f++) {
        s += std::string("- ") + kFeatureNames[f] + ": " + (avail[f] ? "READY (not tested in game)" : "NOT IMPLEMENTED - " + reason[f]) + "\n";
    }
    return s;
}

} // namespace nhc
