#include "Rename.h"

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

	void UserCmd_MakeTag(ClientId client, const std::wstring& tag, const std::wstring& pass, const Text& description)
	{
		if (auto base = Hk::Player::GetCurrentBase(client); base.has_error())
		{
			PrintUserCmdText(client, L"You have to be docked at a base.");
			return;
		}

		if (tag.size() < MinCharacterNameLength)
		{
			PrintUserCmdText(client, std::format(L"The tag has to have at least {} characters.", MinCharacterNameLength));
			return;
		}

		if (global->tagList.FindConflictingTag(tag) != global->tagList.tags.end())
		{
			PrintUserCmdText(client, L"There already is a tag that starts in the same way.");
			return;
		}

		// If the server finds something wrong with a player when it saves the character, it kicks them
		const auto charName = Hk::Client::GetCharacterNameByID(client);
		Hk::Player::SaveChar(charName.value());
		if (Hk::Client::GetClientIdFromCharName(charName.value()) == UINT_MAX)
			return;

		if (!Hk::Player::CanPay(client, global->config.tagCost))
			return;

		Hk::Player::RemoveCash(client, global->config.tagCost);

		CreateTag(tag, pass, description);
		PrintUserCmdText(client, std::format(L"The tag {0} is yours now. Type /tag password {0} {1} and a password for the members.", tag, pass));
		AddLog(LogType::Normal,
		    LogLevel::Info,
		    wstos(std::format(L"Tag {} created by {} ({})", tag, charName.value(), Hk::Client::GetAccountIdByClientID(client))));
	}

	void UserCmd_DropTag(ClientId client, const std::wstring& tag, const std::wstring& pass)
	{
		std::wstring charname = ToWChar(Players.GetActiveCharacterName(client));

		if (const auto data = global->tagList.FindTag(tag); data != global->tagList.tags.end() && pass == data->masterPassword)
		{
			global->tagList.tags.erase(data);
			SaveTags();
			PrintUserCmdText(client, std::format(L"The tag {} is free again.", tag));
			AddLog(
			    LogType::Normal, LogLevel::Info, wstos(std::format(L"Tag {} dropped by {} ({})", tag, charname, Hk::Client::GetAccountIdByClientID(client))));
			return;
		}

		PrintUserCmdText(client, L"The tag or the master password is wrong.");
	}

	void UserCmd_SetTagPass(ClientId client, const std::wstring& tag, const std::wstring& masterPassword, const std::wstring& renamePassword)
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

	void AdminCmd_ShowTags(CCmds* cmds)
	{
		const auto curr_time = Hk::Time::GetUnixSeconds();
		for (const auto& tag : global->tagList.tags)
		{
			const int days = static_cast<int>(curr_time - tag.lastAccess) / (24 * 3600);
			cmds->Print(wstos(std::format(L"tag={} master_password={} rename_password={} last_access={} days description={}\n",
			                tag.tag,
			                tag.masterPassword,
			                tag.renamePassword,
			                days,
			                tag.description)),
			    wstos(std::format(L"{} - {}. Master password: {}, password for the name: {}. Last used {} days ago.",
			        tag.tag,
			        tag.description,
			        tag.masterPassword,
			        tag.renamePassword.empty() ? L"none" : tag.renamePassword,
			        days)));
		}
		if (global->tagList.tags.empty())
			cmds->Print("OK", "No tags are reserved.");
		else
			cmds->Ok();
	}

	void AdminCmd_AddTag(CCmds* cmds, const std::wstring& tag, const std::wstring& password, const Text& description)
	{
		if (tag.size() < MinCharacterNameLength)
		{
			cmds->Fail(std::format("The tag has to have at least {} characters.", MinCharacterNameLength));
			return;
		}

		if (global->tagList.FindConflictingTag(tag) != global->tagList.tags.end())
		{
			cmds->Fail("There already is a tag that starts in the same way.");
			return;
		}

		CreateTag(tag, password, description);
		cmds->Print(wstos(std::format(L"Created faction tag {} with master password {}", tag, password)),
		    wstos(std::format(L"Reserved the tag {} with the master password {}.", tag, password)));
	}

	void AdminCmd_DropTag(CCmds* cmds, const std::wstring& tag)
	{
		if (const auto data = global->tagList.FindTag(tag); data != global->tagList.tags.end())
		{
			global->tagList.tags.erase(data);
			SaveTags();
			cmds->Print("OK Tag dropped", std::format("The tag {} is free again.", wstos(tag)));
			return;
		}

		cmds->Fail("There is no such tag.");
	}

	std::vector<TagData>::iterator TagList::FindTag(const std::wstring& tag)
	{
		return std::ranges::find_if(tags, [&tag](const TagData& data) { return data.tag == tag; });
	}

	std::vector<TagData>::iterator TagList::FindTagOfCharacter(const std::wstring& charName)
	{
		return std::ranges::find_if(tags, [&charName](const TagData& data) { return charName.starts_with(data.tag); });
	}

	std::vector<TagData>::iterator TagList::FindConflictingTag(const std::wstring& tag)
	{
		return std::ranges::find_if(tags, [&tag](const TagData& data) { return tag.starts_with(data.tag) || data.tag.starts_with(tag); });
	}
} // namespace Plugins::Rename

using namespace Plugins::Rename;
REFL_AUTO(type(TagData), field(tag), field(masterPassword), field(renamePassword), field(lastAccess), field(description));
REFL_AUTO(type(TagList), field(tags));
