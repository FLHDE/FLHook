#pragma once
#include "Window/Controls.hpp"

namespace Window
{
	//! Opens a window to search in a list of the game. Returns the nickname, or nothing if nothing was chosen.
	std::optional<std::wstring> PickFromList(HWND parent, GameList list);
} // namespace Window
