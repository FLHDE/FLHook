#pragma once
#include "Global.hpp"
#include <Tools/Detour.hpp>

/* Changes the code of the game, and remembers what was there before.
 *
 * Everything that stays until FLHook unloads is in Hooks/Install.cpp. Changes that end earlier have a list of their own. */
class PatchList
{
	std::vector<std::function<void()>> undo;

	void Write(void* address, const void* bytes, size_t size);

	// Calls and jumps contain the distance from the next instruction
	template<typename Function>
	void WriteDistance(char* address, Function function)
	{
		WriteValue(address, reinterpret_cast<DWORD>(function) - reinterpret_cast<DWORD>(address + sizeof(DWORD)));
	}

  public:
	void Write(void* address, const std::vector<byte>& bytes) { Write(address, bytes.data(), bytes.size()); }

	template<typename T>
	void WriteValue(void* address, const T& value)
	{
		Write(address, &value, sizeof(value));
	}

	/// Replaces a pointer to a function, for example in the table of functions of an object. Stores the one that was there in original.
	template<typename Function, typename Original = FARPROC>
	void ReplacePointer(void* address, Function function, Original* original = nullptr)
	{
		if (original)
			ReadProcMem(address, original, sizeof(*original));
		WriteValue(address, function);
	}

	/// Lets a call go to another function. Stores the one that was called before in original.
	template<typename Function, typename Original = FARPROC>
	void ReplaceCall(char* address, Function function, Original* original = nullptr)
	{
		char* distance = address + 1;
		if (original)
		{
			DWORD oldDistance = 0;
			ReadProcMem(distance, &oldDistance, sizeof(oldDistance));
			*original = reinterpret_cast<Original>(distance + sizeof(oldDistance) + oldDistance);
		}
		WriteDistance(distance, function);
	}

	/// Replaces what is at the address with a jump to the function
	template<typename Function>
	void Jump(void* address, Function function)
	{
		Write(address, {0xE9});
		WriteDistance(static_cast<char*>(address) + 1, function);
	}

	/// Like Jump, but the detour can be lifted for a moment to call the function of the game
	template<typename Function>
	void Detour(FunctionDetour<Function>& detour, Function function)
	{
		detour.Detour(function);
		undo.emplace_back([&detour] { detour.UnDetour(); });
	}

	/// Puts back what was there before, the last change first
	void Undo();
};
