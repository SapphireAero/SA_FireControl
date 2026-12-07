#include "Syringe.h"

namespace
{
constexpr unsigned kSessionMode = 0xA8B238;
constexpr unsigned kCurrentPlayer = 0xA83D4C;
constexpr unsigned kFrame = 0xA8ED84;
constexpr unsigned kIsAlliedWith = 0x4F9A50;
constexpr unsigned kGetTotalDamage = 0x489180;
constexpr unsigned kMapCells = 0x87F924; // MapClass::Cells.Items.
constexpr int kMapSide = 512;
constexpr int kCellSize = 256;

constexpr unsigned kUniqueId = 0x10;
constexpr unsigned kNextObject = 0x30;
constexpr unsigned kHealth = 0x6C;
constexpr unsigned kInLimbo = 0x81;
constexpr unsigned kIsAlive = 0x90;
constexpr unsigned kLocation = 0x9C;
constexpr unsigned kMission = 0xAC;
constexpr unsigned kQueuedMission = 0xB4;
constexpr unsigned kOwner = 0x21C;
constexpr unsigned kDeactivated = 0x298;
constexpr unsigned kTarget = 0x2B4;
constexpr unsigned kDestination = 0x5A4;
constexpr unsigned kLocomotor = 0x674;
constexpr unsigned kTypeId = 0x24;
constexpr unsigned kArmor = 0x9C;
constexpr unsigned kStrength = 0xA0;
constexpr unsigned kWeaponWarhead = 0xAC;
constexpr unsigned kWeaponRange = 0xB4;
constexpr unsigned kCellObjectLists[] = {0xE4, 0xE8}; // Ground and bridge.

constexpr unsigned kWhatAmI = 0x2C;
constexpr unsigned kIsInAir = 0x54;
constexpr unsigned kGetType = 0x84;
constexpr unsigned kSelectWeapon = 0x2E4;
constexpr unsigned kIsCloseEnough = 0x3A8;
constexpr unsigned kGetFireError = 0x3C0;
constexpr unsigned kSetTarget = 0x3C8;
constexpr unsigned kGetWeapon = 0x3F8;
constexpr unsigned kIsMovingNow = 0x98; // ILocomotion vtable.

constexpr int kNoMission = -1;
constexpr int kGuard = 5;
constexpr int kAreaGuard = 11;

struct Coord
{
    int x, y, z;
};

enum class FireError { Ok = 0, Facing = 2, Rearm = 3, Rotating = 4 };

using WhatAmI = unsigned (__attribute__((thiscall)) *)(const void*);
using IsInAir = bool (__attribute__((thiscall)) *)(const void*);
using GetType = const void* (__attribute__((thiscall)) *)(const void*);
using SelectWeapon = int (__attribute__((thiscall)) *)(const void*, const void*);
using GetWeapon = const void* const* (__attribute__((thiscall)) *)(const void*, int);
using IsMovingNow = bool (WINAPI *)(const void*);
using IsAlliedWith = bool (__attribute__((thiscall)) *)(const void*, const void*);
using GetTotalDamage = int (__attribute__((fastcall)) *)(int, const void*, int, int);
using IsCloseEnough = bool (__attribute__((thiscall)) *)(const void*, const void*, int);
using GetFireError = FireError (__attribute__((thiscall)) *)(const void*, const void*, int, bool);
using SetTarget = void (__attribute__((thiscall)) *)(void*, const void*);

const char* RepairWeapon(const void* unit)
{
    const auto type = VirtualMethod<GetType>(unit, kGetType)(unit);
    if (!type) return nullptr;
    const auto id = static_cast<const char*>(type) + kTypeId;
    if (!lstrcmpA(id, "SDRN")) return "DroneRepairBullet";
    if (!lstrcmpA(id, "STING") || !lstrcmpA(id, "FV") || !lstrcmpA(id, "AMC") || !lstrcmpA(id, "TENGU"))
        return "RepairBullet";
    return nullptr;
}

const void* WeaponType(const void* unit, int slot)
{
    if (slot < 0) return nullptr;
    const auto weapon = VirtualMethod<GetWeapon>(unit, kGetWeapon)(unit, slot);
    return weapon ? *weapon : nullptr;
}

bool CanRepair(const void* unit, const void* target, const void* owner, const void* repairWeapon)
{
    if (target == unit) return false;
    const auto kind = VirtualMethod<WhatAmI>(target, kWhatAmI)(target);
    if (kind != 1 && kind != 2) return false; // Unit or aircraft.

    const auto allied = reinterpret_cast<IsAlliedWith>(kIsAlliedWith);
    if (!allied(owner, Field<const void*>(target, kOwner))) return false;
    if (Field<BYTE>(target, kInLimbo) || !Field<BYTE>(target, kIsAlive) ||
        VirtualMethod<IsInAir>(target, kIsInAir)(target)) return false;
    const int health = Field<int>(target, kHealth);
    const auto type = VirtualMethod<GetType>(target, kGetType)(target);
    if (!type || health <= 0 || health >= Field<int>(type, kStrength)) return false;

    const int slot = VirtualMethod<SelectWeapon>(unit, kSelectWeapon)(unit, target);
    if (WeaponType(unit, slot) != repairWeapon) return false;
    if (!VirtualMethod<IsCloseEnough>(unit, kIsCloseEnough)(unit, target, slot)) return false;

    // Probe the live Verses with positive damage to reject armor the repair warhead cannot affect.
    const int armor = Field<int>(type, kArmor);
    const auto warhead = Field<const void*>(repairWeapon, kWeaponWarhead);
    const auto damage = reinterpret_cast<GetTotalDamage>(kGetTotalDamage);
    if (armor < 0 || !warhead || damage(256, warhead, armor, 0) <= 0) return false;

    const auto error = VirtualMethod<GetFireError>(unit, kGetFireError)(unit, target, slot, false);
    return error == FireError::Ok || error == FireError::Facing ||
        error == FireError::Rearm || error == FireError::Rotating;
}

const void* FindRepairTarget(const void* unit, const void* owner, const void* weapon)
{
    const auto cells = Read<const void* const*>(kMapCells);
    const int range = Field<int>(weapon, kWeaponRange);
    if (!cells || range <= 0) return nullptr;

    const auto pos = Field<Coord>(unit, kLocation);
    const int col = pos.x / kCellSize;
    const int row = pos.y / kCellSize;
    const int radius = (range - 1) / kCellSize + 2; // Include partial cells at the edge of the range.
    const int firstRow = row > radius ? row - radius : 0;
    const int lastRow = row + radius < kMapSide ? row + radius : kMapSide - 1;
    const int firstCol = col > radius ? col - radius : 0;
    const int lastCol = col + radius < kMapSide ? col + radius : kMapSide - 1;

    const void* best = nullptr;
    long long bestDistance = 0;
    // Native threat scores can be zero for valid repair targets when an IFV switches weapons.
    for (int y = firstRow; y <= lastRow; ++y)
    {
        for (int x = firstCol; x <= lastCol; ++x)
        {
            const auto cell = cells[y * kMapSide + x];
            if (!cell) continue;
            for (unsigned list : kCellObjectLists)
            {
                for (auto target = Field<const void*>(cell, list); target; target = Field<const void*>(target, kNextObject))
                {
                    if (!CanRepair(unit, target, owner, weapon)) continue;
                    const auto targetPos = Field<Coord>(target, kLocation);
                    const long long dx = targetPos.x - pos.x, dy = targetPos.y - pos.y;
                    const long long distance = dx * dx + dy * dy;
                    if (!best || distance < bestDistance)
                    {
                        best = target;
                        bestDistance = distance;
                    }
                }
            }
        }
    }
    return best;
}
}

