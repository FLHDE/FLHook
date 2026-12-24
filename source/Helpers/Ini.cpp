#include "Global.hpp"
#include "Features/ClientInfo.hpp"
#include "Helpers/Helpers.hpp"

namespace Hk::Ini
{
	/** @brief What FLHook and the plugins have stored for a character. */
	struct FLHOOK_PLAYER_DATA
	{
		std::string charfilename;
		std::map<std::wstring, std::wstring> lines;
	};

	std::map<uint, FLHOOK_PLAYER_DATA> clients;

	std::string GetSavedLines(ClientId client)
	{
		std::string text = "\n[flhook]\n";
		for (const auto& [key, value] : clients[client].lines)
			text += wstos(std::format(L"{} = {}\n", key, value));
		return text;
	}

	void CharacterClearClientInfo(ClientId client)
	{
		clients.erase(client);
	}

	/**
	 * @brief Reads the file of a character, also if it is encrypted.
	 * @param path The path of the file.
	 * @return The content.
	 */
	static std::string ReadCharacterFile(const std::string& path)
	{
		std::ifstream file(path, std::ios::binary);
		std::string text {std::istreambuf_iterator<char>(file), {}};
		return text.starts_with("FLS1") ? FlcDecode(text) : text;
	}

	void CharacterSelect(CHARACTER_ID const charId, ClientId client)
	{
		std::string path = Hk::Client::GetAccountFolder(Players[client].Account) + charId.szCharFilename;

		clients[client].charfilename = charId.szCharFilename;
		clients[client].lines.clear();

		// The section that GetSavedLines has written. The INI reader of the game can't read files that are encrypted.
		const auto text = ReadCharacterFile(path);
		const auto section = text.find("[flhook]");
		if (section == std::string::npos)
			return;

		std::istringstream lines(text.substr(section));
		std::string line;
		std::getline(lines, line);
		while (std::getline(lines, line) && !line.starts_with('['))
		{
			if (const auto equals = line.find('='); equals != std::string::npos)
				clients[client].lines[stows(Trim(line.substr(0, equals)))] = stows(Trim(line.substr(equals + 1)));
		}
	}

	cpp::result<void, Error> WriteToPlayerFile(const std::variant<uint, std::wstring>& player, const std::wstring& wscKey, const std::wstring& wscValue)
	{
		const auto client = Hk::Client::ExtractClientID(player);
		const auto acc = Hk::Client::GetAccountByClientID(client);

		auto file = Hk::Client::GetCharFileName(player);
		if (file.has_error())
		{
			return cpp::fail(file.error());
		}

		if (std::string scCharFile = Hk::Client::GetAccountFolder(acc) + wstos(file.value()) + ".fl"; Hk::Client::IsEncoded(scCharFile))
		{
			std::string scCharFileNew = scCharFile + ".ini";
			if (!FlcDecodeFile(scCharFile.c_str(), scCharFileNew.c_str()))
				return cpp::fail(Error::CouldNotDecodeCharFile);

			IniWrite(scCharFileNew, "Player", wstos(wscKey), wstos(wscValue));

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
