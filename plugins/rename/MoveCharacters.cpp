#include "Rename.hpp"

namespace Plugins::Rename
{
	/**
	 * @brief Moves a character to the account of another one. Both are offline.
	 * @param destinationCharacterName A character on the account.
	 * @param movingCharacterName The character that is moved.
	 */
	void MoveCharacter(const std::wstring& destinationCharacterName, const std::wstring& movingCharacterName)
	{
		CAccount* account = ThrowIfFailed(Hk::Client::GetAccountByCharName(destinationCharacterName));
		const CAccount* oldAccount = ThrowIfFailed(Hk::Client::GetAccountByCharName(movingCharacterName));
		ThrowIfFailed(Hk::Player::MoveToAccount(movingCharacterName, account));

		// The time of the last rename belongs to the character
		const std::string oldRenameIni = Hk::Client::GetAccountFolder(oldAccount) + "rename.ini";
		if (const std::wstring lastRename = IniGetWS(oldRenameIni, "General", ToNarrow(movingCharacterName), L""); !lastRename.empty())
		{
			IniWriteW(Hk::Client::GetAccountFolder(account) + "rename.ini", "General", ToNarrow(movingCharacterName), lastRename);
			IniDelete(oldRenameIni, "General", ToNarrow(movingCharacterName));
		}
	}

	/** @brief The command /movecode: sets the code that is needed to move this character to another account. */
	void UserCmdSetMoveCharCode(ClientId client, const std::wstring& code)
	{
		std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));
		std::string file = GetUserFilePath(characterName, "-movechar.ini");
		if (file.empty())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(Error::CharacterDoesNotExist));
			return;
		}

		if (code == L"none")
		{
			IniWriteW(file, "Settings", "Code", L"");
			PrintUserCmdText(client, L"Nobody can move this character now.");
		}
		else
		{
			IniWriteW(file, "Settings", "Code", code);
			PrintUserCmdText(client, std::format(L"To move this character to another account, type there: /movechar {} {}", characterName, code));
		}
	}

	/**
	 * @brief Checks whether an account is banned.
	 * @param account The account.
	 * @return True if that is the case.
	 */
	static bool IsBanned(const CAccount* account)
	{
		std::error_code error;
		return std::filesystem::exists(Hk::Client::GetAccountFolder(account) + "banned", error);
	}

	/** @brief The command /movechar: moves a character from another account to this one. */
	void UserCmdMoveChar(ClientId client, const std::wstring& movingCharacterName, const std::wstring& code)
	{
		if (auto base = Hk::Player::GetCurrentBase(client); base.has_error())
		{
			PrintUserCmdText(client, L"You have to be docked at a base.");
			return;
		}

		const auto sourceAccount = Hk::Client::GetAccountByCharName(movingCharacterName);
		if (HasFailed(client, sourceAccount))
			return;

		if (sourceAccount.value() == Players.FindAccountFromClientID(client))
		{
			PrintUserCmdText(client, L"This character is on your account already.");
			return;
		}

		const std::string file = GetUserFilePath(movingCharacterName, "-movechar.ini");

		// Without a code, the owner has not allowed anyone to move the character
		if (std::wstring targetCode = IniGetWS(file, "Settings", "Code", L""); targetCode.empty() || targetCode != code)
		{
			PrintUserCmdText(client, L"The code is wrong, or this character has none. /movecode sets it.");
			return;
		}

		if (IsBanned(sourceAccount.value()))
		{
			PrintUserCmdText(client, L"The account of this character is banned.");
			return;
		}

		std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));

		// If the server finds something wrong with a player when it saves the character, it kicks them
		Hk::Player::SaveChar(characterName);
		Hk::Player::SaveChar(movingCharacterName);

		if (!Hk::Player::CanPay(client, global->config.moveCost))
			return;

		CAccount const* account = Players.FindAccountFromClientID(client);
		if (account && account->iNumberOfCharacters >= 5)
		{
			PrintUserCmdText(client, L"Your account already has five characters.");
			return;
		}

		Hk::Player::RemoveCash(characterName, global->config.moveCost);
		Hk::Player::SaveChar(characterName);

		::DeleteFileA(file.c_str());

		global->offlineChanges.Add(ToNarrow(std::format(L"Move of character {} from {} to {}",
		                               movingCharacterName,
		                               Hk::Client::GetAccountID(sourceAccount.value()).value_or(L""),
		                               Hk::Client::GetAccountIdByClientID(client))),
		    {characterName, movingCharacterName},
		    L"Moving character, please wait 10 seconds before reconnecting",
		    [characterName, movingCharacterName] { MoveCharacter(characterName, movingCharacterName); });
	}

	/** @brief The admin command "setaccmovecode": sets the code for all characters on an account. */
	void AdminCmdSetAccMoveCode(CCmds* admin, const CharacterName& characterName, const std::wstring& code)
	{
		const auto account = Hk::Client::GetAccountByCharName(characterName);
		if (admin->HasFailed(account))
			return;

		std::error_code error;
		for (const auto& entry : std::filesystem::directory_iterator(Hk::Client::GetAccountFolder(account.value()), error))
		{
			if (entry.path().extension() != ".fl")
				continue;

			const std::string characterFile = entry.path().filename().string();
			const std::string moveCodeFile = (entry.path().parent_path() / entry.path().stem()).string() + "-movechar.ini";
			if (code == L"none")
			{
				IniWriteW(moveCodeFile, "Settings", "Code", L"");
				admin->Print(std::format("OK Movechar code cleared on {} \n", characterFile), std::format("{} can no longer be moved.", characterFile));
			}
			else
			{
				IniWriteW(moveCodeFile, "Settings", "Code", code);
				admin->Print(std::format("OK Movechar code set to {} on {} \n", ToNarrow(code), characterFile),
				    std::format("{} can be moved with the code {}.", characterFile, ToNarrow(code)));
			}
		}
		admin->Ok();
	}
} // namespace Plugins::Rename
