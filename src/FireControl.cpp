#include "Syringe.h"

namespace
{
constexpr unsigned kSessionMode = 0xA8B238;
constexpr unsigned kCurrentPlayer = 0xA83D4C;
constexpr unsigned kGetTotalDamage = 0x489180;
constexpr unsigned kContinueThreatScan = 0x6F9B1B;

constexpr unsigned kWhatAmI = 0x2C;
constexpr unsigned kIsInAir = 0x54;
constexpr unsigned kGetType = 0x84;
constexpr unsigned kSelectWeapon = 0x2E4;
constexpr unsigned kIsCloseEnough = 0x3A8;
constexpr unsigned kGetWeapon = 0x3F8;
constexpr unsigned kGetCost = 0xAC; // TechnoTypeClass vtable.
constexpr unsigned kOwner = 0x21C;
constexpr unsigned kPassengerCount = 0x114;
constexpr unsigned kFirstPassenger = 0x118;
constexpr unsigned kNextObject = 0x30;
constexpr unsigned kTypeId = 0x24;
constexpr unsigned kIsEngineer = 0xEC3;
constexpr unsigned kArmor = 0x9C;
constexpr unsigned kWarhead = 0xAC;

constexpr unsigned kVehicle = 1;
constexpr unsigned kAircraft = 2;
constexpr unsigned kBuilding = 6;
constexpr unsigned kInfantry = 15;
constexpr int kProbeDamage = 256;
constexpr int kPrometheusBlastSlot = 2; // Weapon3 and Weapon4 fire the blast.
constexpr int kNativeScoreLimit = 131071;
constexpr int kVersesLimit = 4095;
constexpr int kRangeBand = 0x20000000;
static_assert(kVersesLimit * (kNativeScoreLimit + 1) + kNativeScoreLimit < kRangeBand);

constexpr int kValueCostLimit = 8191;
constexpr int kValueVersesLimit = 1023;
constexpr int kValueNativeScoreLimit = 63;
constexpr int kValueVersesScale = kValueNativeScoreLimit + 1;
constexpr int kValueCostScale = (kValueVersesLimit + 1) * kValueVersesScale;
static_assert(kValueCostLimit * kValueCostScale +
    kValueVersesLimit * kValueVersesScale + kValueNativeScoreLimit < kRangeBand);

constexpr int kOrderedTypeBand = kRangeBand / 2;
constexpr int kInRangeScore = kNativeScoreLimit + 1;
static_assert(kInRangeScore + 4 * kOrderedTypeBand - 1 <= MAXINT);

enum class Role
{
    Unchanged, AntiInfantry, AntiInfantryByValue, AntiArmor, AntiAir,
    Siege, AirDefense, AirThenInfantry, ArmorThenBuilding, Gunner, Prometheus
};
enum class TargetType { Other, Infantry, Vehicle, Building, Air };
enum class Passengers { Any, NoEngineer, Empty };

struct UnitRole
{
    const char* id;
    Role role;
    Passengers passengers = Passengers::Any;
};

constexpr UnitRole kInfantryRoles[] = {
    {"BANE", Role::AntiArmor},
    {"COVE", Role::AntiArmor},
    {"DUNE", Role::AntiInfantryByValue},
    {"E1", Role::AntiInfantry},
    {"E2", Role::AntiInfantry},
    {"ENFO", Role::Siege},
    {"FLAKT", Role::AntiArmor},
    {"FLAMER", Role::AntiInfantryByValue},
    {"GGI", Role::AntiArmor},
    {"GHOST", Role::AntiInfantryByValue},
    {"GYRO", Role::AirDefense},
    {"HARP", Role::AntiArmor},
    {"INIT", Role::AntiInfantry},
    {"JUMPJET", Role::AirThenInfantry},
    {"KINGS", Role::AntiInfantry},
    {"KNIGHT", Role::AntiInfantry},
    {"MOTOR", Role::AntiArmor},
    {"RAIL", Role::AntiArmor},
    {"RIOT", Role::AntiInfantryByValue},
    {"SCRG", Role::AntiArmor},
    {"SHK", Role::AntiArmor},
    {"SNIPE", Role::AntiInfantryByValue},
    {"WASP", Role::AntiArmor},
    {"ZORB", Role::AntiInfantryByValue},
    {"ZORB_N", Role::AntiInfantryByValue},
};

constexpr UnitRole kVehicleRoles[] = {
    {"AIHOWI", Role::AntiArmor},
    {"AMC", Role::Gunner},
    {"ARMA", Role::AntiInfantry},
    {"ARMAW", Role::AntiInfantry},
    {"BASIL", Role::AntiInfantryByValue},
    {"BLZZ", Role::AirDefense},
    {"BOREK", Role::AntiInfantry},
    {"BOREKW", Role::AntiInfantry},
    {"BURA", Role::AntiInfantryByValue},
    {"BURA2", Role::AntiInfantryByValue},
    {"BUZZ", Role::AntiInfantryByValue},
    {"COND", Role::AntiInfantryByValue},
    {"CTNK", Role::AntiArmor},
    {"CYCL", Role::AntiArmor},
    {"DEVO", Role::AntiArmor},
    {"DEVOD", Role::AntiAir},
    {"DISK", Role::AntiInfantryByValue},
    {"DRACO", Role::AntiArmor},
    {"ETNK", Role::AntiArmor},
    {"ETNK2", Role::AntiArmor},
    {"FV", Role::Gunner},
    {"GHTNK", Role::AntiInfantryByValue},
    {"GHTNKW", Role::AntiInfantryByValue},
    {"HOWI", Role::AntiArmor},
    {"HTK", Role::AntiInfantry},
    {"HTNK", Role::AntiArmor},
    {"JACKAL", Role::AntiInfantry, Passengers::Empty},
    {"JTNK", Role::AntiArmor},
    {"KTNK", Role::AntiArmor},
    {"LTNK", Role::AntiArmor},
    {"MGTK", Role::AntiArmor},
    {"MTNK", Role::AntiArmor},
    {"PLAG", Role::AntiInfantryByValue},
    {"PROME", Role::Prometheus},
    {"QTNK", Role::AntiArmor},
    {"RAMW", Role::AntiArmor},
    {"ROACH", Role::AntiArmor},
    {"ROBO", Role::AntiInfantry},
    {"ROBOW", Role::AntiInfantry},
    {"SCAR", Role::AntiInfantry},
    {"SCHP", Role::AntiInfantryByValue},
    {"SREF", Role::Siege},
    {"STING", Role::AntiInfantry, Passengers::NoEngineer},
    {"STNK", Role::AntiArmor},
    {"TENGU", Role::Gunner},
    {"TRIKE", Role::AntiArmor},
    {"TRIKE2", Role::AntiArmor},
    {"VIPER", Role::AntiArmor},
    {"YTNK", Role::AirDefense},
};

constexpr UnitRole kBuildingRoles[] = {
    {"FACOMP", Role::AntiArmor},
    {"FACOMPAI", Role::AntiArmor},
    {"FASONI", Role::AntiInfantryByValue},
    {"GACPIL", Role::AntiInfantryByValue},
    {"GAGUN", Role::AntiArmor},
    {"GAPILL", Role::AntiInfantryByValue},
    {"GTGCAN", Role::AntiArmor},
    {"NAFTUR", Role::AntiInfantryByValue},
    {"NAHAMM", Role::AntiArmor},
    {"NALASR", Role::AntiInfantryByValue},
    {"YAGGUN", Role::AirDefense},
    {"YAHADE", Role::AntiArmor},
    {"YAHADEAI", Role::AntiArmor},
};

using WhatAmI = unsigned (__attribute__((thiscall)) *)(const void*);
using IsInAir = bool (__attribute__((thiscall)) *)(const void*);
using GetType = const void* (__attribute__((thiscall)) *)(const void*);
using SelectWeapon = int (__attribute__((thiscall)) *)(const void*, const void*);
using IsCloseEnough = bool (__attribute__((thiscall)) *)(const void*, const void*, int);
using GetWeapon = const void* const* (__attribute__((thiscall)) *)(const void*, int);
using GetCost = int (__attribute__((thiscall)) *)(const void*);

constexpr int CompareId(const char* actual, const char* expected)
{
    while (*expected && *actual == *expected)
    {
        ++actual;
        ++expected;
    }
    return static_cast<unsigned char>(*actual) - static_cast<unsigned char>(*expected);
}

bool SameId(const char* actual, const char* expected)
{
    return CompareId(actual, expected) == 0;
}

template<std::size_t Count>
constexpr bool RolesAreSorted(const UnitRole (&rules)[Count])
{
    for (std::size_t i = 1; i < Count; ++i)
        if (CompareId(rules[i - 1].id, rules[i].id) >= 0) return false;
    return true;
}

static_assert(RolesAreSorted(kInfantryRoles) && RolesAreSorted(kVehicleRoles) &&
    RolesAreSorted(kBuildingRoles));

template<std::size_t Count>
const UnitRole* FindRole(const UnitRole (&rules)[Count], const char* id)
{
    std::size_t first = 0;
    std::size_t last = Count;
    while (first < last)
    {
        const auto middle = first + (last - first) / 2;
        const int order = CompareId(id, rules[middle].id);
        if (order == 0) return &rules[middle];
        if (order < 0) last = middle;
        else first = middle + 1;
    }
    return nullptr;
}

const void* WeaponType(const void* attacker, int slot)
{
    if (slot < 0) return nullptr;
    const auto weapon = VirtualMethod<GetWeapon>(attacker, kGetWeapon)(attacker, slot);
    return weapon ? *weapon : nullptr;
}

Role GetGunnerRole(const void* transport)
{
    // Each of these three vehicles has one gunner. Other passengers can share the same weapon mode.
    if (Field<int>(transport, kPassengerCount) != 1) return Role::Unchanged;
    const auto passenger = Field<const void*>(transport, kFirstPassenger);
    if (!passenger || VirtualMethod<WhatAmI>(passenger, kWhatAmI)(passenger) != kInfantry)
        return Role::Unchanged;
    const auto type = VirtualMethod<GetType>(passenger, kGetType)(passenger);
    if (!type) return Role::Unchanged;
    const auto passengerId = static_cast<const char*>(type) + kTypeId;
    const bool sniper = SameId(passengerId, "SNIPE");
    const bool guardian = SameId(passengerId, "GGI");
    if (!sniper && !guardian && !SameId(passengerId, "GHOST")) return Role::Unchanged;

    const int slot = VirtualMethod<SelectWeapon>(transport, kSelectWeapon)(transport, transport);
    const auto weapon = WeaponType(transport, slot);
    if (!weapon) return Role::Unchanged;
    const auto weaponId = static_cast<const char*>(weapon) + kTypeId;
    if (guardian)
        return SameId(weaponId, "CRMissileLauncher") || SameId(weaponId, "CRMissileLauncherE")
            ? Role::ArmorThenBuilding : Role::Unchanged;
    if (sniper)
        return SameId(weaponId, "CRAWP") || SameId(weaponId, "CRAWPE")
            ? Role::AntiInfantryByValue : Role::Unchanged;
    return SameId(weaponId, "CRMP5") || SameId(weaponId, "CRMP5E")
        ? Role::AntiInfantry : Role::Unchanged;
}

bool HasNoEngineer(const void* transport)
{
    const int count = Field<int>(transport, kPassengerCount);
    auto passenger = Field<const void*>(transport, kFirstPassenger);
    for (int i = 0; i < count; ++i)
    {
        if (!passenger) return false;
        if (VirtualMethod<WhatAmI>(passenger, kWhatAmI)(passenger) == kInfantry)
        {
            const auto type = VirtualMethod<GetType>(passenger, kGetType)(passenger);
            if (!type || Field<BYTE>(type, kIsEngineer)) return false;
        }
        passenger = Field<const void*>(passenger, kNextObject);
    }
    return true;
}

template<std::size_t Count>
Role MatchRole(const UnitRole (&rules)[Count], const char* id, const void* attacker)
{
    const auto rule = FindRole(rules, id);
    if (!rule) return Role::Unchanged;
    if (rule->passengers == Passengers::Empty && Field<int>(attacker, kPassengerCount) != 0)
        return Role::Unchanged;
    if (rule->passengers == Passengers::NoEngineer && !HasNoEngineer(attacker))
        return Role::Unchanged;
    return rule->role == Role::Gunner ? GetGunnerRole(attacker) : rule->role;
}

Role GetRole(const void* attacker, const void* player)
{
    if (!player || Field<const void*>(attacker, kOwner) != player) return Role::Unchanged;

    const auto objectType = VirtualMethod<WhatAmI>(attacker, kWhatAmI)(attacker);
    if (objectType != kInfantry && objectType != kVehicle && objectType != kBuilding) return Role::Unchanged;
    const auto type = VirtualMethod<GetType>(attacker, kGetType)(attacker);
    if (!type) return Role::Unchanged;
    const auto id = static_cast<const char*>(type) + kTypeId;
    if (objectType == kInfantry) return MatchRole(kInfantryRoles, id, attacker);
    if (objectType == kVehicle) return MatchRole(kVehicleRoles, id, attacker);
    return MatchRole(kBuildingRoles, id, attacker);
}

Role OfflineRole(const void* attacker)
{
    const int mode = Read<int>(kSessionMode);
    return mode == 0 || mode == 5 ? GetRole(attacker, Read<const void*>(kCurrentPlayer)) : Role::Unchanged;
}

int ProbeVerses(const void* warhead, int armor)
{
    static HMODULE ares = nullptr;
    if (armor >= 11 && !ares)
    {
        ares = GetModuleHandleW(L"Ares.dll");
        if (!ares) return 0;
    }

    // At distance zero, a fixed base damage measures the live Verses multiplier.
    // Ares handles custom armor and its fallback chain inside the same calculation.
    using GetTotalDamage = int (__attribute__((fastcall)) *)(int, const void*, int, int);
    return reinterpret_cast<GetTotalDamage>(kGetTotalDamage)(kProbeDamage, warhead, armor, 0);
}

class VersesCache
{
public:
    void BeginPass()
    {
        if (++pass) return;
        for (auto& entry : entries) entry.pass = 0;
        ++pass;
    }

