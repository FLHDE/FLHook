#pragma once

#include <FLHook/Windows.hpp>

#include <array>
#include <memory>

/** @brief Replaces a function of the game, and can still call the original one. */
template<typename CallSig>
class FunctionDetour final
{
	CallSig originalFunction;
	PBYTE data;
	std::allocator<unsigned char> alloc;

	FunctionDetour(const FunctionDetour&) = delete;
	FunctionDetour& operator=(FunctionDetour) = delete;

  public:
	/**
	 * @brief The function of the game that can be replaced.
	 * @return The function.
	 */
	CallSig GetOriginalFunc() { return originalFunction; }

	explicit FunctionDetour(CallSig originalFunction) : originalFunction(originalFunction) { data = alloc.allocate(5); }
	~FunctionDetour() { alloc.deallocate(data, 5); }

	/**
	 * @brief Lets every call of the function go to another one.
	 * @param hookedFunction The other function.
	 */
	void Detour(const CallSig hookedFunction)
	{
		DWORD oldProtection = 0;
		std::array<byte, 5> patch {};
		patch[0] = 0xE9; // the instruction jmp
		VirtualProtect((void*)originalFunction, 5, PAGE_EXECUTE_READWRITE, &oldProtection);
		DWORD relativeAddress = (DWORD)hookedFunction - (DWORD)originalFunction - 5; // It needs the distance from its own end
		memcpy(&patch[1], &relativeAddress, 4);
		memcpy(data, originalFunction, 5);
		memcpy(originalFunction, patch.data(), 5);
		VirtualProtect((void*)originalFunction, 5, oldProtection, nullptr);
	}

	/** @brief Puts the function back, for example to call it. */
	void UnDetour()
	{
		DWORD oldProtection = 0;
		VirtualProtect((void*)originalFunction, 5, PAGE_EXECUTE_READWRITE, &oldProtection);
		memcpy(originalFunction, data, 5);
		VirtualProtect((void*)originalFunction, 5, oldProtection, nullptr);
	}
};
