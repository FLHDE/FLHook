#include "Global.hpp"

namespace Hk::Ini
{
	struct FLHOOK_PLAYER_DATA
	{
		std::string charfilename;
		std::map<std::wstring, std::wstring> lines;
	};

	std::map<uint, FLHOOK_PLAYER_DATA> clients;

	std::string GetAccountDir(ClientId client)
	{
		static const auto GetFLName = reinterpret_cast<_GetFLName>(SRV_ADDR(0x66370));
		char dirname[1024] = "";
		if (const PlayerData& player = Players[client]; player.Account && player.Account->wszAccId)
			GetFLName(dirname, player.Account->wszAccId);
		return dirname;
	}

	std::string GetSavedLines(ClientId client)
	{
		std::string text = "\n[flhook]\n";
		for (const auto& [key, value] : clients[client].lines)
			text += wstos(std::format(L"{} = {}\n", key, value));
		return text;
	}

	std::string GetCharfilename(const std::wstring& charname)
	{
		static const auto GetFLName = reinterpret_cast<_GetFLName>(SRV_ADDR(0x66370));
		char filename[1024];
		GetFLName(filename, charname.c_str());
		return filename;
	}

	void CharacterClearClientInfo(ClientId client) { clients.erase(client); }

	void CharacterSelect(CHARACTER_ID const charId, ClientId client)
	{
		std::string path = CoreGlobals::c()->accPath + GetAccountDir(client) + "\\" + charId.szCharFilename;

		clients[client].charfilename = charId.szCharFilename;
		clients[client].lines.clear();

		// Read the flhook section so that we can rewrite after the save so that it isn't lost
		INI_Reader ini;
		if (ini.open(path.c_str(), false))
		{
			while (ini.read_header())
			{
				if (ini.is_header("flhook"))
				{
					while (ini.read_value())
					{
						clients[client].lines[stows(ini.get_name_ptr())] = stows(ini.get_value_string());
					}
				}
			}
			ini.close();
		}
	}

	cpp::result<void, Error> WriteToPlayerFile(const std::variant<uint, std::wstring>& player, const std::wstring& wscKey, const std::wstring& wscValue)
	{
		const auto client = Hk::Client::ExtractClientID(player);
		const auto acc = Hk::Client::GetAccountByClientID(client);
		auto dir = Hk::Client::GetAccountDirName(acc);

		auto file = Hk::Client::GetCharFileName(player);
		if (file.has_error())
		{
			return cpp::fail(file.error());
		}

		if (std::string scCharFile = CoreGlobals::c()->accPath + wstos(dir) + "\\" + wstos(file.value()) + ".fl"; Hk::Client::IsEncoded(scCharFile))
		{
			std::string scCharFileNew = scCharFile + ".ini";
			if (!FlcDecodeFile(scCharFile.c_str(), scCharFileNew.c_str()))
				return cpp::fail(Error::CouldNotDecodeCharFile);

			IniWrite(scCharFileNew, "Player", wstos(wscKey), wstos(wscValue));

			// keep decoded
			DeleteFile(scCharFile.c_str());
			MoveFile(scCharFileNew.c_str(), scCharFile.c_str());
		}
		else
		{
			IniWrite(scCharFile, "Player", wstos(wscKey), wstos(wscValue));
		}

		return {};
	}

	std::wstring GetCharacterIniString(ClientId client, const std::wstring& name)
	{
		if (!clients.contains(client))
			return L"";

		if (clients[client].charfilename.empty())
			return L"";

		if (!clients[client].lines.contains(name))
			return L"";

		auto line = clients[client].lines[name];
		return line;
	}

	void SetCharacterIni(ClientId client, const std::wstring& name, std::wstring value) 
	{ 
		clients[client].lines[name] = std::move(value);
	}

	bool GetCharacterIniBool(ClientId client, const std::wstring& name)
	{
		const auto val = GetCharacterIniString(client, name);
		return val == L"true" || val == L"1";
	}

	int GetCharacterIniInt(ClientId client, const std::wstring& name)
	{
		const auto val = GetCharacterIniString(client, name);
		return wcstol(val.c_str(), nullptr, 10);
	}

	uint GetCharacterIniUint(ClientId client, const std::wstring& name)
	{
		const auto val = GetCharacterIniString(client, name);
		return wcstoul(val.c_str(), nullptr, 10);
	}

	float GetCharacterIniFloat(ClientId client, const std::wstring& name)
	{
		const auto val = GetCharacterIniString(client, name);
		return wcstof(val.c_str(), nullptr);
	}

	double GetCharacterIniDouble(ClientId client, const std::wstring& name)
	{
		const auto val = GetCharacterIniString(client, name);
		return wcstod(val.c_str(), nullptr);
	}

	int64 GetCharacterIniInt64(ClientId client, const std::wstring& name)
	{
		const auto val = GetCharacterIniString(client, name);
		return wcstoll(val.c_str(), nullptr, 10);
	}
} // namespace Hk::Ini
