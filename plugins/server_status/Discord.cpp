// Shows in a channel of Discord who is online. After the bot of Freelancer: Sirius Revival, but with a webhook, which needs no program of its own.

#include "ServerStatus.hpp"

namespace Plugins::ServerStatus
{
	constexpr uint GREEN = 0x57F287;
	constexpr uint RED = 0xED4245;

	/**
	 * @brief Writes a text so that Discord shows it as it is. Names can have signs that would make it bold, or mention somebody.
	 * @param text The text.
	 * @return The text for a message.
	 */
	static std::string Escape(const std::wstring& text)
	{
		std::string escaped;
		for (const char letter : WStringToUtf8(text))
		{
			if (std::ispunct(static_cast<unsigned char>(letter)) && static_cast<unsigned char>(letter) < 0x80)
				escaped += '\\';
			escaped += letter;
		}
		return escaped;
	}

	/**
	 * @brief Describes a player.
	 * @param player The player.
	 * @return The line for the message.
	 */
	static std::string DescribePlayer(const PlayerInfo& player)
	{
		std::string line = std::format("**{}**", Escape(player.character));
		if (const auto* ship = Archetype::GetShip(Players[player.client].shipArchetype))
			line += " \u2013 " + Escape(Hk::Message::GetWStringFromIdS(ship->iIdsName));
		if (const auto* system = Universe::get_system(player.systemId); system && global->config.discordShowSystems)
			line += ", " + Escape(Hk::Message::GetWStringFromIdS(system->strid_name));
		return line + "\n";
	}

	/**
	 * @brief Lists who is online.
	 * @return The text for the message.
	 */
	static std::string DescribePlayers()
	{
		constexpr size_t LONGEST = 3800; // Discord allows 4096 letters

		const auto players = Hk::Admin::GetPlayers();
		std::string text = std::format("{} of {} players are online.\n\n", players.size(), Players.GetMaxPlayerCount());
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
			text += std::format("and {} more\n", players.size() - listed);
		return text;
	}

	/**
	 * @brief Writes the message, or changes it if there is one already.
	 * @param color The color at the side.
	 * @param text The text.
	 * @return The answer of Discord as soon as there is one.
	 */
	static std::future<Hk::Http::Answer> SendMessageToDiscord(uint color, const std::string& text)
	{
		const nlohmann::json message = {
		    {"allowed_mentions", {{"parse", nlohmann::json::array()}}},
		    {"embeds",
		        {{
		            {"title", global->config.discordTitle},
		            {"color", color},
		            {"description", std::format("{}\nUpdated <t:{}:R>", text, Hk::Time::GetUnixSeconds())}, // Discord shows how long ago that is
		        }}},
		};
		const auto& webhook = global->config.discordWebhook;
		const auto& id = global->discordMessage.id;
		return id.empty()
		    ? Hk::Http::SendJson("POST", webhook + "?wait=true", message.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace))
		    : Hk::Http::SendJson("PATCH", std::format("{}/messages/{}", webhook, id), message.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
	}

	/**
	 * @brief Remembers which message is changed from now on, also after the server was restarted.
	 * @param id The ID of the message, or an empty text if there is none.
	 */
	static void SetMessage(const std::string& id)
	{
		global->discordMessage.id = id;
		Serializer::SaveToJson(global->discordMessage);
	}

	/**
	 * @brief Looks at what Discord has answered.
	 * @param answer The answer.
	 */
	static void ReadAnswer(const Hk::Http::Answer& answer)
	{
		constexpr uint OK = 200;
		constexpr uint BAD_REQUEST = 400;
		constexpr uint NOT_FOUND = 404;
		constexpr uint TOO_MANY_REQUESTS = 429;
		constexpr uint SERVER_ERROR = 500;

		const bool isNew = global->discordMessage.id.empty();
		if (answer.status == OK)
		{
			global->hasDiscordProblem = false;
			const auto message = nlohmann::json::parse(answer.text, nullptr, false);
			if (isNew && message.is_object() && message.value("id", nlohmann::json()).is_string())
				SetMessage(message["id"].get<std::string>());
		}
		else if (answer.status == NOT_FOUND && !isNew)
		{
			SetMessage(""); // somebody has deleted it
		}
		else if (answer.status >= BAD_REQUEST && answer.status < SERVER_ERROR && answer.status != TOO_MANY_REQUESTS)
		{
			global->isDiscordOff = true;
			Console::ConErr(
			    std::format("Server Status: Discord does not accept the webhook (error {}). Please check the setting discordWebhook.", answer.status));
		}
		else if (!global->hasDiscordProblem)
		{
			global->hasDiscordProblem = true;
			Console::ConWarn(std::format("Server Status: Discord can't be reached (error {}). The plugin tries it again every minute.", answer.status));
		}
	}

	/** @brief Updates the message in Discord, if there should be one. */
	void UpdateDiscord()
	{
		auto& answer = global->discordAnswer;
		if (answer.valid())
		{
			if (answer.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
				return;
			ReadAnswer(answer.get());
		}
		if (!global->config.discordWebhook.empty() && !global->isDiscordOff)
			answer = SendMessageToDiscord(GREEN, DescribePlayers());
	}

	/** @brief Shows in Discord that the server is offline. */
	void SayGoodbyeToDiscord()
	{
		constexpr std::chrono::seconds PATIENCE(3);
		auto& answer = global->discordAnswer;
		if (answer.valid() && answer.wait_for(PATIENCE) == std::future_status::ready) // otherwise the message before could arrive after this one
			ReadAnswer(answer.get());
		if (!global->config.discordWebhook.empty() && !global->isDiscordOff && !global->discordMessage.id.empty())
			SendMessageToDiscord(RED, "The server is offline.\n").wait_for(PATIENCE);
	}
} // namespace Plugins::ServerStatus
