#pragma once

#include <FLHook.hpp>

namespace Plugins::Rename
{
	/** @brief A tag, with its passwords. */
	struct TagData : Reflectable
	{
		std::wstring tag;
		SETTING(tag);
		std::wstring masterPassword;
		SETTING(masterPassword);
		std::wstring renamePassword;
		SETTING(renamePassword);
		long long lastAccess = 0;
		SETTING(lastAccess);
		std::wstring description;
		SETTING(description);
	};

	/** @brief All tags, as they are in the file. */
	struct TagList : Reflectable
	{
		std::string File() override
		{
			char dataPath[MAX_PATH];
			GetUserDataPath(dataPath);
			return std::string(dataPath) + R"(\Accts\MultiPlayer\tags.json)";
		}

		std::vector<TagData> tags;
		SETTING(tags);

		/**
		 * @brief Finds a tag.
		 * @param tag The tag.
		 * @return The tag, or the end of the list.
		 */
		std::vector<TagData>::iterator FindTag(const std::wstring& tag);

		/**
		 * @brief Finds the tag that the name of a character starts with.
		 * @param characterName The name of the character.
		 * @return The tag, or the end of the list.
		 */
		std::vector<TagData>::iterator FindTagOfCharacter(const std::wstring& characterName);

		/**
		 * @brief Finds a tag that this one can't exist alongside, because one of them starts with the other.
		 * @param tag The tag.
		 * @return The tag, or the end of the list.
		 */
		std::vector<TagData>::iterator FindConflictingTag(const std::wstring& tag);
	};

	/** @brief The settings of the plugin. */
	struct Config : Reflectable
	{
		std::string File() override { return "config/rename.json"; }

		uint renameCost = 0;
		SETTING(renameCost, "What it costs to rename a character, in credits.");

		int renameWaitTime = 86400;
		SETTING(renameWaitTime, "How long players have to wait until they can rename a character again, in seconds. 86400 is a day, and 0 switches it off.");

		uint moveCost = 0;
		SETTING(moveCost, "What it costs to move a character, in credits.");

		uint tagCost = 2'500'000;
		SETTING(tagCost, "What it costs to protect the tag of a clan with /tag create, in credits. Only players who know its password can use it then.");

		bool asciiNamesOnly = false;
		SETTING(asciiNamesOnly, "Only allows letters without accents, digits and the usual signs in names.");

		std::wstring allowedSigns;
		SETTING(allowedSigns, "If this is not empty, names can only have letters without accents, digits and these signs, for example &()[]{}<>-.:='_");

		bool refuseUnreadableNames = false;
		SETTING(refuseUnreadableNames, "Refuses names with four or more l and I in a row, such as lIlIlI, because nobody can read or type them.");
	};

	constexpr int MINIMUM_NAME_LENGTH = 3;

	/** @brief Lets other plugins rename characters, by the same rules as /rename. */
	class RenameCommunicator : public PluginCommunicator
	{
	  public:
		inline static const char* pluginName = "Rename";
		explicit RenameCommunicator(const std::string& plug);

		/**
		 * @brief Finds what it costs to rename a character.
		 * @return The price in credits.
		 */
		uint PluginCall(GetCost);

		/**
		 * @brief Finds out why a character can't be renamed. See GetProblemWithRename.
		 * @param characterName The name of the character.
		 * @param newCharacterName The new name.
		 * @param password The password for the tag, if there is one in the name.
		 * @return The reason, which is written for the player, or an empty text if they can.
		 */
		std::wstring PluginCall(
		    GetProblem, const std::wstring& characterName, const std::wstring& newCharacterName, const std::optional<std::wstring>& password);

		/**
		 * @brief Renames a character that is offline. See RenameCharacter.
		 * @param characterName The name of the character.
		 * @param newCharacterName The new name.
		 * @param password The password for the tag, if there is one in the name.
		 * @return Why it did not work, which is written for the player, or an empty text if it did.
		 */
		std::wstring PluginCall(Rename, const std::wstring& characterName, const std::wstring& newCharacterName, const std::optional<std::wstring>& password);
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global
	{
		ReturnCode returnCode = ReturnCode::Default;

		Config config;
		// The renames and moves of characters that have not left the server yet
		OfflineChanges offlineChanges;
		TagList tagList;
		std::unique_ptr<RenameCommunicator> communicator;
	};
	extern const std::unique_ptr<Global> global;

	/**
	 * @brief Throws an exception if something did not work, because moving and renaming characters takes several steps.
	 * @param result What a function has returned.
	 * @return The value of the result, if it has one.
	 */
	template<typename T>
	T ThrowIfFailed(const cpp::result<T, Error>& result)
	{
		if (result.has_error())
			throw std::runtime_error(ToNarrow(Hk::Err::ErrGetText(result.error())));
		if constexpr (!std::is_void_v<T>)
			return result.value();
	}

	// Rename.cpp

	/**
	 * @brief Finds when a character was last renamed.
	 * @param account The account of the character.
	 * @param characterName The name of the character.
	 * @return The time in seconds, as in Hk::Time::GetUnixSeconds, or 0.
	 */
	uint GetRenameTime(const CAccount* account, const std::wstring& characterName);

