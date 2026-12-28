#pragma once

namespace nhc {

// CVector layout and AAPCS64 calling convention: three floats are passed/returned as an HFA.
struct GameVector {
    float x;
    float y;
    float z;
};

// Function pointers into the game. A pointer stays null unless the resolver verified it
// (signature-checked table entry or an exported symbol).
struct GameApi {
    void* (*FindPlayerPed)(int)                    = nullptr;   // CPlayerPed* FindPlayerPed(int)
    void  (*MoneyArmourHealthCheat)()              = nullptr;   // CCheat::MoneyArmourHealthCheat()
    void  (*JetpackCheat)()                        = nullptr;   // CCheat::JetpackCheat()
    void  (*VehicleCheat)(int)                     = nullptr;   // CCheat::VehicleCheat(model id)
    int   (*GiveWeapon)(void*, int, unsigned, bool) = nullptr;  // CPed::GiveWeapon(this, type, ammo, flag)
    void  (*TogglePlayerInvincibility)()           = nullptr;   // CCheat::TogglePlayerInvincibility()
    void* (*FindPlayerVehicle)(int, bool)           = nullptr;  // CVehicle* FindPlayerVehicle(playerIndex, includeRemote)
    unsigned char* CheatAmmoActive                   = nullptr;  // &CCheat::m_aCheatsActive[AMMO_CHEAT]
};

} // namespace nhc
