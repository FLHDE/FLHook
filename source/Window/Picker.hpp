#pragma once
#include "Data/GameLists.hpp"
#include "Window/Controls.hpp"

namespace Window
{
	/**
	 * @brief Opens a window to search in a list of the game.
	 * @param parent The window that it is a part of.
	 * @param list The list.
	 * @return The nickname, or nothing if nothing was chosen.
	 */
	std::optional<std::wstring> PickFromList(HWND parent, GameList list);

	/**
	 * @brief Opens a window to search in some things of the game.
	 * @param parent The window that it is a part of.
	 * @param items What can be chosen.
	 * @return The ID, or nothing if nothing was chosen.
	 */
	std::optional<uint> PickFromItems(HWND parent, const std::vector<GameListItem>& items);
} // namespace Window
