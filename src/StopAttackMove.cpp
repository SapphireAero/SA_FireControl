#include "Syringe.h"

namespace
{
constexpr unsigned kSessionModeAddress = 0xA8B238;
constexpr unsigned kObjectFlags = 0x14;
constexpr unsigned kFootClassFlag = 4;
constexpr unsigned kMegaMissionIsAttackMove = 0x4C4;
constexpr unsigned kClearMegaMissionData = 0x4A8;

enum class SessionMode : int { Campaign = 0, Skirmish = 5 };

#ifndef SA_FIRECONTROL_NO_LOG
void LogFirstCancellation()
{
    static bool logged = false;
    if (logged) return;
    const auto file = CreateFileW(L"SA_FireControl.log", FILE_APPEND_DATA, FILE_SHARE_READ,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    constexpr char message[] = "SA_FireControl: Stop cancelled an active attack-move task.\r\n";
    DWORD written = 0;
    logged = WriteFile(file, message, sizeof(message) - 1, &written, nullptr) != FALSE;
    CloseHandle(file);
}
#endif
}

bool IsInAttackMove(const void* unit)
{
    if (!(Field<BYTE>(unit, kObjectFlags) & kFootClassFlag)) return false;
    using IsAttackMove = bool (__attribute__((thiscall)) *)(const void*);
    return VirtualMethod<IsAttackMove>(unit, kMegaMissionIsAttackMove)(unit);
}

extern "C" __declspec(dllexport) DWORD __cdecl SA_FireControl_StopAttackMove(const Registers* regs)
{
    // A simulation change requires agreement between peers. Keep the first version offline.
    const auto mode = Read<SessionMode>(kSessionModeAddress);
    if (mode != SessionMode::Campaign && mode != SessionMode::Skirmish) return 0;

    const auto unit = reinterpret_cast<unsigned char*>(regs->esi);
    if (!IsInAttackMove(unit)) return 0;

    using ClearMegaMission = void (__attribute__((thiscall)) *)(void*);
    VirtualMethod<ClearMegaMission>(unit, kClearMegaMissionData)(unit);
#ifndef SA_FIRECONTROL_NO_LOG
    LogFirstCancellation();
#endif
    return 0; // Run the original Stop handler to finish stopping the unit.
}
