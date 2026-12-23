#include "Helpers/Player/Player.hpp"
#include "Features/OfflineChanges.hpp"

namespace Hk::Player
{
	/// What the game needs to create a character, from the first faction in newcharacter.ini
	static cpp::result<SCreateCharacterInfo, Error> GetNewCharacterInfo()
	{
		INI_Reader ini;
		if (!ini.open("..\\DATA\\CHARACTERS\\newcharacter.ini", false))
			return cpp::fail(Error::MpNewCharacterFileNotFoundOrInvalid);

		SCreateCharacterInfo info {};
		info.iNickName = CreateID("new_player");
		info.iBase = CreateID("Li01_01_Base");
		info.iPackage = CreateID("ge_fighter");
		info.iPilot = CreateID("trent");

		while (ini.read_header())
		{
			if (!ini.is_header("Faction"))
				continue;

			while (ini.read_value())
			{
				if (ini.is_value("nickname"))
					info.iNickName = CreateID(ini.get_value_string());
				else if (ini.is_value("base"))
					info.iBase = CreateID(ini.get_value_string());
				else if (ini.is_value("package"))
					info.iPackage = CreateID(ini.get_value_string());
				else if (ini.is_value("pilot"))
					info.iPilot = CreateID(ini.get_value_string());
			}
			break;
		}
		ini.close();

		// The rest is not used, but has to be valid
		constexpr std::array<uint, 12> unused = {65536, 65538, 0, 1058642330, 3206125978, 65537, 0, 3206125978, 65539, 65540, 65536, 65538};
		std::ranges::copy(unused, info.iDunno + 4);
		return info;
	}

	/// Does what the server does when a player creates a character. Nobody may be logged in to the account.
	static void CreateCharacter(CAccount* acc, const std::wstring& name, SCreateCharacterInfo info)
	{
		// The server has room for one more client than there can be players
		constexpr ClientId client = MaxClientId + 1;

		SLoginInfo login {};
		wcsncpy_s(login.wszAccount, Hk::Client::GetAccountID(acc).value().c_str(), 36);
		Players.login(login, client);

		wcsncpy_s(info.wszCharname, name.c_str(), 23);
		Server.CreateNewCharacter(info, client);
		SaveChar(name);
		Players.logout(client);
	}

	cpp::result<void, Error> NewCharacter(CAccount* acc, std::wstring& character)
	{
		Hk::Client::LockAccountAccess(acc, true); // kick player if online
		Hk::Client::UnlockAccountAccess(acc);

		const auto info = GetNewCharacterInfo();
		if (info.has_error())
			return cpp::fail(info.error());

		CreateCharacter(acc, character, info.value());
		return {};
	}

	void DeleteCharacter(CAccount* acc, const std::wstring& character)
	{
		Hk::Client::LockAccountAccess(acc, true); // kick player if online
		st6::wstring str(ToUShort(character.c_str()));
		Players.DeleteCharacterFromName(str);
		Hk::Client::UnlockAccountAccess(acc);
	}

	cpp::result<void, Error> Rename(const std::variant<uint, std::wstring>& player, const std::wstring& wscNewCharname, bool bOnlyDelete)
	{
		const auto account = Hk::Client::ExtractAccount(player);
		if (account.has_error() || !account.value())
			return cpp::fail(Error::CharacterDoesNotExist);
		CAccount* acc = account.value();

		std::wstring oldCharName;
		if (const ClientId client = Hk::Client::ExtractClientID(player); client == UINT_MAX)
			oldCharName = std::get<std::wstring>(player);
		else if (const auto* activeName = ToWChar(Players.GetActiveCharacterName(client)))
			oldCharName = activeName;
		else
			return cpp::fail(Error::CharacterNotSelected);

		if (bOnlyDelete)
		{
			DeleteCharacter(acc, oldCharName);
			return {};
		}

		if (Hk::Client::GetAccountByCharName(wscNewCharname))
			return cpp::fail(Error::AlreadyExists);

		if (wscNewCharname.length() > 23)
			return cpp::fail(Error::CharacterNameTooLong);

		if (wscNewCharname.empty())
			return cpp::fail(Error::CharacterNameTooShort);

		const auto info = GetNewCharacterInfo();
		if (info.has_error())
			return cpp::fail(info.error());

		Hk::Client::LockAccountAccess(acc, true); // kick player if online
		Hk::Client::UnlockAccountAccess(acc);

		const std::string oldFile = Hk::Client::GetCharFilePath(acc, oldCharName);
		const std::string newFile = Hk::Client::GetCharFilePath(acc, wscNewCharname);
		const std::string copy = oldFile + ".tmp";
		if (!CopyFile(oldFile.c_str(), copy.c_str(), FALSE))
			return cpp::fail(Error::CharacterDoesNotExist);

		// The old character has to go first. Otherwise there is no room for the new one if the account has five.
		DeleteCharacter(acc, oldCharName);
		CreateCharacter(acc, wscNewCharname, info.value());

		// The new character gets the file of the old one
		CopyFile(copy.c_str(), newFile.c_str(), FALSE);
		DeleteFile(copy.c_str());

		// Without the space before the value, Ioncross Server Operator cannot read the file
		std::string encodedName = " ";
		for (const wchar_t character : wscNewCharname)
			encodedName += std::format("{:04X}", static_cast<ushort>(character));
		OfflineChanges::EditCharFile(newFile, [&] { IniWrite(newFile, "Player", "Name", encodedName); });
		return {};
	}
} // namespace Hk::Player
