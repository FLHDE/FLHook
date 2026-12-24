#pragma once

// The texts in the DLLs of the game

#include <FLHook/Export.hpp>
#include <FLHook/Types.hpp>

#include <functional>
#include <string>

namespace Hk::Message
{
	DLL std::wstring GetWStringFromIdS(uint iIdS);
	//! Calls the function for each text of the game, with the number that GetWStringFromIdS needs.
	DLL void ForEachString(const std::function<void(uint id, const std::wstring& text)>& function);
	DLL void LoadStringDLLs();
	DLL void UnloadStringDLLs();
} // namespace Hk::Message