    int Get(const void* warhead, int armor)
    {
        const auto address = reinterpret_cast<ULONG_PTR>(warhead);
        auto& entry = entries[((address >> 4) ^ (address >> 13) ^ static_cast<unsigned>(armor)) & (kSlots - 1)];
        if (entry.pass != pass || entry.warhead != warhead || entry.armor != armor)
            entry = {warhead, armor, ProbeVerses(warhead, armor), pass};
        return entry.verses;
    }

private:
    struct Entry
    {
        const void* warhead;
        int armor;
        int verses;
        unsigned pass;
    };
    static constexpr unsigned kSlots = 32;
    Entry entries[kSlots]{};
    unsigned pass = 0;
};

// Keep probe results within one synchronous scan or dispatch pass.
VersesCache networkVerses;

int InRangeVerses(const void* attacker, const void* target, const void* targetType, Role role,
    VersesCache* cache)
{
    int index = VirtualMethod<SelectWeapon>(attacker, kSelectWeapon)(attacker, target);
    if (index < 0) return 0;

    // The first and last gattling stages only charge. Rank with the shot from the middle stage.
    if (role == Role::Prometheus) index = kPrometheusBlastSlot + (index & 1);
    const auto weapon = WeaponType(attacker, index);
    if (!weapon) return 0;
    if (role == Role::Prometheus && !SameId(static_cast<const char*>(weapon) + kTypeId, "PrometheusBlast"))
        return 0;

    if (!VirtualMethod<IsCloseEnough>(attacker, kIsCloseEnough)(attacker, target, index)) return 0;
    const auto warhead = Field<const void*>(weapon, kWarhead);
    const int armor = Field<int>(targetType, kArmor);
    if (!warhead || armor < 0) return 0;
    return cache ? cache->Get(warhead, armor) : ProbeVerses(warhead, armor);
}

int ValueScore(const void* targetType, int verses, int nativeScore)
{
    const int cost = VirtualMethod<GetCost>(targetType, kGetCost)(targetType);
    const int boundedCost = cost > kValueCostLimit ? kValueCostLimit : cost < 0 ? 0 : cost;
    const int boundedVerses = verses > kValueVersesLimit ? kValueVersesLimit : verses;
    const int boundedNative = nativeScore > kValueNativeScoreLimit ? kValueNativeScoreLimit : nativeScore;
    return boundedCost * kValueCostScale + boundedVerses * kValueVersesScale + boundedNative;
}

TargetType ClassifyTarget(const void* target, unsigned kind)
{
    if (kind == kBuilding) return TargetType::Building;
    if (kind != kInfantry && kind != kVehicle && kind != kAircraft) return TargetType::Other;
    // Flying infantry and jumpjet vehicles share the same airborne priority.
    if (VirtualMethod<IsInAir>(target, kIsInAir)(target)) return TargetType::Air;
    return kind == kInfantry ? TargetType::Infantry : TargetType::Vehicle;
}

TargetType PreferredTarget(Role role)
{
    if (role == Role::AntiArmor || role == Role::Prometheus) return TargetType::Vehicle;
    if (role == Role::AntiAir) return TargetType::Air;
    return TargetType::Infantry;
}
bool UsesOrderedValue(Role role)
{
    return role == Role::Siege || role == Role::AirDefense || role == Role::AirThenInfantry;
}

int TargetTypeBand(TargetType kind, Role role)
{
    if (role == Role::ArmorThenBuilding)
    {
        const int priority = kind == TargetType::Vehicle ? 2 : kind == TargetType::Building ? 1 : 0;
        return kInRangeScore + priority * kOrderedTypeBand;
    }

    if (UsesOrderedValue(role))
    {
        const auto first = role == Role::Siege ? TargetType::Building : TargetType::Air;
        int priority = 0;
        if (kind == first) priority = 3;
        else if (kind == TargetType::Infantry) priority = 2;
        else if (kind == TargetType::Vehicle && role != Role::AirThenInfantry) priority = 1;
        return kInRangeScore + priority * kOrderedTypeBand;
    }
    return kind == PreferredTarget(role) ? 2 * kRangeBand : kRangeBand;
}

int RankTarget(const void* attacker, const void* target, unsigned type, Role role, int nativeScore,
    int band = 0, VersesCache* cache = nullptr)
{
    const auto targetType = VirtualMethod<GetType>(target, kGetType)(target);
    const int verses = targetType ? InRangeVerses(attacker, target, targetType, role, cache) : 0;
    if (verses <= 0) return nativeScore;

    if (!band) band = TargetTypeBand(ClassifyTarget(target, type), role);
    if (role == Role::AntiInfantryByValue) return band + ValueScore(targetType, verses, nativeScore);
    // Halve scores for roles with more than two type bands.
    if (UsesOrderedValue(role)) return band + ValueScore(targetType, verses, nativeScore) / 2;
    const int boundedVerses = verses > kVersesLimit ? kVersesLimit : verses;
    const int weaponScore = boundedVerses * (kNativeScoreLimit + 1) + nativeScore;
    return band + (role == Role::ArmorThenBuilding ? weaponScore / 2 : weaponScore);
}

constexpr unsigned kFrame = 0xA8ED84;
constexpr unsigned kScenarioStarted = 0xA8ED5C;
constexpr unsigned kObserver = 0xAC1198;
constexpr unsigned kHouseIndex = 0x30;
constexpr unsigned kTarget = 0x2B4;
constexpr unsigned kMission = 0xAC;
constexpr unsigned kQueuedMission = 0xB4;
constexpr unsigned kForceDestinationUpdate = 0x1F8;
constexpr unsigned kPlanningPathIndex = 0x520;
constexpr unsigned kDestination = 0x5A4;
constexpr unsigned kNavQueueCount = 0x5BC;
constexpr unsigned kMegaDestination = 0x5C8;
constexpr unsigned kMegaTarget = 0x5CC;
constexpr unsigned kOutCount = 0xA802C8;
constexpr unsigned kDoList = 0x8B41F8;
constexpr unsigned kDoCapacity = 128 * 128;
constexpr unsigned kClickedMission = 0x378;
constexpr unsigned kSetDestination = 0x480;
constexpr unsigned kUnitSetDestination = 0x741970;
constexpr unsigned kOpportunityFire = 0x6AF;
constexpr unsigned kDeployToFire = 0xE12;
constexpr unsigned kQueueMegaMission = 0x646E90;
constexpr unsigned kTargetFromObject = 0x6E6AB0;
constexpr unsigned kTargetAsTechno = 0x6E6F20;
constexpr unsigned kGetFireError = 0x3C0;
constexpr unsigned kIsAlliedWith = 0x4F9A50;
constexpr int kAttack = 1;
constexpr int kMove = 2;
constexpr int kAttackMove = 29;
constexpr unsigned kCell = 11;

using IsAlliedWith = bool (__attribute__((thiscall)) *)(const void*, const void*);
using GetFireError = int (__attribute__((thiscall)) *)(const void*, const void*, int, bool);
using ClickedMission = bool (__attribute__((thiscall)) *)(void*, int, const void*, const void*, const void*);

#pragma pack(push, 1)
struct ObjectTarget { int id; BYTE kind; };

enum class EventType : BYTE {
    PowerOn = 1, PowerOff = 2, MegaMission = 4, MegaMissionF = 5,
    Idle = 6, Scatter = 7, Deploy = 9, Detonate = 10, Repair = 21, Sell = 22
};

struct QueuedEvent
{
    EventType type;
    BYTE executed;
    signed char house;
    unsigned frame;
    ObjectTarget recipient; // First part of the payload for the events above.
    BYTE rest[99];
};
#pragma pack(pop)
static_assert(sizeof(ObjectTarget) == 5 && sizeof(QueuedEvent) == 111 &&
    offsetof(QueuedEvent, recipient) == 7);

struct ExecutionQueue
{
    unsigned count, head, tail;
    QueuedEvent events[kDoCapacity];
};
static_assert(offsetof(ExecutionQueue, events) == 12);

enum class Motion { Guard, AttackMove, Move };

struct Scan
{
    const void* attacker;
    const void* networkPlayer;
    const void* best;
    const void* destination;
    Role role;
    unsigned entryStack;
    int score;
    int bestBand;
    bool offlineRoleKnown;
    Motion motion;
};

struct PendingAttack
{
    ObjectTarget attacker, original, preferred;
    ObjectTarget destination;
    unsigned frame;
    Motion motion;
};

Scan scan{};
constexpr unsigned kPendingCapacity = 16;
PendingAttack pending[kPendingCapacity]{};
unsigned pendingCount = 0;
unsigned lastDispatchFrame = ~0u;

Role OfflineScanRole(const void* attacker, unsigned stack)
{
    if (scan.networkPlayer) return Role::Unchanged;
    if (scan.attacker != attacker || stack >= scan.entryStack) return OfflineRole(attacker);
    if (!scan.offlineRoleKnown)
    {
        scan.role = GetRole(attacker, Read<const void*>(kCurrentPlayer));
        scan.offlineRoleKnown = true;
    }
    return scan.role;
}

bool SameTarget(const ObjectTarget& a, const ObjectTarget& b)
{
    return a.id == b.id && a.kind == b.kind;
}

bool IsCommandToUnit(EventType type)
{
    switch (type)
    {
        case EventType::MegaMission:
        case EventType::MegaMissionF:
        case EventType::Idle:
        case EventType::Scatter:
        case EventType::Deploy:
        case EventType::Detonate:
        case EventType::PowerOn:
        case EventType::PowerOff:
        case EventType::Repair:
        case EventType::Sell:
            return true;
        default:
            return false;
    }
}

void CancelPendingForNativeCommands(const ExecutionQueue& queue, int house)
{
    if (queue.count > kDoCapacity || queue.head >= kDoCapacity)
    {
        pendingCount = 0;
        return;
    }

    // A command can already be scheduled for a future frame while OutList is empty.
    bool cancelled[kPendingCapacity]{};
    unsigned remaining = pendingCount;
    for (unsigned i = 0; i < queue.count && remaining; ++i)
    {
        const auto& event = queue.events[(queue.head + i) & (kDoCapacity - 1)];
        if ((event.executed & 1) || event.house != house || !IsCommandToUnit(event.type)) continue;
        for (unsigned j = 0; j < pendingCount; ++j)
        {
            if (cancelled[j] || !SameTarget(event.recipient, pending[j].attacker)) continue;
            cancelled[j] = true;
            --remaining;
            break;
        }
    }
    unsigned kept = 0;
    for (unsigned i = 0; i < pendingCount; ++i)
        if (!cancelled[i]) pending[kept++] = pending[i];
    pendingCount = kept;
}

bool MultiplayerEnabled()
{
    static int enabled = -1;
    if (enabled >= 0) return enabled != 0;
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    while (length && length < MAX_PATH && path[length - 1] != L'\\') --length;
    constexpr wchar_t ini[] = L"SA_FireControl.ini";
    enabled = 0;
    if (!length || length + sizeof(ini) / sizeof(wchar_t) > MAX_PATH) return false;
    lstrcpyW(path + length, ini);
    const DWORD attributes = GetFileAttributesW(path);
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY))
        lstrcpyW(path + length, L"SA_CS.ini");
    enabled = GetPrivateProfileIntW(L"FireControl", L"EnableMultiplayer", 1, path) == 1;
    return enabled != 0;
}