extern "C" __declspec(dllexport) DWORD __cdecl SA_FireControl_AcquireRepairTarget(const Registers* regs)
{
    const int mode = Read<int>(kSessionMode);
    if (mode != 0 && mode != 5) return 0; // Campaign and skirmish.
    const auto unit = reinterpret_cast<void*>(regs->esi);
    if ((Read<unsigned>(kFrame) + Field<unsigned>(unit, kUniqueId)) & 7) return 0;

    const auto owner = Read<const void*>(kCurrentPlayer);
    if (!owner || Field<const void*>(unit, kOwner) != owner) return 0;
    if (!Field<BYTE>(unit, kIsAlive) || Field<BYTE>(unit, kInLimbo) ||
        Field<BYTE>(unit, kDeactivated) || Field<int>(unit, kHealth) <= 0) return 0;
    const int mission = Field<int>(unit, kMission);
    if (mission != kGuard && mission != kAreaGuard) return 0;
    if (Field<int>(unit, kQueuedMission) != kNoMission ||
        Field<const void*>(unit, kTarget) || Field<const void*>(unit, kDestination)) return 0;

    const auto repairId = RepairWeapon(unit);
    if (!repairId) return 0;
    const auto locomotor = Field<const void*>(unit, kLocomotor);
    if (!locomotor || VirtualMethod<IsMovingNow>(locomotor, kIsMovingNow)(locomotor)) return 0;
    const int slot = VirtualMethod<SelectWeapon>(unit, kSelectWeapon)(unit, unit);
    const auto weapon = WeaponType(unit, slot);
    if (!weapon || lstrcmpA(static_cast<const char*>(weapon) + kTypeId, repairId)) return 0;

    if (const auto target = FindRepairTarget(unit, owner, weapon))
        VirtualMethod<SetTarget>(unit, kSetTarget)(unit, target);
    return 0;
}
