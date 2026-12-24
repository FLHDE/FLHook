#pragma once

#include <FLHook/Windows.hpp>

#include <array>
#include <memory>

/** @brief Replaces a function of the game, and can still call the original one. */
template<typename CallSig>
class FunctionDetour final
{
	CallSig originalFunc;
	PBYTE data;
	std::allocator<unsigned char> alloc;

	FunctionDetour(const FunctionDetour&) = delete;
	FunctionDetour& operator=(FunctionDetour) = delete;

  public:
	/**
	 * @brief The function of the game that can be replaced.
	 * @return The function.
	 */
	CallSig GetOriginalFunc() { return originalFunc; }

	explicit FunctionDetour(CallSig origFunc) : originalFunc(origFunc) { data = alloc.allocate(5); }
	~FunctionDetour() { alloc.deallocate(data, 5); }

	/**
	 * @brief Lets every call of the function go to another one.
	 * @param hookedFunc The other function.
	 */
	void Detour(const CallSig hookedFunc)
	{
		DWORD dwOldProtection = 0;
		std::array<byte, 5> bPatch {};
		bPatch[0] = 0xE9; // the instruction jmp
		VirtualProtect((void*)originalFunc, 5, PAGE_EXECUTE_READWRITE, &dwOldProtection);
		DWORD dwRelativeAddress = (DWORD)hookedFunc - (DWORD)originalFunc - 5; // It needs the distance from its own end
		memcpy(&bPatch[1], &dwRelativeAddress, 4);
		memcpy(data, originalFunc, 5);
		memcpy(originalFunc, bPatch.data(), 5);
		VirtualProtect((void*)originalFunc, 5, dwOldProtection, nullptr);
	}

	/** @brief Puts the function back, for example to call it. */
	void UnDetour()
	{
		DWORD dwOldProtection = 0;
		VirtualProtect((void*)originalFunc, 5, PAGE_EXECUTE_READWRITE, &dwOldProtection);
		memcpy(originalFunc, data, 5);
		VirtualProtect((void*)originalFunc, 5, dwOldProtection, nullptr);
	}
};
