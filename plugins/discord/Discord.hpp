#pragma once

#include "Internet.hpp"
#include "WebSocket.hpp"

#include <deque>

namespace Plugins::Discord
{
	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/discord.json"; }

		std::string token;
		SETTING(token,
		    "The token of your bot, which is its password. The guide tells how to get one. Keep it secret, because everybody who has it can use the bot. "
		    "Without it, the plugin does nothing.");

		std::wstring status = L"with %online/%max players";
		SETTING(status,
		    "What Discord shows below the name of the bot. %online and %max are replaced with how many players there are and how many there can be. Nothing is "
		    "shown if it is empty.");

		std::wstring title = L"Who Is Online";
		SETTING(title, "The title of the answer to /online, for example the name of your server.", NotBlank());

		bool showSystems = false;
		SETTING(showSystems, "/online also tells which system the players are in.");

		std::string chatChannel;
		SETTING(chatChannel,
		    "The ID of a channel on Discord. The players and the people in this channel can read each other then, as far as the players write to everyone on "
		    "the server. The guide tells how to find the ID. The chat stays in the game if it is empty.",
		    Title("Channel for the chat"));

		std::string address = "https://discord.com/api/v10";
		SETTING(address, "Where Discord is. Only change it if the server can't reach Discord directly, and you know another way.", Title("Address of Discord"),
		    NotBlank());
	};

	/** @brief Lets other plugins write to Discord. */
	class DiscordCommunicator : public PluginCommunicator
	{
	  public:
		inline static const char* pluginName = "Discord";
		explicit DiscordCommunicator(const std::string& plug);

		/**
		 * @brief Writes something into a channel. See WriteToChannel.
		 * @param channel The ID of the channel.
		 * @param text The text.
		 * @return False if there is no bot that could do it.
		 */
		bool PluginCall(Write, const std::string& channel, const std::wstring& text);

		/**
		 * @brief Writes a text so that Discord shows it as it is. See Escape.
		 * @param text The text.
		 * @return The text for a message.
		 */
		std::wstring PluginCall(Escape, const std::wstring& text);
	};

	/** @brief A request to Discord that has not been answered yet. */
	struct PendingRequest
	{
		std::future<Answer> answer;
		std::function<void(const Answer&)> handler;
	};

	/** @brief The permanent connection to Discord. */
	struct Connection
	{
		std::unique_ptr<WebSocket> socket;
		bool isAskingForAddress = false; // before there is a socket

		mstime heartbeatInterval = 0; // or 0 until Discord has said hello
		mstime nextHeartbeat = 0;
		bool isHeartbeatAnswered = true;

		mstime readyTime = 0; // since when the bot is online, or 0
		std::wstring shownStatus;
		mstime nextStatusTime = 0;
	};

	/** @brief What is needed to go on after the connection was interrupted, without missing anything. */
	struct Session
	{
		std::string id;
		std::string address;
		std::optional<int64> lastEvent;
	};

	/** @brief What waits to be written into a channel. */
	struct Outbox
	{
		std::deque<std::wstring> lines;
		std::wstring message; // is sent now, and again if it does not work
		bool isSending = false;
		bool isRefused = false; // an admin has read about it
		mstime nextTime = 0;    // Discord decides how fast the bot may write
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		Config config;
		std::unique_ptr<DiscordCommunicator> communicator;

		Connection connection;
		Session session;
		std::vector<PendingRequest> requests;
		std::map<std::string, Outbox> outboxes; // by the ID of the channel

		std::string applicationId; // Discord's name for the bot
		bool hasCommands = false;

		mstime nextAttempt = 0;
		uint failures = 0;      // since the last time that the bot was online for a while
		bool isRefused = false; // until an admin changes the settings, because it would not work again
	};
	extern const std::unique_ptr<Global> global;

	// Gateway.cpp

	/** @brief Goes on with the connection to Discord: opens it, reads what Discord sends, and keeps it open. */
	void UpdateGateway();

	/** @brief Takes the bot offline, and forgets everything about the connection. */
	void Disconnect();

	/**
	 * @brief Sends a request to Discord.
	 * @param method What Discord should do, for example "POST".
	 * @param path What it is about, for example "/gateway/bot".
	 * @param json What is sent, or null if there is only a question.
	 * @param handler What is done with the answer.
	 */
	void SendRequest(const std::string& method, const std::string& path, const nlohmann::json& json, const std::function<void(const Answer&)>& handler);

	// Players.cpp

	/**
	 * @brief Writes a text so that Discord shows it as it is. Names can have signs that would make it bold, or mention somebody.
	 * @param text The text.
	 * @return The text for a message.
	 */
	std::wstring Escape(const std::wstring& text);

	/**
	 * @brief Finds out what is shown below the name of the bot.
	 * @return The text.
	 */
	std::wstring GetStatus();

	/** @brief Tells Discord which commands the bot has. */
	void RegisterCommands();

	/**
	 * @brief Answers somebody who has typed a command of the bot.
	 * @param command What Discord tells about it.
	 */
	void AnswerCommand(const nlohmann::json& command);

	// Messages.cpp

	/**
	 * @brief Writes something into a channel. If there is more than Discord allows at once, the rest follows later.
	 * @param channel The ID of the channel, which is a long number.
	 * @param text The text. Signs like * have a meaning, see Escape.
	 * @return False if there is no bot that could do it.
	 */
	bool WriteToChannel(const std::string& channel, const std::wstring& text);

	/**
	 * @brief Checks whether a text can be the ID of a channel. It would become a part of an address, so it must not have anything else in it.
	 * @param channel The text.
	 * @return True if it only has digits.
	 */
	bool IsChannelId(const std::string& channel);

	/** @brief Sends what waits to be written into the channels. */
	void UpdateMessages();

	// Chat.cpp

	/**
	 * @brief Called when a chat message has been sent. If everybody in the game can read it, so can Discord.
	 * @param client The player who has written it, or 0 if it comes from an admin.
	 * @param size The number of bytes.
	 * @param rdl The message.
	 * @param to Who gets it.
	 * @param unknown Not used.
	 */
	void AfterSubmitChat(const ClientId& client, const ulong& size, void const* const& rdl, const ClientId& to, const int& unknown);

	/**
	 * @brief Shows a message from Discord to the players, if it is in the channel for the chat.
	 * @param message What Discord tells about it.
	 */
	void ReadChat(const nlohmann::json& message);
} // namespace Plugins::Discord
