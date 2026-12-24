#pragma once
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
} // namespace Window
