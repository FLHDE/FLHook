// Writes into the channels of Discord.

#include "Discord.hpp"

namespace Plugins::Discord
{
	constexpr size_t LONGEST_MESSAGE = 2000; // Discord doesn't take more letters

	/** @brief Checks whether a text can be the ID of a channel. */
	bool IsChannelId(const std::string& channel)
	{
		return !channel.empty() && std::ranges::all_of(channel, [](char digit) { return digit >= '0' && digit <= '9'; });
	}

	/** @brief Writes something into a channel. */
	bool WriteToChannel(const std::string& channel, const std::wstring& text)
	{
		constexpr size_t MOST_LINES = 100; // if Discord can't be reached

		if (global->config.token.empty() || global->isRefused || !IsChannelId(channel))
			return false;

		auto& lines = global->outboxes[channel].lines;
		for (size_t start = 0; start < text.size(); start += LONGEST_MESSAGE)
			lines.push_back(text.substr(start, LONGEST_MESSAGE));
		while (lines.size() > MOST_LINES)
			lines.pop_front();
		return true;
	}

	/**
	 * @brief Takes as many of the lines as fit into one message.
	 * @param lines The lines that wait.
	 * @return The text of the message.
	 */
	static std::wstring TakeMessage(std::deque<std::wstring>& lines)
	{
		std::wstring text;
		while (!lines.empty() && (text.empty() || text.size() + 1 + lines.front().size() <= LONGEST_MESSAGE))
		{
			if (!text.empty())
				text += L'\n';
			text += lines.front();
			lines.pop_front();
		}
		return text;
	}

	/**
	 * @brief Finds out how long the bot has to wait after it has written too much.
	 * @param answer What Discord has answered.
	 * @return The time in milliseconds.
	 */
	static mstime ReadPause(const Answer& answer)
	{
		constexpr double SHORTEST = 1;
		constexpr double LONGEST = 3600;
		const auto json = nlohmann::json::parse(answer.text, nullptr, false);
		const bool hasPause = json.is_object() && json.contains("retry_after") && json["retry_after"].is_number();
		return static_cast<mstime>(std::clamp(hasPause ? json["retry_after"].get<double>() : SHORTEST, SHORTEST, LONGEST) * 1000);
	}

	/**
	 * @brief Looks whether Discord has taken a message.
	 * @param channel The ID of the channel.
	 * @param answer What Discord has answered.
	 */
	static void ReadAnswer(const std::string& channel, const Answer& answer)
	{
		constexpr uint BAD_REQUEST = 400;
		constexpr uint TOO_MANY_REQUESTS = 429;
		constexpr uint SERVER_ERROR = 500;
		constexpr mstime PAUSE = 10'000;

		auto& outbox = global->outboxes[channel];
		outbox.isSending = false;
		if (answer.status == TOO_MANY_REQUESTS)
			outbox.nextTime = Hk::Time::GetUnixMiliseconds() + ReadPause(answer);
		else if (!answer.status || answer.status >= SERVER_ERROR)
			outbox.nextTime = Hk::Time::GetUnixMiliseconds() + PAUSE;
		else
		{
			outbox.message.clear();
			if (answer.status >= BAD_REQUEST && !std::exchange(outbox.isRefused, true))
				Console::ConWarn(
				    std::format("Discord: the bot can't write into the channel {} (error {}). Please check the ID of the channel, and whether the bot "
				                "may write there.",
				        channel,
				        answer.status));
		}
	}

	/** @brief Sends what waits to be written into the channels. */
	void UpdateMessages()
	{
		constexpr int WITHOUT_PREVIEWS = 4; // of links

		for (auto& [channel, outbox] : global->outboxes)
		{
			if (outbox.isSending || Hk::Time::GetUnixMiliseconds() < outbox.nextTime)
				continue;
			if (outbox.message.empty())
				outbox.message = TakeMessage(outbox.lines);
			if (outbox.message.empty())
				continue;

			outbox.isSending = true;
			const nlohmann::json message = {
			    {"content", WStringToUtf8(outbox.message)},
			    {"allowed_mentions", {{"parse", nlohmann::json::array()}}}, // nobody in the game should be able to call all people on Discord
			    {"flags", WITHOUT_PREVIEWS},
			};
			SendRequest("POST", std::format("/channels/{}/messages", channel), message, [channel](const Answer& answer) { ReadAnswer(channel, answer); });
		}
	}
} // namespace Plugins::Discord
