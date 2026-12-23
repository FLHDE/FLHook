#pragma once

// Values that FLHook and plugins keep in the files of characters

#include <FLHook/Helpers/Error.hpp>
#include <FLHook/Types.hpp>

#include <cstdint>
#include <string>
#include <variant>

namespace Hk::Ini
{
	DLL cpp::result<void, Error> WriteToPlayerFile(
	    const std::variant<uint, std::wstring>& player, const std::wstring& wscKey, const std::wstring& wscValue);

	DLL void SetCharacterIni(ClientId client, const std::wstring& name, std::wstring value);
	DLL std::wstring GetCharacterIniString(ClientId client, const std::wstring& name);
	DLL bool GetCharacterIniBool(ClientId client, const std::wstring& name);
	DLL int GetCharacterIniInt(ClientId client, const std::wstring& name);
	DLL uint GetCharacterIniUint(ClientId client, const std::wstring& name);
	DLL float GetCharacterIniFloat(ClientId client, const std::wstring& name);
	DLL double GetCharacterIniDouble(ClientId client, const std::wstring& name);
	DLL int64_t GetCharacterIniInt64(ClientId client, const std::wstring& name);
} // namespace Hk::Ini
