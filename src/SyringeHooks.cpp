#include "Syringe.h"

namespace
{
struct Hook
{
    unsigned address;
    unsigned size;
    const char* name;
    unsigned reserved;
};

const Hook hooks[] __attribute__((section(".syhks00"), used, aligned(16))) = {
    {0x4C75DA, 6, "SA_FireControl_StopAttackMove", 0}, // Native Idle event.
    {0x6F8928, 5, "SA_FireControl_RankTarget", 0}, // Native candidate score, before its final validity check.
    {0x6F9AEE, 6, "SA_FireControl_FinishThreatScan", 0}, // Before GreatestThreat checks for an inner-ring return.
    {0x6F8DF0, 9, "SA_FireControl_BeginThreatScan", 0},
    {0x6F8E38, 6, "SA_FireControl_EndThreatScan", 0},
    {0x6F9B49, 5, "SA_FireControl_EndThreatScan", 0},
    {0x6F9B64, 7, "SA_FireControl_EndThreatScan", 0},
    {0x6F9DA5, 7, "SA_FireControl_EndThreatScan", 0},
    {0x55D3C0, 6, "SA_FireControl_SendNetworkAttacks", 0}, // Main loop before native event processing.
    {0x736480, 6, "SA_FireControl_AcquireRepairTarget", 0}, // UnitClass::Update, after FootClass::Update.
};

struct HandshakeInfo
{
    int cbSize;
    int numHooks;
    unsigned checksum;
    DWORD exeFilesize;
    DWORD exeTimestamp;
    unsigned exeCRC;
    int messageCapacity;
    char* message;
};

static_assert(sizeof(Hook) == 16 && sizeof(HandshakeInfo) == 32);
}

extern "C" __declspec(dllexport) HRESULT __cdecl SyringeHandshake(HandshakeInfo* info)
{
    if (!info || info->cbSize < static_cast<int>(sizeof(HandshakeInfo))) return E_FAIL;
    const bool supported = info->exeFilesize == 4816864 && info->exeTimestamp == 0x3BDF544E &&
        info->exeCRC == 0x1B499086;
    if (info->message && info->messageCapacity > 0)
        lstrcpynA(info->message, supported ? "SA_FireControl 1.0.0" :
            "SA_FireControl requires the Mental Omega 3.3.6 game executable", info->messageCapacity);
    return supported ? S_OK : S_FALSE;
}

extern "C" BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID)
{
    return TRUE;
}
