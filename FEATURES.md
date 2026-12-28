# Daftar fitur dan status

"Kode + tes PC" berarti logika dijalankan dengan fungsi game palsu di PC. **Tidak ada fitur yang sudah diuji di dalam game.**

| Fitur | Mekanisme | Butuh (harus terverifikasi) | Kode + tes PC | Di game |
|---|---|---|---|---|
| Infinite Money | Memanggil `CCheat::MoneyArmourHealthCheat()` tiap 3 detik di game thread (+$250,000, sekaligus isi health dan armor) | `FindPlayerPed`, `CGame::Process`, cheat uang | ya | belum diuji |
| Add $250,000 once | Panggilan yang sama, sekali | sama | ya | belum diuji |
| Invincibility (player) | Memanggil cheat bawaan `CCheat::TogglePlayerInvincibility()` di game thread hanya saat state yang diminta berbeda dari state yang diterapkan; tap berulang/ON-OFF-ON dalam satu frame digabung. Fungsi game ini adalah toggle, bukan `SetInvincible(bool)` | `CGame::Process` (Hook game thread), `CCheat::TogglePlayerInvincibility` (simbol ekspor) | ya, dengan game toggle palsu | belum diuji |
| Jetpack: Activate | `CCheat::JetpackCheat()` | `FindPlayerPed`, `CGame::Process`, jetpack cheat | ya | belum diuji |
| Jetpack: Deactivate | **NOT IMPLEMENTED**: tidak ada fungsi game terverifikasi untuk melepas jetpack | - | tidak ada | - |
| Vehicle Spawn | `CCheat::VehicleCheat(model)`; posisi spawn dipilih fungsi bawaan game di dekat pemain. Model dibatasi pada daftar kendaraan yang bisa dikendarai (122 item) | `FindPlayerPed`, `CGame::Process`, vehicle cheat | ya | belum diuji |
| Vehicle Invincibility | Hook `CVehicle::InflictDamage(CEntity*, eWeaponType, float, CVector)`; panggilan untuk kendaraan yang sedang ditumpangi pemain dibatalkan. Kendaraan lain dan pemain yang sedang berjalan tidak ikut terlindungi. Jalur damage yang tidak melewati fungsi ini (misalnya perubahan health langsung oleh skrip) tidak dijamin tercakup | `FindPlayerVehicle(int, bool)`, `CVehicle::InflictDamage(...)`, Hook kendaraan berhasil dipasang | ya, dengan fungsi game palsu | belum diuji |
| Vehicle List | Daftar pilih di menu (katalog id 400-611) | - | ya | n/a |
| Weapon Selector | `CPed::GiveWeapon(ped, id, ammo, flag)`; 39 senjata, amunisi 1-9999 (langkah -/+) | `FindPlayerPed`, `CGame::Process`, `GiveWeapon` | ya | belum diuji |
| Infinite Ammo | Menyalakan flag cheat bawaan FULLCLIP, `CCheat::m_aCheatsActive[AMMO_CHEAT]` (indeks 80), dari game thread saat diminta lalu menjaganya tetap aktif; saat OFF hanya menghapus flag yang diaktifkan NHC, sehingga FULLCLIP yang dinyalakan pemain di luar menu tidak diubah. `CWeapon::Fire` dan `CWeapon::FireFromCar` melewati pengurangan ammo saat flag ini aktif | `CGame::Process` (Hook game thread), `CCheat::m_aCheatsActive` (simbol ekspor data) | ya, dengan array cheat palsu | belum diuji |
| Menu sentuh (swipe/tombol, scroll, portrait/landscape, submenu, animasi) | `NHCMenu.java` dimuat dari DEX | Android API 26+, Activity | kompilasi tipe | belum diuji |
| Settings (visibility, UI scale, theme, about) | `nhc.ini` | - | ya | belum diuji |

Fitur yang tidak memenuhi syarat menampilkan `NOT IMPLEMENTED` beserta fungsi yang kurang. Status default setelah instalasi pertama: semua `NOT IMPLEMENTED`, sampai `nhc.ini` diisi dengan entri terverifikasi (lihat `INSTALL.md`).
