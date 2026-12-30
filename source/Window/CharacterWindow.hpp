#pragma once
#include "Global.hpp"

namespace Window
{
	/**
	 * @brief Opens the window to change a character: where it is, its credits, the ship with everything in it, and the reputation.
	 * @param parent The window that it is a part of.
	 * @param character The name of the character.
	 */
	void EditCharacter(HWND parent, const std::wstring& character);
} // namespace Window