const void* NetworkPlayer(int mode)
{
    if ((mode != 3 && mode != 4) || !Read<BYTE>(kScenarioStarted) || !MultiplayerEnabled()) return nullptr;
    const auto player = Read<const void*>(kCurrentPlayer);
    return player == Read<const void*>(kObserver) ? nullptr : player;
}

bool Alive(const void* obj)
{
    return obj && (Field<BYTE>(obj, 0x14) & 1) && Field<BYTE>(obj, 0x90) &&
        !Field<BYTE>(obj, 0x81) && Field<int>(obj, 0x6C) > 0;
}

bool Standing(const void* unit)
{
    return !(Field<BYTE>(unit, 0x14) & 4) || !Field<const void*>(unit, kDestination);
}

bool Guarding(const void* unit)
{
    const int mission = Field<int>(unit, kMission);
    return mission == 5 || mission == 11;
}

const void* GroundAttackMoveDestination(const void* unit)
{
    // Reissuing the native CS event resets the active navigation queue.
    if (Field<const void*>(unit, kMegaTarget) ||
        Field<int>(unit, kNavQueueCount) || Field<int>(unit, kPlanningPathIndex) != -1) return nullptr;
    const auto destination = Field<const void*>(unit, kMegaDestination);
    if (!destination || VirtualMethod<WhatAmI>(destination, kWhatAmI)(destination) != kCell) return nullptr;
    return destination;
}

