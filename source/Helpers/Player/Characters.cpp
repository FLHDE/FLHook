#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	/**
	 * @brief Finds what the game needs to create a character, from the first faction in newcharacter.ini.
	 * @return The values for the game, or an error.
	 */
	static cpp::result<SCreateCharacterInfo, Error> GetNewCharacterInfo()
	{
		INI_Reader ini;
		if (!ini.open(DataManager::Get()->GetPath("CHARACTERS\\newcharacter.ini").c_str(), false))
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

	/**
	 * @brief Does what the server does when a player creates a character. Nobody may be logged in to the account.
	 * @param accountId The ID of the account.
	 * @param name The name of the character.
	 * @param info What GetNewCharacterInfo has found.
	 */
	static void CreateCharacter(const std::wstring& accountId, const std::wstring& name, SCreateCharacterInfo info)
	{
		// The server has room for one more client than there can be players
		constexpr ClientId client = MAX_CLIENT_ID + 1;

		SLoginInfo login {};
		wcsncpy_s(login.wszAccount, accountId.c_str(), 36);
		Players.login(login, client);

		wcsncpy_s(info.wszCharname, name.c_str(), 23);
		Server.CreateNewCharacter(info, client);
		SaveChar(name);
		Players.logout(client);
	}

	/** @brief Creates a character. */
	cpp::result<void, Error> NewCharacter(CAccount* account, const std::wstring& character)
	{
		Hk::Client::LockAccountAccess(account, true); // this kicks the player too
		Hk::Client::UnlockAccountAccess(account);

		const auto info = GetNewCharacterInfo();
		if (info.has_error())
			return cpp::fail(info.error());

		const auto accountId = Hk::Client::GetAccountID(account);
		if (accountId.has_error())
			return cpp::fail(accountId.error());

		CreateCharacter(accountId.value(), character, info.value());
		return {};
	}

	/** @brief Deletes a character. */
	void DeleteCharacter(CAccount* account, const std::wstring& character)
	{
		Hk::Client::LockAccountAccess(account, true); // this kicks the player too
		st6::wstring gameString(ToUShort(character.c_str()));
		Players.DeleteCharacterFromName(gameString);
		Hk::Client::UnlockAccountAccess(account);
	}

	/**
	 * @brief Gives a character another name or another account. Nobody may be logged in to the accounts.
	 * @param oldAccount The account until now.
	 * @param oldName The name until now.
	 * @param newAccount The new account, or the same.
	 * @param newName The new name, or the same.
	 * @return An error if it did not work.
	 */
	static cpp::result<void, Error> ReplaceCharacter(CAccount* oldAccount, const std::wstring& oldName, CAccount* newAccount, const std::wstring& newName)
	{
		const auto info = GetNewCharacterInfo();
		if (info.has_error())
			return cpp::fail(info.error());

		const auto newAccountId = Hk::Client::GetAccountID(newAccount);
		if (newAccountId.has_error())
			return cpp::fail(newAccountId.error());

		const std::string oldFile = Hk::Client::GetCharFilePath(oldAccount, oldName);
		const std::string newFile = Hk::Client::GetCharFilePath(newAccount, newName);
		const std::string copy = oldFile + ".tmp";
		if (!CopyFile(oldFile.c_str(), copy.c_str(), FALSE))
			return cpp::fail(Error::CharacterDoesNotExist);

		// While the server runs, it does not notice when files change. So it has to delete and create the characters itself.
		// The old character has to go first. Otherwise there is no room for the new one if the account has five.
		DeleteCharacter(oldAccount, oldName);
		CreateCharacter(newAccountId.value(), newName, info.value());

		// The new character gets the file of the old one
		if (!MoveFileEx(copy.c_str(), newFile.c_str(), MOVEFILE_REPLACE_EXISTING))
			return cpp::fail(Error::CouldNotDecodeCharFile);

		// Without the space before the value, Ioncross Server Operator cannot read the file
		std::string encodedName = " ";
		for (const wchar_t character : newName)
			encodedName += std::format("{:04X}", static_cast<ushort>(character));
		OfflineChanges::EditCharFile(newFile, [&] { IniWrite(newFile, "Player", "Name", encodedName); });
		CallPluginsAfter(HookedCall::FLHook__MoveCharacter, oldAccount, oldName, newAccount, newName);
		return {};
	}

	constexpr uint MAX_CHARACTERS = 5; // on an account

	/** @brief Finds all characters on an account. */
	std::vector<std::wstring> GetCharacters(const CAccount* account)
	{
		std::vector<std::wstring> names;
		for (const auto* node = account->pFirstListNode->next; node != account->pFirstListNode; node = node->next)
			names.emplace_back(node->wszCharname);
		return names;
	}

	/** @brief Checks whether an account has room for more characters. */
	bool HasRoomFor(const CAccount* account, size_t count)
	{
		return account->iNumberOfCharacters + count <= MAX_CHARACTERS;
	}

	/** @brief Moves a character to another account. */
	cpp::result<void, Error> MoveToAccount(const std::wstring& character, CAccount* account)
	{
		const auto oldAccount = Hk::Client::GetAccountByCharName(character);
		if (oldAccount.has_error())
			return cpp::fail(oldAccount.error());

		// The character would be lost if the server did not accept it on the new account
		if (oldAccount.value() == account)
			return cpp::fail(Error::SameAccount);
		if (!HasRoomFor(account, 1))
			return cpp::fail(Error::AccountIsFull);

		for (CAccount* owner : {oldAccount.value(), account})
		{
			Hk::Client::LockAccountAccess(owner, true); // this kicks the player too
			Hk::Client::UnlockAccountAccess(owner);
		}
		return ReplaceCharacter(oldAccount.value(), character, account, character);
	}

	/** @brief Renames or deletes a character. */
	cpp::result<void, Error> Rename(const PlayerRef& player, const std::wstring& newCharacterName, bool onlyDelete)
	{
		const auto accountResult = Hk::Client::ExtractAccount(player);
		if (accountResult.has_error() || !accountResult.value())
			return cpp::fail(Error::CharacterDoesNotExist);
		CAccount* account = accountResult.value();

		std::wstring oldCharacterName;
		if (const ClientId client = Hk::Client::ExtractClientID(player); client == UINT_MAX)
			oldCharacterName = std::get<std::wstring>(player);
		else if (const auto* activeName = ToWChar(Players.GetActiveCharacterName(client)))
			oldCharacterName = activeName;
		else
			return cpp::fail(Error::CharacterNotSelected);

		if (onlyDelete)
		{
			DeleteCharacter(account, oldCharacterName);
			return {};
		}

		if (Hk::Client::GetAccountByCharName(newCharacterName))
			return cpp::fail(Error::AlreadyExists);

		if (newCharacterName.length() > 23)
			return cpp::fail(Error::CharacterNameTooLong);

		if (newCharacterName.empty())
			return cpp::fail(Error::CharacterNameTooShort);

		Hk::Client::LockAccountAccess(account, true); // this kicks the player too
		Hk::Client::UnlockAccountAccess(account);
		if (auto result = ReplaceCharacter(account, oldCharacterName, account, newCharacterName); result.has_error())
			return result;
		MailManager::Get()->UpdateCharacterName(ToNarrow(oldCharacterName), ToNarrow(newCharacterName));
		return {};
	}
} // namespace Hk::Player
