#include "Rename.h"

namespace Plugins::Rename
{
	/**
	 * @brief Moves a character to the account of another one. Both are offline.
	 * @param destinationCharName A character on the account.
	 * @param movingCharName The character that is moved.
	 */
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

	/**
	 * @brief Checks whether the account of a character is banned.
	 * @param charname The name of the character.
	 * @return True if that is the case.
	 */
	static bool IsBanned(const std::wstring& charname)
	{
		std::error_code error;
		return std::filesystem::exists(Hk::Client::GetAccountFolder(Hk::Client::GetAccountByCharName(charname).value()) + "banned", error);
	}

	void UserCmd_MoveChar(ClientId client, const std::wstring& movingCharName, const std::wstring& code)
	{
		if (auto base = Hk::Player::GetCurrentBase(client); base.has_error())
		{
			PrintUserCmdText(client, L"You have to be docked at a base.");
			return;
		}

		std::string scFile = GetUserFilePath(movingCharName, "-movechar.ini");
		if (scFile.empty())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(Error::CharacterDoesNotExist));
			return;
		}

		// Without a code, the owner has not allowed anyone to move the character
		if (std::wstring targetCode = IniGetWS(scFile, "Settings", "Code", L""); targetCode.empty() || targetCode != code)
		{
			PrintUserCmdText(client, L"The code is wrong, or this character has none. /movecode sets it.");
			return;
		}

		if (IsBanned(movingCharName))
		{
			PrintUserCmdText(client, L"The account of this character is banned.");
			return;
		}

		std::wstring charname = ToWChar(Players.GetActiveCharacterName(client));

		// If the server finds something wrong with a player when it saves the character, it kicks them
		Hk::Player::SaveChar(charname);
		Hk::Player::SaveChar(movingCharName);

		if (!Hk::Player::CanPay(client, global->config.moveCost))
			return;

		CAccount const* acc = Players.FindAccountFromClientID(client);
		if (acc && acc->iNumberOfCharacters >= 5)
		{
			PrintUserCmdText(client, L"Your account already has five characters.");
			return;
		}

		const auto sourceAcc = Hk::Client::GetAccountByCharName(movingCharName);

		Hk::Player::RemoveCash(charname, global->config.moveCost);
		Hk::Player::SaveChar(charname);

		::DeleteFileA(scFile.c_str());

		global->offlineChanges.Add(wstos(std::format(L"Move of character {} from {} to {}",
		                               movingCharName,
		                               Hk::Client::GetAccountID(sourceAcc.value()).value(),
		                               Hk::Client::GetAccountIdByClientID(client))),
		    {charname, movingCharName},
		    L"Moving character, please wait 10 seconds before reconnecting",
		    [charname, movingCharName] { MoveCharacter(charname, movingCharName); });
	}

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
