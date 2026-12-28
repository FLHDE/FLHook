// Shows on Discord who is online. After the bot of Freelancer: Sirius Revival.

#include "Discord.hpp"

namespace Plugins::Discord
{
	/** @brief Writes a text so that Discord shows it as it is. */
	std::wstring Escape(const std::wstring& text)
	{
		std::wstring escaped;
		for (const wchar_t letter : text)
		{
			if (letter < 0x80 && std::ispunct(letter))
				escaped += L'\\';
			escaped += letter;
		}
		return escaped;
	}

	/** @brief Finds out what is shown below the name of the bot. */
	std::wstring GetStatus()
	{
		const auto online = std::to_wstring(Hk::Admin::GetPlayers().size());
		const auto max = std::to_wstring(Players.GetMaxPlayerCount());
		return ReplaceStr(ReplaceStr(global->config.status, L"%online", online), L"%max", max);
	}

	/**
	 * @brief Describes a player.
	 * @param player The player.
	 * @return The line for the message.
	 */
	static std::wstring DescribePlayer(const PlayerInfo& player)
	{
		std::wstring line = std::format(L"**{}**", Escape(player.character));
		if (const auto* ship = Archetype::GetShip(Players[player.client].shipArchetype))
			line += L" \u2013 " + Escape(Hk::Message::GetWStringFromIdS(ship->iIdsName));
		if (const auto* system = Universe::get_system(player.systemId); system && global->config.showSystems)
			line += L", " + Escape(Hk::Message::GetWStringFromIdS(system->strid_name));
		return line + L"\n";
	}

	/**
	 * @brief Lists who is online.
	 * @return The text for the message.
	 */
	static std::wstring DescribePlayers()
	{
		constexpr size_t LONGEST = 3800; // Discord allows 4096 letters

		const auto players = Hk::Admin::GetPlayers();
		std::wstring text = std::format(L"Players: {} of {}\n\n", players.size(), Players.GetMaxPlayerCount());
		size_t listed = 0;
		for (const auto& player : players)
		{
			const auto line = DescribePlayer(player);
			if (text.size() + line.size() > LONGEST)
				break;
			text += line;
			listed++;
		}
		if (listed < players.size())
			text += std::format(L"and {} more\n", players.size() - listed);
		return text;
	}

	/** @brief Tells Discord which commands the bot has. */
	void RegisterCommands()
	{
		constexpr uint OK = 200;
		constexpr uint CREATED = 201;

		if (global->hasCommands) // Discord remembers them, and only allows 200 of these requests in a day
			return;
		const nlohmann::json command = {{"name", "online"}, {"description", "Shows who is on the server"}, {"type", 1}};
		SendRequest("POST", std::format("/applications/{}/commands", global->applicationId), command, [](const Answer& answer) {
			global->hasCommands = answer.status == OK || answer.status == CREATED;
			if (!global->hasCommands)
				Console::ConWarn(std::format("Discord: the command /online could not be created (error {}).", answer.status));
		});
	}

	/** @brief Answers somebody who has typed a command of the bot. */
	void AnswerCommand(const nlohmann::json& command)
	{
		constexpr int TYPED_COMMAND = 2;
		constexpr int MESSAGE = 4;
		constexpr uint GREEN = 0x57F287;

		if (command.at("type").get<int>() != TYPED_COMMAND || command.at("data").at("name").get<std::string>() != "online")
			return;

		const nlohmann::json embed = {
		    {"title", WStringToUtf8(global->config.title)},
		    {"color", GREEN},
		    {"description", WStringToUtf8(DescribePlayers())},
		};
		const auto path = std::format("/interactions/{}/{}/callback", command.at("id").get<std::string>(), command.at("token").get<std::string>());
		SendRequest("POST", path, {{"type", MESSAGE}, {"data", {{"embeds", nlohmann::json::array({embed})}}}}, [](const Answer& answer) {
			constexpr uint BAD_REQUEST = 400;
			if (answer.status >= BAD_REQUEST || !answer.status)
				Console::ConWarn(std::format("Discord: somebody has asked who is online, but Discord does not take the answer (error {}).", answer.status));
		});
	}
} // namespace Plugins::Discord
