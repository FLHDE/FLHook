#pragma once

// Reading and changing the memory of the server

#include <FLHook/Types.hpp>
#include <FLHook/Windows.hpp>

#include <algorithm>

/**
 * @brief Reverses the order of the bytes in each group of four.
 * @param data The bytes.
 * @param length The number of bytes. Nothing happens if it is not a multiple of four.
 */
inline void SwapBytes(char* data, uint length)
{
	if (length % 4)
		return;

	for (uint i = 0; i < length; i += 4)
		std::reverse(data + i, data + i + 4);
}

/**
 * @brief Finds an address in a DLL or in the server itself.
 * @param module The DLL.
 * @param offset The distance from where it was loaded.
 * @return The address.
 */
inline char* ModuleAddress(void* module, DWORD offset)
{
	return static_cast<char*>(module) + offset;
}

/**
 * @brief Calls a function of the game that belongs to an object, for example one that has no name.
 * @param function The address of the function.
 * @param object The object.
 * @param arguments The arguments of the function.
 * @return What the function returns.
 */
template<typename Return, typename... Arguments>
Return CallMember(const void* function, const void* object, Arguments... arguments)
{
	return reinterpret_cast<Return(__thiscall*)(const void*, Arguments...)>(const_cast<void*>(function))(object, arguments...);
}

/**
 * @brief Calls a virtual function of the game that belongs to an object.
 * @param offset The place of the function in the table of the object, in bytes.
 * @param object The object.
 * @param arguments The arguments of the function.
 * @return What the function returns.
 */
template<typename Return, typename... Arguments>
Return CallVirtual(DWORD offset, const void* object, Arguments... arguments)
{
	const char* table = *static_cast<const char* const*>(object);
	return CallMember<Return>(*reinterpret_cast<const void* const*>(table + offset), object, arguments...);
}

/**
 * @brief Changes the memory of the server, also where it is write-protected.
 * @param address The address.
 * @param memory The new bytes.
 * @param size The number of bytes.
 */
inline void WriteProcMem(void* address, const void* memory, int size)
{
	HANDLE process = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, GetCurrentProcessId());
	DWORD oldProtection = 0;
	VirtualProtectEx(process, address, size, PAGE_EXECUTE_READWRITE, &oldProtection);
	WriteProcessMemory(process, address, memory, size, nullptr);
	CloseHandle(process);
}

/**
 * @brief Reads the memory of the server.
 * @param address The address.
 * @param memory Receives the bytes.
 * @param size The number of bytes.
 */
inline void ReadProcMem(void* address, void* memory, int size)
{
	HANDLE process = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, GetCurrentProcessId());
	DWORD oldProtection = 0;
	VirtualProtectEx(process, address, size, PAGE_EXECUTE_READWRITE, &oldProtection);
	ReadProcessMemory(process, address, memory, size, nullptr);
	CloseHandle(process);
}

/**
 * @brief Changes a call or a jump, so that it goes to another function.
 * @param module The DLL that contains it.
 * @param installAddress The distance of the call from where the DLL was loaded.
 * @param hookFunction The function that is called from now on.
 * @return The function that was called before.
 */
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
