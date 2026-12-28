// Connects the chat of the game to a channel on Discord, so that both sides can read each other.

#include "Discord.hpp"

#include <regex>

namespace Plugins::Discord
{
	/** @brief Called when a chat message has been sent. If everybody in the game can read it, so can Discord. */
	void AfterSubmitChat(const ClientId& client, const ulong& size, void const* const& rdl, const ClientId& to, [[maybe_unused]] const int& unknown)
	{
		if (global->config.chatChannel.empty() || to != SpecialChatIds::UNIVERSE || client == SpecialChatIds::CONSOLE)
			return;
		if (const auto name = Hk::Client::GetCharacterNameByID(client); name.has_value())
			WriteToChannel(global->config.chatChannel, std::format(L"**{}**: {}", Escape(name.value()), Escape(Hk::Message::ReadChatText(rdl, size))));
	}

	/**
	 * @brief Reads a name that Discord may leave out.
	 * @param json What has the name.
	 * @param key What the name is called.
	 * @return The name, or an empty text.
	 */
	static std::string ReadName(const nlohmann::json& json, const std::string& key)
	{
		const auto name = json.is_object() ? json.value(key, nlohmann::json()) : nlohmann::json();
		return name.is_string() ? name.get<std::string>() : "";
	}

	/**
	 * @brief Finds out how Discord shows somebody.
	 * @param user The user.
	 * @param member What is special about them on this Discord server.
	 * @return The name.
	 */
	static std::string GetShownName(const nlohmann::json& user, const nlohmann::json& member)
	{
		for (const auto& name : {ReadName(member, "nick"), ReadName(user, "global_name")})
		{
			if (!name.empty())
				return name;
		}
		return ReadName(user, "username");
	}

	/**
	 * @brief Replaces what has a special form on Discord, for example <:smile:123>.
	 * @param message What Discord tells about the message.
	 * @return The text.
	 */
	static std::string ReadText(const nlohmann::json& message)
	{
		auto text = message.at("content").get<std::string>();
		for (const auto& user : message.value("mentions", nlohmann::json::array()))
		{
			const auto name = "@" + GetShownName(user, user.value("member", nlohmann::json()));
			const auto id = user.at("id").get<std::string>();
			text = ReplaceStr(ReplaceStr(text, std::format("<@{}>", id), name), std::format("<@!{}>", id), name);
		}

		static const std::regex emoji("<a?(:[A-Za-z0-9_]+:)[0-9]+>");
		static const std::regex role("<@&[0-9]+>");
		static const std::regex channel("<#[0-9]+>");
		static const std::regex time("<t:[^<>]*>");
		text = std::regex_replace(text, emoji, "$1");
		text = std::regex_replace(text, role, "@role");
		text = std::regex_replace(text, channel, "#channel");
		return std::regex_replace(text, time, "(time)");
	}

	/**
	 * @brief Turns a text into one that the game can show in one line.
	 * @param text The text, in UTF-8.
	 * @param longest The most letters that it can have.
	 * @return The text.
	 */
	static std::wstring Simplify(const std::string& text, size_t longest)
	{
		std::wstring simple;
		for (const wchar_t letter : Utf8ToWString(text))
		{
			// The font of the game has no emojis. They consist of the first two, which are not used for anything else, and of the other two.
			const bool isEmoji = letter >= 0xD800 && letter <= 0xDFFF || letter == 0xFE0F || letter == 0x200D;
			if (letter < L' ' || letter == L' ')
			{
				if (!simple.empty() && simple.back() != L' ')
					simple += L' ';
			}
			else if (!isEmoji)
				simple += letter;
		}
		if (simple.ends_with(L' '))
			simple.pop_back();
		return simple.size() <= longest ? simple : simple.substr(0, longest) + L"...";
	}

	/** @brief Shows a message from Discord to the players. */
	void ReadChat(const nlohmann::json& message)
	{
		constexpr int NORMAL = 0;
		constexpr int ANSWER = 19; // to another message
		constexpr size_t LONGEST_NAME = 40;
		constexpr size_t LONGEST_TEXT = 300;

		const auto type = message.value("type", NORMAL);
		const auto& author = message.at("author");
		if (message.at("channel_id") != global->config.chatChannel || author.value("bot", false) || type != NORMAL && type != ANSWER)
			return;

		const auto text = Simplify(ReadText(message), LONGEST_TEXT);
		if (text.empty())
			return; // it is only a picture, for example

		const auto name = L"[Discord] " + Simplify(GetShownName(author, message.value("member", nlohmann::json())), LONGEST_NAME);
		for (const auto& player : Hk::Admin::GetPlayers())
		{
			if (ClientInfo[player.client].readsUniverseChat)
				Hk::Message::FormatSendChat(player.client, name, text, L"FFFFFF");
		}
	}
} // namespace Plugins::Discord