	/**
	 * @brief Remembers when a character was last renamed.
	 * @param account The account of the character.
	 * @param characterName The name of the character.
	 * @param time The time in seconds, or 0 to forget it.
	 */
	void SetRenameTime(const CAccount* account, const std::wstring& characterName, uint time);

	/**
	 * @brief Finds out why a character can't pay for something.
	 * @param characterName The name of the character, who can be online or offline.
	 * @param cost The price in credits.
	 * @return The reason, which is written for the player, or an empty text if they have enough.
	 */
	std::wstring GetProblemWithCost(const std::wstring& characterName, uint cost);

	/**
	 * @brief Takes the price for something that has worked. It is only taken then, so that nobody pays for nothing.
	 * @param characterName The name of the character.
	 * @param cost The price in credits.
	 */
	void Pay(const std::wstring& characterName, uint cost);

	/**
	 * @brief Finds out why a character can't be renamed: the name, the price, or that it was renamed not long ago.
	 * @param characterName The name of the character, who can be online or offline.
	 * @param newCharacterName The new name.
	 * @param password The password for the tag, if there is one in the name.
	 * @return The reason, which is written for the player, or an empty text if they can.
	 */
	std::wstring GetProblemWithRename(const std::wstring& characterName, const std::wstring& newCharacterName, const std::optional<std::wstring>& password);

	/**
	 * @brief Renames a character that is offline, and takes the price from it. If it does not work, it costs nothing. Whoever is logged in to the account with
	 * another character is kicked.
	 * @param characterName The name of the character.
	 * @param newCharacterName The new name.
	 * @param password The password for the tag, if there is one in the name.
	 * @return Why it did not work, which is written for the player, or an empty text if it did.
	 */
	std::wstring RenameCharacter(const std::wstring& characterName, const std::wstring& newCharacterName, const std::optional<std::wstring>& password);

	// Tags.cpp

	/** @brief Reads the tags from their file. */
	void LoadTags();

	/**
	 * @brief The command /tag create: protects a tag, so that others can't start their names with it.
	 * @param client The player.
	 * @param tag The tag.
	 * @param password The master password, which is needed to change the tag.
	 * @param description What the tag is for.
	 */
	void UserCmdMakeTag(ClientId client, const std::wstring& tag, const std::wstring& password, const Text& description);

	/**
	 * @brief The command /tag delete: gives a tag free again.
	 * @param client The player.
	 * @param tag The tag.
	 * @param password The master password.
	 */
	void UserCmdDropTag(ClientId client, const std::wstring& tag, const std::wstring& password);

	/**
	 * @brief The command /tag password: sets the password that players need for a name with the tag.
	 * @param client The player.
	 * @param tag The tag.
	 * @param masterPassword The master password.
	 * @param renamePassword The new password.
	 */
	void UserCmdSetTagPass(ClientId client, const std::wstring& tag, const std::wstring& masterPassword, const std::wstring& renamePassword);

	/**
	 * @brief The admin command "showtags": lists all tags with their passwords.
	 * @param admin Who has typed the command.
	 */
	void AdminCmdShowTags(CCmds* admin);

	/**
	 * @brief The admin command "addtag": reserves a tag for a clan.
	 * @param admin Who has typed the command.
	 * @param tag The tag.
	 * @param password The master password.
	 * @param description What the tag is for.
	 */
	void AdminCmdAddTag(CCmds* admin, const std::wstring& tag, const std::wstring& password, const Text& description);

	/**
	 * @brief The admin command "droptag": gives a reserved tag free again.
	 * @param admin Who has typed the command.
	 * @param tag The tag.
	 */
	void AdminCmdDropTag(CCmds* admin, const std::wstring& tag);

	// MoveCharacters.cpp

	/**
	 * @brief Called after a character was moved or renamed. The time of the last rename belongs to the character.
	 * @param oldAccount The account that it had.
	 * @param oldName The name that it had.
	 * @param newAccount The account that it has now.
	 * @param newName The name that it has now.
	 */
	void AfterMoveCharacter(CAccount* const& oldAccount, const std::wstring& oldName, CAccount* const& newAccount, const std::wstring& newName);

	/**
	 * @brief The command /movecode: sets the code that is needed to move this character to another account.
	 * @param client The player.
	 * @param code The code, or "none" if nobody can do that.
	 */
	void UserCmdSetMoveCharCode(ClientId client, const std::wstring& code);

	/**
	 * @brief The command /movechar: moves a character from another account to this one.
	 * @param client The player.
	 * @param movingCharacterName The character.
	 * @param code Its code.
	 */
	void UserCmdMoveChar(ClientId client, const std::wstring& movingCharacterName, const std::wstring& code);

	/**
	 * @brief The admin command "setaccmovecode": sets the code for all characters on an account.
	 * @param admin Who has typed the command.
	 * @param characterName A character on the account.
	 * @param code The code, or "none" if nobody can move them.
	 */
	void AdminCmdSetAccMoveCode(CCmds* admin, const CharacterName& characterName, const std::wstring& code);
} // namespace Plugins::Rename
