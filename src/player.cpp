#include "nhc/features.h"

#include <atomic>

namespace nhc {
namespace player {
namespace {
std::atomic<bool> g_moneyLoop{false};
std::atomic<bool> g_invincible{false};          // menu's requested state
std::atomic<bool> g_invincibleApplied{false};   // last state toggled on the game thread
std::chrono::steady_clock::time_point g_lastMoney{};
}

void SetMoneyLoop(bool on) { g_moneyLoop = on; }
bool MoneyLoop() { return g_moneyLoop; }
void SetInvincible(bool on) { g_invincible = on; }
bool Invincible() { return g_invincible; }
bool InvincibleApplied() { return g_invincibleApplied; }
void ResetInvincibleState() {
    g_invincible = false;
    g_invincibleApplied = false;
}

bool SyncInvincibility(const GameApi& api, std::string& msg) {
    if (!api.TogglePlayerInvincibility) return false;
    const bool want = g_invincible.load();
    if (want == g_invincibleApplied.load()) return true;

    // The game function flips CPlayerPed::bDebugPlayerInvincible on every call. Call it only on a
    // desired-state transition, on the game thread, so repeated taps and UI-thread races are harmless.
    api.TogglePlayerInvincibility();
    g_invincibleApplied = want;
    msg = want ? "Invincibility ON (in-game toggle applied)"
               : "Invincibility OFF (in-game toggle applied)";
    return true;
}

bool AddMoneyNow(const GameApi& api, std::string& msg) {
    if (!api.FindPlayerPed || !api.MoneyArmourHealthCheat) { msg = "Money: game functions unavailable"; return false; }
    if (!api.FindPlayerPed(0)) { msg = "Money: no player in the world (menu or loading?)"; return false; }
    api.MoneyArmourHealthCheat();
    msg = "Money: game cheat function called (+$250,000, health and armor refilled)";
    return true;
}

bool JetpackNow(const GameApi& api, std::string& msg) {
    if (!api.FindPlayerPed || !api.JetpackCheat) { msg = "Jetpack: game functions unavailable"; return false; }
    if (!api.FindPlayerPed(0)) { msg = "Jetpack: no player in the world (menu or loading?)"; return false; }
    api.JetpackCheat();
    msg = "Jetpack: game cheat function called";
    return true;
}

void TickMoney(const GameApi& api, std::chrono::steady_clock::time_point now, std::string& msg) {
    if (!g_moneyLoop) return;
    if (g_lastMoney.time_since_epoch().count() != 0 &&
        now - g_lastMoney < std::chrono::seconds(kMoneyIntervalSeconds))
        return;
    g_lastMoney = now;
    if (AddMoneyNow(api, msg)) msg.clear();   // only failures are worth reporting from the loop
}

} // namespace player
} // namespace nhc
