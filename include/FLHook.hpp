#pragma once

// Everything that FLHook offers to plugins, so that they only have to include this

#include <FLHook/Admin/AdminInterface.hpp>
#include <FLHook/Admin/Blowfish.hpp>
#include <FLHook/Config.hpp>
#include <FLHook/CoreGlobals.hpp>
#include <FLHook/Data/Bases.hpp>
#include <FLHook/Data/CharacterFile.hpp>
#include <FLHook/Data/DataManager.hpp>
#include <FLHook/Data/GameLists.hpp>
#include <FLHook/Data/PilotPersonalities.hpp>
#include <FLHook/Data/Strings.hpp>
#include <FLHook/Data/ZoneUtilities.hpp>
#include <FLHook/Diagnostics/Exceptions.hpp>
#include <FLHook/Diagnostics/Logging.hpp>
#include <FLHook/Export.hpp>
#include <FLHook/Features/ClientInfo.hpp>
#include <FLHook/Features/Commands.hpp>
#include <FLHook/Features/Mail.hpp>
#include <FLHook/Features/OfflineChanges.hpp>
#include <FLHook/Features/TempBan.hpp>
#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Admin.hpp>
#include <FLHook/Helpers/Client.hpp>
#include <FLHook/Helpers/Concepts.hpp>
#include <FLHook/Helpers/Error.hpp>
#include <FLHook/Helpers/Files.hpp>
#include <FLHook/Helpers/Flcodec.hpp>
#include <FLHook/Helpers/FLPacket.hpp>
#include <FLHook/Helpers/Game.hpp>
#include <FLHook/Helpers/Ini.hpp>
#include <FLHook/Helpers/Math.hpp>
#include <FLHook/Helpers/Memory.hpp>
#include <FLHook/Helpers/Message.hpp>
#include <FLHook/Helpers/MessageStyle.hpp>
#include <FLHook/Helpers/Npcs.hpp>
#include <FLHook/Helpers/Player.hpp>
#include <FLHook/Helpers/Solar.hpp>
#include <FLHook/Helpers/Sql.hpp>
#include <FLHook/Helpers/Text.hpp>
#include <FLHook/Helpers/Time.hpp>
#include <FLHook/Hooks/Detour.hpp>
#include <FLHook/Hooks/HookedCall.hpp>
#include <FLHook/Hooks/PatchList.hpp>
#include <FLHook/Plugin.hpp>
#include <FLHook/Serialization/Attributes.hpp>
#include <FLHook/Serialization/Serializer.hpp>
#include <FLHook/Serialization/Setting.hpp>
#include <FLHook/Serialization/SettingInfo.hpp>
#include <FLHook/Serialization/SettingTypes.hpp>
#include <FLHook/Singleton.hpp>
#include <FLHook/Types.hpp>
#include <FLHook/Windows.hpp>

#include <magic_enum/magic_enum.hpp>
#include <magic_enum/magic_enum_iostream.hpp>

#include <filesystem>
#include <numbers>
#include <set>

using namespace magic_enum::bitwise_operators; // NOLINT
using namespace magic_enum::ostream_operators; // NOLINT
