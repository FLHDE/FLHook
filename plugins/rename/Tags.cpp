#include "Rename.hpp"

namespace Plugins::Rename
{
	void LoadTags()
	{
		global->tagList = Serializer::JsonToObject<TagList>();
	}

	/** @brief Writes the tags to their file. */
	static void SaveTags()
	{
		Serializer::SaveToJson(global->tagList);
	}

	/**
	 * @brief Adds a tag.
	 * @param tag The tag.
	 * @param password The master password.
	 * @param description What the tag is for.
	 */
	static void CreateTag(const std::wstring& tag, const std::wstring& password, const std::wstring& description)
	{
		TagData data;
		data.tag = tag;
		data.masterPassword = password;
		data.lastAccess = Hk::Time::GetUnixSeconds();
		data.description = description;
		global->tagList.tags.push_back(data);
		SaveTags();
	}

	void UserCmdMakeTag(ClientId client, const std::wstring& tag, const std::wstring& password, const Text& description)
	{
		if (auto base = Hk::Player::GetCurrentBase(client); base.has_error())
		{
			PrintUserCmdText(client, L"You have to be docked at a base.");
			return;
		}

		if (tag.size() < MINIMUM_NAME_LENGTH)
		{
			PrintUserCmdText(client, std::format(L"The tag has to have at least {} characters.", MINIMUM_NAME_LENGTH));
			return;
		}

		if (global->tagList.FindConflictingTag(tag) != global->tagList.tags.end())
		{
			PrintUserCmdText(client, L"There already is a tag that starts in the same way.");
			return;
		}

		// If the server finds something wrong with a player when it saves the character, it kicks them
		const auto characterName = Hk::Client::GetCharacterNameByID(client);
		Hk::Player::SaveChar(characterName.value());
		if (Hk::Client::GetClientIdFromCharName(characterName.value()) == UINT_MAX)
			return;

		if (!Hk::Player::CanPay(client, global->config.tagCost))
			return;

		Hk::Player::RemoveCash(client, global->config.tagCost);

		CreateTag(tag, password, description);
		PrintUserCmdText(client, std::format(L"The tag {0} is yours now. Type /tag password {0} {1} and a password for the members.", tag, password));
		AddLog(LogType::Normal,
		    LogLevel::Info,
		    ToNarrow(std::format(L"Tag {} created by {} ({})", tag, characterName.value(), Hk::Client::GetAccountIdByClientID(client))));
	}

	void UserCmdDropTag(ClientId client, const std::wstring& tag, const std::wstring& password)
	{
		std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));

		if (const auto data = global->tagList.FindTag(tag); data != global->tagList.tags.end() && password == data->masterPassword)
		{
			global->tagList.tags.erase(data);
			SaveTags();
			PrintUserCmdText(client, std::format(L"The tag {} is free again.", tag));
			AddLog(LogType::Normal,
			    LogLevel::Info,
			    ToNarrow(std::format(L"Tag {} dropped by {} ({})", tag, characterName, Hk::Client::GetAccountIdByClientID(client))));
			return;
		}

		PrintUserCmdText(client, L"The tag or the master password is wrong.");
	}

	void UserCmdSetTagPass(ClientId client, const std::wstring& tag, const std::wstring& masterPassword, const std::wstring& renamePassword)
	{
		if (const auto& data = global->tagList.FindTag(tag); data != global->tagList.tags.end() && masterPassword == data->masterPassword)
		{
			data->renamePassword = renamePassword;
			SaveTags();
			PrintUserCmdText(client, std::format(L"Everyone who knows the password {} can use the tag {} now.", renamePassword, tag));
			return;
		}
		PrintUserCmdText(client, L"The tag or the master password is wrong.");
	}

	void AdminCmdShowTags(CCmds* admin)
	{
		const auto now = Hk::Time::GetUnixSeconds();
		for (const auto& tag : global->tagList.tags)
		{
			const int days = static_cast<int>(now - tag.lastAccess) / (24 * 3600);
			admin->Print(ToNarrow(std::format(L"tag={} master_password={} rename_password={} last_access={} days description={}\n",
			                 tag.tag,
			                 tag.masterPassword,
			                 tag.renamePassword,
			                 days,
			                 tag.description)),
			    ToNarrow(std::format(L"{} - {}. Master password: {}, password for the name: {}. Last used {} days ago.",
			        tag.tag,
			        tag.description,
			        tag.masterPassword,
			        tag.renamePassword.empty() ? L"none" : tag.renamePassword,
			        days)));
		}
		if (global->tagList.tags.empty())
			admin->Print("OK", "No tags are reserved.");
		else
			admin->Ok();
	}

	void AdminCmdAddTag(CCmds* admin, const std::wstring& tag, const std::wstring& password, const Text& description)
	{
		if (tag.size() < MINIMUM_NAME_LENGTH)
		{
			admin->Fail(std::format("The tag has to have at least {} characters.", MINIMUM_NAME_LENGTH));
			return;
		}

		if (global->tagList.FindConflictingTag(tag) != global->tagList.tags.end())
		{
			admin->Fail("There already is a tag that starts in the same way.");
			return;
		}

		CreateTag(tag, password, description);
		admin->Print(ToNarrow(std::format(L"Created faction tag {} with master password {}", tag, password)),
		    ToNarrow(std::format(L"Reserved the tag {} with the master password {}.", tag, password)));
	}

	void AdminCmdDropTag(CCmds* admin, const std::wstring& tag)
	{
		if (const auto data = global->tagList.FindTag(tag); data != global->tagList.tags.end())
		{
			global->tagList.tags.erase(data);
			SaveTags();
			admin->Print("OK Tag dropped", std::format("The tag {} is free again.", ToNarrow(tag)));
			return;
		}

		admin->Fail("There is no such tag.");
	}

	std::vector<TagData>::iterator TagList::FindTag(const std::wstring& tag)
	{
		return std::ranges::find_if(tags, [&tag](const TagData& data) { return data.tag == tag; });
	}

	std::vector<TagData>::iterator TagList::FindTagOfCharacter(const std::wstring& characterName)
	{
		return std::ranges::find_if(tags, [&characterName](const TagData& data) { return characterName.starts_with(data.tag); });
	}

	std::vector<TagData>::iterator TagList::FindConflictingTag(const std::wstring& tag)
	{
		return std::ranges::find_if(tags, [&tag](const TagData& data) { return tag.starts_with(data.tag) || data.tag.starts_with(tag); });
	}
} // namespace Plugins::Rename

using namespace Plugins::Rename;
