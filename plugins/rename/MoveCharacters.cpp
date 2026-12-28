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
		CAccount* account = Hk::Client::GetAccountByCharName(destinationCharacterName).value();
		CAccount* oldAccount = Hk::Client::GetAccountByCharName(movingCharacterName).value();
		ThrowIfFailed(Hk::Player::MoveToAccount(movingCharacterName, account));

		// The time of the last rename belongs to the character
		const std::string oldRenameIni = Hk::Client::GetAccountFolder(oldAccount) + "rename.ini";
		if (const std::wstring lastRename = IniGetWS(oldRenameIni, "General", ToNarrow(movingCharacterName), L""); !lastRename.empty())
		{
			IniWriteW(Hk::Client::GetAccountFolder(account) + "rename.ini", "General", ToNarrow(movingCharacterName), lastRename);
			IniDelete(oldRenameIni, "General", ToNarrow(movingCharacterName));
		}
	}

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
	 * @brief Checks whether the account of a character is banned.
	 * @param characterName The name of the character.
	 * @return True if that is the case.
	 */
	static bool IsBanned(const std::wstring& characterName)
	{
		std::error_code error;
		return std::filesystem::exists(Hk::Client::GetAccountFolder(Hk::Client::GetAccountByCharName(characterName).value()) + "banned", error);
	}

	void UserCmdMoveChar(ClientId client, const std::wstring& movingCharacterName, const std::wstring& code)
	{
		if (auto base = Hk::Player::GetCurrentBase(client); base.has_error())
		{
			PrintUserCmdText(client, L"You have to be docked at a base.");
			return;
		}

		std::string file = GetUserFilePath(movingCharacterName, "-movechar.ini");
		if (file.empty())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(Error::CharacterDoesNotExist));
			return;
		}

		// Without a code, the owner has not allowed anyone to move the character
		if (std::wstring targetCode = IniGetWS(file, "Settings", "Code", L""); targetCode.empty() || targetCode != code)
		{
			PrintUserCmdText(client, L"The code is wrong, or this character has none. /movecode sets it.");
			return;
		}

		if (IsBanned(movingCharacterName))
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

		const auto sourceAccount = Hk::Client::GetAccountByCharName(movingCharacterName);

		Hk::Player::RemoveCash(characterName, global->config.moveCost);
		Hk::Player::SaveChar(characterName);

		::DeleteFileA(file.c_str());

		global->offlineChanges.Add(ToNarrow(std::format(L"Move of character {} from {} to {}",
		                               movingCharacterName,
		                               Hk::Client::GetAccountID(sourceAccount.value()).value(),
		                               Hk::Client::GetAccountIdByClientID(client))),
		    {characterName, movingCharacterName},
		    L"Moving character, please wait 10 seconds before reconnecting",
		    [characterName, movingCharacterName] { MoveCharacter(characterName, movingCharacterName); });
	}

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
