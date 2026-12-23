#pragma once

// The texts in the DLLs of the game

#include <FLHook/Export.hpp>
#include <FLHook/Types.hpp>

#include <string>

namespace Hk::Message
{
	DLL std::wstring GetWStringFromIdS(uint iIdS);
	DLL void LoadStringDLLs();
	DLL void UnloadStringDLLs();
} // namespace Hk::Message