const void* MovingFireDestination(const void* unit)
{
    // The stock UnitClass setter leaves an equal destination in place in this state.
    if (Field<int>(unit, kMission) != kMove || Field<BYTE>(unit, kForceDestinationUpdate) ||
        Field<unsigned>(Field<const void*>(unit, 0), kSetDestination) != kUnitSetDestination ||
        Field<int>(unit, kNavQueueCount) || Field<int>(unit, kPlanningPathIndex) != -1) return nullptr;
    const auto type = VirtualMethod<GetType>(unit, kGetType)(unit);
    if (!type || !Field<BYTE>(type, kOpportunityFire) || Field<BYTE>(type, kDeployToFire)) return nullptr;
    const auto destination = Field<const void*>(unit, kDestination);
    if (!destination || VirtualMethod<WhatAmI>(destination, kWhatAmI)(destination) != kCell) return nullptr;
    return destination;
}

bool Hostile(const void* player, const void* target)
{
    return !reinterpret_cast<IsAlliedWith>(kIsAlliedWith)(player, Field<const void*>(target, kOwner));
}

ObjectTarget EncodeTarget(const void* target)
{
    using Encode = ObjectTarget* (__attribute__((thiscall)) *)(ObjectTarget*, const void*);
    ObjectTarget result{};
    reinterpret_cast<Encode>(kTargetFromObject)(&result, target);
    return result;
}

