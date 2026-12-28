#pragma once

// The texts in the DLLs of the game

#include <FLHook/Export.hpp>
#include <FLHook/Types.hpp>

#include <functional>
#include <string>

namespace Hk::Message
{
	/**
	 * @brief Finds a text of the game.
	 * @param stringId The number of the text.
	 * @return The text, or an empty one if there is none with this number.
	 */
	DLL std::wstring GetWStringFromIdS(uint stringId);

	/**
	 * @brief Finds what players call a good or a piece of equipment.
	 * @param archId The ID of the item.
	 * @return The name, or an empty text if there is no such item.
	 */
	DLL std::wstring GetItemName(uint archId);

	/**
	 * @brief Finds what players call a faction.
	 * @param nickname The nickname of the faction.
	 * @return The name, or the nickname if it has none.
	 */
	DLL std::wstring GetFactionName(const std::wstring& nickname);

	/**
	 * @brief Finds what players call a system.
	 * @param nickname The nickname of the system.
	 * @return The name, or the nickname if it has none.
	 */
	DLL std::wstring GetSystemName(const std::wstring& nickname);

	/**
	 * @brief Calls a function for each text of the game.
	 * @param function Gets the number that GetWStringFromIdS needs, and the text.
	 */
	DLL void ForEachString(const std::function<void(uint id, const std::wstring& text)>& function);

	/** @brief Loads the DLLs with the texts of the game. */
	DLL void LoadStringDLLs();

	/** @brief Frees the DLLs with the texts of the game. */
	DLL void UnloadStringDLLs();
} // namespace Hk::Message
