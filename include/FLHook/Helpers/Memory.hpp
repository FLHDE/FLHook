#pragma once

// Reading and changing the memory of the server

#include <FLHook/Types.hpp>
#include <FLHook/Windows.hpp>

#include <algorithm>

/// Reverses the order of the bytes in each group of four
inline void SwapBytes(char* data, uint length)
{
	if (length % 4)
		return;

	for (uint i = 0; i < length; i += 4)
		std::reverse(data + i, data + i + 4);
}

/// An address in a DLL or in the server itself, as the distance from where it was loaded
inline char* ModuleAddress(void* module, DWORD offset)
{
	return static_cast<char*>(module) + offset;
}

/// Calls a function of the game that belongs to an object, for example one that has no name.
template<typename Return, typename... Arguments>
Return CallMember(const void* function, const void* object, Arguments... arguments)
{
	return reinterpret_cast<Return(__thiscall*)(const void*, Arguments...)>(const_cast<void*>(function))(object, arguments...);
}

/// The same for a virtual function. The offset is its place in the table of functions.
template<typename Return, typename... Arguments>
Return CallVirtual(DWORD offset, const void* object, Arguments... arguments)
{
	const char* table = *static_cast<const char* const*>(object);
	return CallMember<Return>(*reinterpret_cast<const void* const*>(table + offset), object, arguments...);
}

inline void WriteProcMem(void* pAddress, const void* pMem, int iSize)
{
	HANDLE hProc = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, GetCurrentProcessId());
	DWORD dwOld = 0;
	VirtualProtectEx(hProc, pAddress, iSize, PAGE_EXECUTE_READWRITE, &dwOld);
	WriteProcessMemory(hProc, pAddress, pMem, iSize, nullptr);
	CloseHandle(hProc);
}

inline void ReadProcMem(void* pAddress, void* pMem, int iSize)
{
	HANDLE hProc = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, GetCurrentProcessId());
	DWORD dwOld = 0;
	VirtualProtectEx(hProc, pAddress, iSize, PAGE_EXECUTE_READWRITE, &dwOld);
	ReadProcessMemory(hProc, pAddress, pMem, iSize, nullptr);
	CloseHandle(hProc);
}

/// Changes a call or a jump in a module, so that it goes to another function. Returns the function to which it went before.
template<typename T>
FARPROC PatchCallAddr(void* module, DWORD installAddress, T* hookFunction)
{
	// The address is given as the distance from the next instruction
	char* target = ModuleAddress(module, installAddress + 1);
	char* next = target + 4;

	DWORD oldOffset = 0;
	ReadProcMem(target, &oldOffset, 4);

	const DWORD newOffset = reinterpret_cast<DWORD>(hookFunction) - reinterpret_cast<DWORD>(next);
	WriteProcMem(target, &newOffset, 4);

	return reinterpret_cast<FARPROC>(next + oldOffset);
}