void* ResolveTarget(ObjectTarget& target)
{
    using Resolve = void* (__attribute__((thiscall)) *)(ObjectTarget*);
    return reinterpret_cast<Resolve>(kTargetAsTechno)(&target);
}

void LogNetworkAttack(Motion motion)
{
#ifndef SA_FIRECONTROL_NO_LOG
    const auto file = CreateFileW(L"SA_FireControl.log", FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    const char* message = motion == Motion::Move ? "SA_FireControl: Queued native multiplayer moving fire-control attack.\r\n" :
        motion == Motion::AttackMove ? "SA_FireControl: Queued native multiplayer CS fire-control attack.\r\n" :
        "SA_FireControl: Queued native multiplayer fire-control attack.\r\n";
    DWORD written = 0;
    WriteFile(file, message, lstrlenA(message), &written, nullptr);
    CloseHandle(file);
#else
    (void)motion;
#endif
}
}

extern "C" __declspec(dllexport) DWORD __cdecl SA_FireControl_RankTarget(const Registers* regs)
{
    auto& score = *reinterpret_cast<int*>(regs->ebp);
    if (!score) return 0;
    const auto attacker = reinterpret_cast<const void*>(regs->edi);
    const auto target = reinterpret_cast<const void*>(regs->esi);
    if (scan.networkPlayer && scan.attacker == attacker && regs->esp < scan.entryStack)
    {
        // Observe native candidates. Do not alter the simulation's target choice on this peer.
        if (Alive(target))
        {
            const int band = TargetTypeBand(ClassifyTarget(target, regs->ebx), scan.role);
            // Lower bands cannot overtake an in-range candidate in a higher band.
            if (band < scan.bestBand || !Hostile(scan.networkPlayer, target)) return 0;
            const int rank = RankTarget(attacker, target, regs->ebx, scan.role, 1, band, &networkVerses);
            if (rank > scan.score)
            {
                scan.best = target;
                scan.score = rank;
                scan.bestBand = band;
            }
        }
        return 0;
    }

    const Role role = OfflineScanRole(attacker, regs->esp);
    if (role == Role::Unchanged) return 0;
    const int nativeScore = score > kNativeScoreLimit ? kNativeScoreLimit : score < 1 ? 1 : score;
    score = RankTarget(attacker, target, regs->ebx, role, nativeScore);
    return 0;
}

