#pragma once

#include <FLHook/Export.hpp>
#include <FLHook/Helpers/Memory.hpp>
#include <FLHook/Hooks/Detour.hpp>

#include <functional>
#include <vector>

/**
 * @brief Changes the code of the game, and remembers what was there before. All of it is undone when the list is destroyed. In a plugin, that is when the
 * plugin is unloaded if the list is static. What FLHook changes until it is unloaded is in source/Hooks/Install.cpp. Changes that end earlier have a list of
 * their own, and so does each plugin.
 */
class PatchList
{
	std::vector<std::function<void()>> undo;

	/**
	 * @brief Changes some bytes.
	 * @param address The address.
	 * @param bytes The new bytes.
	 * @param size The number of bytes.
	 */
	DLL void Write(void* address, const void* bytes, size_t size);

	/**
	 * @brief Writes where a call or a jump goes to, which is stored as the distance from the next instruction.
	 * @param address The address of the distance.
	 * @param function The function that it goes to.
	 */
	template<typename Function>
	void WriteDistance(char* address, Function function)
	{
		WriteValue(address, reinterpret_cast<DWORD>(function) - reinterpret_cast<DWORD>(address + sizeof(DWORD)));
	}

  public:
	PatchList() = default;

	/** @brief Puts back what was there before. */
	~PatchList() { Undo(); }
	PatchList(const PatchList&) = delete;
	PatchList& operator=(const PatchList&) = delete;

	/**
	 * @brief Changes some bytes.
	 * @param address The address.
	 * @param bytes The new bytes.
	 */
	void Write(void* address, const std::vector<byte>& bytes) { Write(address, bytes.data(), bytes.size()); }

	/**
	 * @brief Changes a value.
	 * @param address The address.
	 * @param value The new value.
	 */
	template<typename T>
	void WriteValue(void* address, const T& value)
	{
		Write(address, &value, sizeof(value));
	}

	/**
	 * @brief Replaces a pointer to a function, for example in the table of functions of an object.
	 * @param address The address of the pointer.
	 * @param function The new function.
	 * @param original Receives the function that was there. Can be null.
	 */
	template<typename Function, typename Original = FARPROC>
	void ReplacePointer(void* address, Function function, Original* original = nullptr)
	{
		if (original)
			ReadProcMem(address, original, sizeof(*original));
		WriteValue(address, function);
	}

	/**
	 * @brief Lets a call go to another function.
	 * @param address The address of the call.
	 * @param function The new function.
	 * @param original Receives the function that was called before. Can be null.
	 */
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

	/**
	 * @brief Replaces what is at an address with a call.
	 * @param address The address.
	 * @param function The function that is called.
	 */
	template<typename Function>
	void Call(void* address, Function function)
	{
		Write(address, {0xE8});
		WriteDistance(static_cast<char*>(address) + 1, function);
	}

	/**
	 * @brief Lets a call that gets its function from a pointer ("call dword ptr [...]", 6 bytes) go to another function.
	 * @param address The address of the call.
	 * @param function The new function.
	 */
	template<typename Function>
	void CallInsteadOfPointer(char* address, Function function)
	{
		Call(address, function);
		Write(address + 5, {0x90});
	}

	/**
	 * @brief Replaces what is at an address with a jump.
	 * @param address The address.
	 * @param function The function that it jumps to.
	 */
	template<typename Function>
	void Jump(void* address, Function function)
	{
		Write(address, {0xE9});
		WriteDistance(static_cast<char*>(address) + 1, function);
	}

	/**
	 * @brief Replaces a function like Jump, but the detour can be lifted for a moment to call the function of the game.
	 * @param detour The detour for the function of the game.
	 * @param function The new function.
	 */
	template<typename Function>
	void Detour(FunctionDetour<Function>& detour, Function function)
	{
		detour.Detour(function);
		undo.emplace_back([&detour] { detour.UnDetour(); });
	}

	/** @brief Puts back what was there before, the last change first. */
	DLL void Undo();
};
