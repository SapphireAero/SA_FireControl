#pragma once

#include <cstddef>
#include <windows.h>

struct Registers
{
    DWORD origin;
    DWORD flags;
    DWORD edi;
    DWORD esi;
    DWORD ebp;
    DWORD esp;
    DWORD ebx;
    DWORD edx;
    DWORD ecx;
    DWORD eax;

    template<class T>
    T Stack(unsigned offset) const
    {
        return *reinterpret_cast<const T*>(esp + offset);
    }
};

static_assert(offsetof(Registers, esi) == 12 && offsetof(Registers, eax) == 36);

template<class T>
T Read(unsigned address)
{
    return *reinterpret_cast<const T*>(address);
}

template<class T>
T Field(const void* object, unsigned offset)
{
    return *reinterpret_cast<const T*>(static_cast<const unsigned char*>(object) + offset);
}

template<class Function>
Function VirtualMethod(const void* object, unsigned offset)
{
    return Field<Function>(Field<const void*>(object, 0), offset);
}

bool IsInAttackMove(const void* unit);