extern "C" __declspec(dllexport) DWORD __cdecl SA_FireControl_FinishThreatScan(const Registers* regs)
{
    const auto attacker = reinterpret_cast<const void*>(regs->esi);
    // The native scan can return after the inner rings. Check the rest of its existing
    // scan area so an in-range priority target on an outer ring can still win.
    return OfflineScanRole(attacker, regs->esp) == Role::Unchanged ? 0 : kContinueThreatScan;
}

extern "C" __declspec(dllexport) DWORD __cdecl SA_FireControl_BeginThreatScan(const Registers* regs)
{
    scan = {};
    const auto attacker = reinterpret_cast<const void*>(regs->ecx);
    const int mode = Read<int>(kSessionMode);
    if (mode == 0 || mode == 5)
    {
        scan.attacker = attacker;
        scan.entryStack = regs->esp;
        return 0;
    }

    const auto player = NetworkPlayer(mode);
    if (!player || !Alive(attacker) || Field<const void*>(attacker, kOwner) != player ||
        Field<const void*>(attacker, kTarget) || Field<int>(attacker, kQueuedMission) != -1) return 0;

    const auto motion = IsInAttackMove(attacker) ? Motion::AttackMove :
        Field<int>(attacker, kMission) == kMove ? Motion::Move : Motion::Guard;
    const auto destination = motion == Motion::AttackMove ? GroundAttackMoveDestination(attacker) :
        motion == Motion::Move ? MovingFireDestination(attacker) : nullptr;
    if (motion == Motion::Guard ? !Guarding(attacker) || !Standing(attacker) : !destination) return 0;

    const Role role = GetRole(attacker, player);
    if (role != Role::Unchanged)
    {
        networkVerses.BeginPass();
        scan = {attacker, player, nullptr, destination, role, regs->esp, kNativeScoreLimit, 0, false, motion};
    }
    return 0;
}

