#include "Rename.h"

namespace Plugins::Rename
{
	/// Moves a character to the account of another one. Both are offline.
	void MoveCharacter(const std::wstring& destinationCharName, const std::wstring& movingCharName)
	{
		CAccount* acc = Hk::Client::GetAccountByCharName(destinationCharName).value();
		CAccount* oldAcc = Hk::Client::GetAccountByCharName(movingCharName).value();
		ThrowIfFailed(Hk::Player::MoveToAccount(movingCharName, acc));

		// The time of the last rename belongs to the character
		const std::string oldRenameIni = Hk::Client::GetAccountFolder(oldAcc) + "rename.ini";
		if (const std::wstring lastRename = IniGetWS(oldRenameIni, "General", wstos(movingCharName), L""); !lastRename.empty())
		{
			IniWriteW(Hk::Client::GetAccountFolder(acc) + "rename.ini", "General", wstos(movingCharName), lastRename);
			IniDelete(oldRenameIni, "General", wstos(movingCharName));
		}
	}

	/** Process a set the move char code command */
	void UserCmd_SetMoveCharCode(ClientId client, const std::wstring& code)
	{
		std::wstring charname = ToWChar(Players.GetActiveCharacterName(client));
		std::string scFile = GetUserFilePath(charname, "-movechar.ini");
		if (scFile.empty())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(Error::CharacterDoesNotExist));
			return;
		}

		if (code == L"none")
		{
			IniWriteW(scFile, "Settings", "Code", L"");
			PrintUserCmdText(client, L"Nobody can move this character now.");
		}
		else
		{
			IniWriteW(scFile, "Settings", "Code", code);
			PrintUserCmdText(client, std::format(L"To move this character to another account, type there: /movechar {} {}", charname, code));
		}
	}

	static bool IsBanned(const std::wstring& charname)
	{
		std::error_code error;
		return std::filesystem::exists(Hk::Client::GetAccountFolder(Hk::Client::GetAccountByCharName(charname).value()) + "banned", error);
	}

	/**
	 Move a character from a remote account into this one.
	*/
	void UserCmd_MoveChar(ClientId client, const std::wstring& movingCharName, const std::wstring& code)
	{
		if (auto base = Hk::Player::GetCurrentBase(client); base.has_error())
		{
			PrintUserCmdText(client, L"You have to be docked at a base.");
			return;
		}

		// Get the target account directory.
		std::string scFile = GetUserFilePath(movingCharName, "-movechar.ini");
		if (scFile.empty())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(Error::CharacterDoesNotExist));
			return;
		}

		// Check the move char code. Without one, the owner has not allowed anyone to move the character.
		if (std::wstring targetCode = IniGetWS(scFile, "Settings", "Code", L""); targetCode.empty() || targetCode != code)
		{
			PrintUserCmdText(client, L"The code is wrong, or this character has none. /movecode sets it.");
			return;
		}

		// Prevent ships from banned accounts from being moved.
		if (IsBanned(movingCharName))
		{
			PrintUserCmdText(client, L"The account of this character is banned.");
			return;
		}

		std::wstring charname = ToWChar(Players.GetActiveCharacterName(client));

		// Saving the characters forces an anti-cheat checks and fixes
		// up a multitude of other problems.
		Hk::Player::SaveChar(charname);
		Hk::Player::SaveChar(movingCharName);

		// Read the current number of credits for the player
		// and check that the character has enough cash.
		const auto cash = Hk::Player::GetCash(charname);
		if (cash.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(cash.error()));
			return;
		}

		if (global->config->moveCost > 0 && cash.value() < global->config->moveCost)
		{
			PrintUserCmdText(client, std::format(L"You need {} credits for this.", ToMoneyStr(global->config->moveCost)));
			return;
		}

		// Check there is room in this account.
		CAccount const* acc = Players.FindAccountFromClientID(client);
		if (acc && acc->iNumberOfCharacters >= 5)
		{
			PrintUserCmdText(client, L"Your account already has five characters.");
			return;
		}

		const auto sourceAcc = Hk::Client::GetAccountByCharName(movingCharName);

		// Remove cash if we're charging for it.
		if (global->config->moveCost > 0)
		{
			Hk::Player::RemoveCash(charname, global->config->moveCost);
		}

		Hk::Player::SaveChar(charname);

		// Delete the move code
		::DeleteFileA(scFile.c_str());

		global->offlineChanges.Add(wstos(std::format(L"Move of character {} from {} to {}",
		                               movingCharName,
		                               Hk::Client::GetAccountID(sourceAcc.value()).value(),
		                               Hk::Client::GetAccountIdByClientID(client))),
		    {charname, movingCharName},
		    L"Moving character, please wait 10 seconds before reconnecting",
		    [charname, movingCharName] { MoveCharacter(charname, movingCharName); });
	}

	/// Set the move char code for all characters in the account
	void AdminCmd_SetAccMoveCode(CCmds* cmds, const CharacterName& charname, const std::wstring& code)
	{
		const auto acc = Hk::Client::GetAccountByCharName(charname);
		if (cmds->HasFailed(acc))
			return;

		std::error_code error;
		for (const auto& entry : std::filesystem::directory_iterator(Hk::Client::GetAccountFolder(acc.value()), error))
		{
			if (entry.path().extension() != ".fl")
				continue;

			const std::string charFile = entry.path().filename().string();
			const std::string moveCodeFile = (entry.path().parent_path() / entry.path().stem()).string() + "-movechar.ini";
			if (code == L"none")
			{
				IniWriteW(moveCodeFile, "Settings", "Code", L"");
				cmds->Print(std::format("OK Movechar code cleared on {} \n", charFile), std::format("{} can no longer be moved.", charFile));
			}
			else
			{
				IniWriteW(moveCodeFile, "Settings", "Code", code);
				cmds->Print(std::format("OK Movechar code set to {} on {} \n", wstos(code), charFile),
				    std::format("{} can be moved with the code {}.", charFile, wstos(code)));
			}
		}
		cmds->Ok();
	}
} // namespace Plugins::Rename
