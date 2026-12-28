#include "Global.hpp"
#include "Features/ClientInfo.hpp"
#include "Helpers/Helpers.hpp"

namespace Hk::Ini
{
	/** @brief What FLHook and the plugins have stored for a character. */
	struct CharacterData
	{
		std::string characterFileName;
		std::map<std::wstring, std::wstring> lines;
	};

	std::map<uint, CharacterData> clients;

	/** @brief Writes the values of a character for the file that the server saves. */
	std::string GetSavedLines(ClientId client)
	{
		std::string text = "\n[flhook]\n";
		for (const auto& [key, value] : clients[client].lines)
			text += ToNarrow(std::format(L"{} = {}\n", key, value));
		return text;
	}

	/** @brief Forgets the values of a character, when the player leaves. */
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

	/** @brief Reads the values of the character that a player has selected. */
	void CharacterSelect(const CHARACTER_ID& characterId, ClientId client)
	{
		std::string path = Hk::Client::GetAccountFolder(Players[client].Account) + characterId.szCharFilename;

		clients[client].characterFileName = characterId.szCharFilename;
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
				clients[client].lines[ToWide(Trim(line.substr(0, equals)))] = ToWide(Trim(line.substr(equals + 1)));
		}
	}

	/** @brief Writes a value to the file of a character. */
	cpp::result<void, Error> WriteToPlayerFile(const PlayerRef& player, const std::wstring& key, const std::wstring& value)
	{
		const auto client = Hk::Client::ExtractClientID(player);
		const auto account = Hk::Client::GetAccountByClientID(client);

		auto file = Hk::Client::GetCharFileName(player);
		if (file.has_error())
		{
			return cpp::fail(file.error());
		}

		if (std::string characterFile = Hk::Client::GetAccountFolder(account) + ToNarrow(file.value()) + ".fl"; Hk::Client::IsEncoded(characterFile))
		{
			std::string decodedFile = characterFile + ".ini";
			if (!FlcDecodeFile(characterFile.c_str(), decodedFile.c_str()))
				return cpp::fail(Error::CouldNotDecodeCharFile);

			IniWrite(decodedFile, "Player", ToNarrow(key), ToNarrow(value));

			DeleteFile(characterFile.c_str());
			MoveFile(decodedFile.c_str(), characterFile.c_str());
		}
		else
		{
			IniWrite(characterFile, "Player", ToNarrow(key), ToNarrow(value));
		}

		return {};
	}

	/** @brief Reads what is remembered about a character. */
	std::wstring GetCharacterIniString(ClientId client, const std::wstring& name)
	{
		if (!clients.contains(client))
			return L"";

		if (clients[client].characterFileName.empty())
			return L"";

		if (!clients[client].lines.contains(name))
			return L"";

		auto line = clients[client].lines[name];
		return line;
	}

	/** @brief Remembers something about a character. */
	void SetCharacterIni(ClientId client, const std::wstring& name, std::wstring value)
	{
		if (value.empty())
			clients[client].lines.erase(name);
		else
			clients[client].lines[name] = std::move(value);
	}

	/** @brief Reads what is remembered about a character. */
	bool GetCharacterIniBool(ClientId client, const std::wstring& name)
	{
		const auto value = GetCharacterIniString(client, name);
		return value == L"true" || value == L"1";
	}

	/** @brief Reads what is remembered about a character. */
	int GetCharacterIniInt(ClientId client, const std::wstring& name)
	{
		const auto value = GetCharacterIniString(client, name);
		return wcstol(value.c_str(), nullptr, 10);
	}

	/** @brief Reads what is remembered about a character. */
	uint GetCharacterIniUint(ClientId client, const std::wstring& name)
	{
		const auto value = GetCharacterIniString(client, name);
		return wcstoul(value.c_str(), nullptr, 10);
	}

	/** @brief Reads what is remembered about a character. */
	float GetCharacterIniFloat(ClientId client, const std::wstring& name)
	{
		const auto value = GetCharacterIniString(client, name);
		return wcstof(value.c_str(), nullptr);
	}

	/** @brief Reads what is remembered about a character. */
	double GetCharacterIniDouble(ClientId client, const std::wstring& name)
	{
		const auto value = GetCharacterIniString(client, name);
		return wcstod(value.c_str(), nullptr);
	}

	/** @brief Reads what is remembered about a character. */
	int64 GetCharacterIniInt64(ClientId client, const std::wstring& name)
	{
		const auto value = GetCharacterIniString(client, name);
		return wcstoll(value.c_str(), nullptr, 10);
	}
} // namespace Hk::Ini