extern "C" __declspec(dllexport) DWORD __cdecl SA_FireControl_EndThreatScan(const Registers* regs)
{
    if (!scan.attacker || regs->esp + 0x6C != scan.entryStack) return 0;
    const auto finished = scan;
    scan = {};
    if (!finished.networkPlayer) return 0;
    // The other exits return no object or return a cell.
    if (regs->origin != 0x6F9B49 && regs->origin != 0x6F9DA5) return 0;
    const auto original = reinterpret_cast<const void*>(regs->origin == 0x6F9B49 ? regs->ebx : regs->eax);
    if (!finished.best || finished.best == original || !Alive(original) || pendingCount == kPendingCapacity) return 0;
    const auto kind = VirtualMethod<WhatAmI>(original, kWhatAmI)(original);
    const int band = TargetTypeBand(ClassifyTarget(original, kind), finished.role);
    if (band >= finished.bestBand &&
        RankTarget(finished.attacker, original, kind, finished.role, 1, band, &networkVerses) >= finished.score)
        return 0;

    const auto attacker = EncodeTarget(finished.attacker);
    for (unsigned i = 0; i < pendingCount; ++i)
        if (SameTarget(pending[i].attacker, attacker)) return 0;
    pending[pendingCount++] = {attacker, EncodeTarget(original), EncodeTarget(finished.best),
        EncodeTarget(finished.destination), Read<unsigned>(kFrame), finished.motion};
    return 0;
}

