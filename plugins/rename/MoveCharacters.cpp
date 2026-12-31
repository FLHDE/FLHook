#include "Rename.hpp"

namespace Plugins::Rename
{
	/** @brief Called after a character was moved. The time of the last rename belongs to the character. */
	void AfterMoveCharacter(CAccount* const& oldAccount, [[maybe_unused]] const std::wstring& oldName, CAccount* const& newAccount, const std::wstring& newName)
	{
		if (oldAccount == newAccount)
			return; // it only has another name

		SetRenameTime(newAccount, newName, GetRenameTime(oldAccount, newName));
		SetRenameTime(oldAccount, newName, 0);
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

	/**
	 * @brief Finds out why a character can't be moved to the account of another one.
	 * @param characterName The character who pays for it.
	 * @param movingCharacterName The character that is moved.
	 * @param code What the player has typed as its code.
	 * @return The reason, or an empty text if it can.
	 */
	static std::wstring GetProblemWithMove(const std::wstring& characterName, const std::wstring& movingCharacterName, const std::wstring& code)
	{
		const auto account = Hk::Client::GetAccountByCharName(characterName);
		const auto oldAccount = Hk::Client::GetAccountByCharName(movingCharacterName);
		if (account.has_error() || oldAccount.has_error())
			return Hk::Err::ErrGetText(Error::CharacterDoesNotExist);

		if (oldAccount.value() == account.value())
			return L"This character is on your account already.";

		// Without a code, the owner has not allowed anyone to move the character
		const std::wstring rightCode = IniGetWS(GetUserFilePath(movingCharacterName, "-movechar.ini"), "Settings", "Code", L"");
		if (rightCode.empty() || rightCode != code)
			return L"The code is wrong, or this character has none. /movecode sets it.";

		if (IsBanned(oldAccount.value()))
			return L"The account of this character is banned.";

		if (const auto problem = GetProblemWithCost(characterName, global->config.moveCost); !problem.empty())
			return problem;

		if (account.value()->iNumberOfCharacters >= 5)
			return L"Your account already has five characters.";
		return L"";
	}

	/**
	 * @brief Moves a character to the account of another one, who pays for it. Both are offline. If it does not work, it costs nothing and the code stays.
	 * @param characterName The character who pays for it.
	 * @param movingCharacterName The character that is moved.
	 * @param code What the player has typed as its code.
	 */
	static void MoveCharacter(const std::wstring& characterName, const std::wstring& movingCharacterName, const std::wstring& code)
	{
		// Checked again, because somebody else could have used the code in the meantime
		if (const auto problem = GetProblemWithMove(characterName, movingCharacterName, code); !problem.empty())
			throw std::runtime_error(ToNarrow(problem));

		const std::string codeFile = GetUserFilePath(movingCharacterName, "-movechar.ini"); // in the folder of the old account
		ThrowIfFailed(Hk::Player::MoveToAccount(movingCharacterName, ThrowIfFailed(Hk::Client::GetAccountByCharName(characterName))));
		::DeleteFileA(codeFile.c_str());
		Pay(characterName, global->config.moveCost);
	}

	/** @brief The command /movechar: moves a character from another account to this one. */
	void UserCmdMoveChar(ClientId client, const std::wstring& movingCharacterName, const std::wstring& code)
	{
		if (auto base = Hk::Player::GetCurrentBase(client); base.has_error())
		{
			PrintUserCmdText(client, L"You have to be docked at a base.");
			return;
		}

		const std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));
		if (const auto problem = GetProblemWithMove(characterName, movingCharacterName, code); !problem.empty())
		{
			PrintUserCmdText(client, problem);
			return;
		}

		// If the server finds something wrong with a player when it saves the character, it kicks them
		Hk::Player::SaveChar(movingCharacterName);
		Hk::Player::SaveChar(characterName);
		if (!Hk::Client::IsValidClientID(client))
			return;

		global->offlineChanges.Add(ToNarrow(std::format(L"Move of character {} from {} to {}",
		                               movingCharacterName,
		                               Hk::Client::GetAccountID(Hk::Client::GetAccountByCharName(movingCharacterName).value()).value_or(L""),
		                               Hk::Client::GetAccountIdByClientID(client))),
		    {characterName, movingCharacterName},
		    L"Moving character, please wait 10 seconds before reconnecting",
		    [characterName, movingCharacterName, code] { MoveCharacter(characterName, movingCharacterName, code); });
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
