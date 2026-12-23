#pragma once

// Everything that plugins need. The parts are in files of their own, but they build on each other, so this is the only file to include.

#define _CRT_SECURE_NO_WARNINGS

#define _WINSOCKAPI_
#include <Windows.h>
#undef GetCurrentTime // a macro of Windows, but also a function of the game
#include <string>
#include <set>
#include <list>
#include <map>
#include <filesystem>
#include <variant>
#include <numbers>

#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include "WinSock2.h"

#include "Tools/Hk.hpp"
#include "Tools/Utils.hpp"

// Magic Enum Extensions
using namespace magic_enum::bitwise_operators; // NOLINT
using namespace magic_enum::ostream_operators; // NOLINT

#include "Tools/IniFile.hpp"
#include "Tools/Encryption.hpp"
#include "Tools/FLPacket.hpp"
#include "Features/Logging.hpp"
#include "Features/Config.hpp"
#include "Features/DataManager.hpp"
#include "Features/CoreGlobals.hpp"
#include "Features/AdminInterface.hpp"
#include "Commands.hpp"

DLL void PrintUserCmdText(ClientId client, const std::wstring& text);
DLL void PrintLocalUserCmdText(ClientId client, const std::wstring& text, float distance);
DLL std::wstring GetTimeString(bool bLocalTime);