extern "C" __declspec(dllexport) DWORD __cdecl SA_FireControl_SendNetworkAttacks(const Registers*)
{
    if (!pendingCount) return 0;
    const auto player = NetworkPlayer(Read<int>(kSessionMode));
    if (!player) { pendingCount = 0; return 0; }

    const unsigned frame = Read<unsigned>(kFrame);
    const bool maySend = frame != lastDispatchFrame && !Read<unsigned>(kOutCount);
    if (maySend)
    {
        CancelPendingForNativeCommands(*reinterpret_cast<const ExecutionQueue*>(kDoList),
            Field<int>(player, kHouseIndex));
        networkVerses.BeginPass();
    }
    unsigned kept = 0, sent = 0;
    for (unsigned i = 0; i < pendingCount; ++i)
    {
        auto order = pending[i];
        if (frame - order.frame > 2) continue;
        if (!maySend || frame == order.frame || sent == 4)
        {
            pending[kept++] = order;
            continue;
        }

        auto unit = ResolveTarget(order.attacker);
        const auto original = ResolveTarget(order.original);
        const auto preferred = ResolveTarget(order.preferred);
        if (!Alive(unit) || Field<const void*>(unit, kOwner) != player || !Alive(original) ||
            Field<const void*>(unit, kTarget) != original || !Alive(preferred) ||
            !Hostile(player, preferred)) continue;
        const int mission = Field<int>(unit, kMission);
        const int queued = Field<int>(unit, kQueuedMission);
        const bool attackMove = order.motion == Motion::AttackMove;
        if (attackMove != IsInAttackMove(unit)) continue;
        const auto destination = attackMove ? GroundAttackMoveDestination(unit) :
            order.motion == Motion::Move ? MovingFireDestination(unit) : nullptr;
        if (order.motion != Motion::Guard &&
            (!destination || !SameTarget(EncodeTarget(destination), order.destination))) continue;
        if (attackMove)
        {
            if ((mission != kMove && mission != kAttack && !Guarding(unit)) ||
                (queued != -1 && queued != kAttack && queued != kMove)) continue;
        }
        else if (order.motion == Motion::Move)
        {
            if (queued != -1) continue;
        }
        else if (!Standing(unit) || (!Guarding(unit) && mission != kAttack) ||
            (queued != -1 && queued != kAttack)) continue;

        const int slot = VirtualMethod<SelectWeapon>(unit, kSelectWeapon)(unit, preferred);
        if (slot < 0 || !WeaponType(unit, slot) ||
            !VirtualMethod<IsCloseEnough>(unit, kIsCloseEnough)(unit, preferred, slot)) continue;
        const int error = VirtualMethod<GetFireError>(unit, kGetFireError)(unit, preferred, slot, false);
        if (error != 0 && error != 2 && error != 3 && error != 4 && !(attackMove && error == 7)) continue;

        const auto role = GetRole(unit, player);
        if (role == Role::Unchanged) continue;
        const auto preferredKind = VirtualMethod<WhatAmI>(preferred, kWhatAmI)(preferred);
        const int preferredBand = TargetTypeBand(ClassifyTarget(preferred, preferredKind), role);
        const int preferredRank = RankTarget(unit, preferred, preferredKind, role, 1, preferredBand, &networkVerses);
        if (preferredRank < preferredBand) continue;
        const auto originalKind = VirtualMethod<WhatAmI>(original, kWhatAmI)(original);
        const int originalBand = TargetTypeBand(ClassifyTarget(original, originalKind), role);
        if (originalBand >= preferredBand &&
            preferredRank <= RankTarget(unit, original, originalKind, role, 1, originalBand, &networkVerses))
            continue;

        const unsigned before = Read<unsigned>(kOutCount);
        if (order.motion == Motion::Move)
        {
            // Bypass keyboard modifiers. Queue the same native Move with its existing destination.
            using QueueMission = bool (__attribute__((fastcall)) *)(int, const ObjectTarget*,
                int, unsigned, const ObjectTarget*);
            reinterpret_cast<QueueMission>(kQueueMegaMission)(kMove, &order.preferred,
                order.attacker.id, order.attacker.kind, &order.destination);
        }
        else
        {
            VirtualMethod<ClickedMission>(unit, kClickedMission)(unit,
                attackMove ? kAttackMove : kAttack, preferred, destination, nullptr);
        }
        if (Read<unsigned>(kOutCount) > before)
        {
            ++sent;
            lastDispatchFrame = frame;
            LogNetworkAttack(order.motion);
        }
    }
    pendingCount = kept;
    return 0;
}
