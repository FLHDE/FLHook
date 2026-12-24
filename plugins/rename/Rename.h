#pragma once

#include <FLHook.hpp>

namespace Plugins::Rename
{
	//! Struct to hold a clan/group tag. This contains the passwords used to manage and rename a character to use this tag
	struct TagData : Reflectable
	{
		std::wstring tag;
		std::wstring masterPassword;
		std::wstring renamePassword;
		long long lastAccess = 0;
		std::wstring description;
	};

	//! A struct to hold all the tags
	struct TagList : Reflectable
	{
		std::string File() override
		{
			char szDataPath[MAX_PATH];
			GetUserDataPath(szDataPath);
			return std::string(szDataPath) + R"(\Accts\MultiPlayer\tags.json)";
		}

		std::vector<TagData> tags;
		std::vector<TagData>::iterator FindTag(const std::wstring& tag);
		//! Finds the tag that this character name starts with.
		std::vector<TagData>::iterator FindTagOfCharacter(const std::wstring& charName);
		//! Finds a tag that this one cannot exist alongside, because one of them starts with the other.
		std::vector<TagData>::iterator FindConflictingTag(const std::wstring& tag);
	};

	//! Config data for this plugin
	struct Config : Reflectable
	{
		//! Json file the config is stored at
		std::string File() override { return "config/rename.json"; }
		uint renameCost = 0;
		int renameWaitTime = 0;
		uint moveCost = 0;
		uint tagCost = 2'500'000;
		bool asciiNamesOnly = false;
	};

	//! Minimum character name length constant
	constexpr int MinCharacterNameLength = 3;

	//! Global data for this plugin
	struct Global
	{
		ReturnCode returnCode = ReturnCode::Default;

		std::unique_ptr<Config> config = nullptr;
		//! The renames and moves of characters that have not left the server yet
		OfflineChanges offlineChanges;
		TagList tagList;
	};
	extern const std::unique_ptr<Global> global;

	// Rename.cpp
	void ThrowIfFailed(const cpp::result<void, Error>& result);

	// Tags.cpp
	void LoadTags();
	void UserCmd_MakeTag(ClientId client, const std::wstring& tag, const std::wstring& pass, const Text& description);
	void UserCmd_DropTag(ClientId client, const std::wstring& tag, const std::wstring& pass);
	void UserCmd_SetTagPass(ClientId client, const std::wstring& tag, const std::wstring& masterPassword, const std::wstring& renamePassword);
	void AdminCmd_ShowTags(CCmds* cmds);
	void AdminCmd_AddTag(CCmds* cmds, const std::wstring& tag, const std::wstring& password, const Text& description);
	void AdminCmd_DropTag(CCmds* cmds, const std::wstring& tag);

	// MoveCharacters.cpp
	void UserCmd_SetMoveCharCode(ClientId client, const std::wstring& code);
	void UserCmd_MoveChar(ClientId client, const std::wstring& movingCharName, const std::wstring& code);
	void AdminCmd_SetAccMoveCode(CCmds* cmds, const CharacterName& charname, const std::wstring& code);
} // namespace Plugins::Rename
