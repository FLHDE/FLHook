#pragma once

#include <FLHook.hpp>

namespace Plugins::Chat
{
	constexpr int NUMBER_OF_SLOTS = 10;

	/** @brief What the plugin knows about a player. */
	class ClientInfo
	{
	  public:
		ClientInfo() = default;

		// The messages of the player for /0 to /9
		std::array<std::wstring, NUMBER_OF_SLOTS> slots;

		// Who has written to the player last, for /r
		uint lastSenderId = UINT_MAX;

		// For #t in a message
		uint targetClientId = UINT_MAX;

		bool showChatTime = false;

		int swearWordWarnings = 0;
	};

	/** @brief What happens to players who write one of these words. */
	struct Swearing final : Reflectable
	{
		std::vector<std::wstring> words = {L"exampleswearword"};
		SETTING(words, "Messages with one of these words are not sent, except in groups. Small and large letters don't matter.");

		uint banDuration = 10;
		SETTING(banDuration, "How long players are banned the third time, in minutes.");

		std::wstring message = L"%player has been kicked for swearing";
		SETTING(message, "What players nearby are told about it. %player is replaced with the name, and %time with the time.");

		float messageRange = 5000.0f;
		SETTING(messageRange, "How far away this message is seen, in metres. 0 switches it off.");
	};

	/** @brief The settings of the plugin. */
	struct Config : Reflectable
	{
		std::string File() override { return "config/chat.json"; }

		std::vector<MessageLine> greeting = {{L"Welcome to the server!", MessageColor::Orchid, MessageFormat::Big},
		    {L"Type /help to see the commands that you can use.", MessageColor::LimeGreen}};
		SETTING(greeting, "What players see when they log in.");

		std::vector<MessageLine> tips = {{L"Tip: type /pm and a name to write to someone, even if they are offline.", MessageColor::LimeGreen},
		    {L"Tip: type /time to see the time of the server.", MessageColor::LimeGreen}};
		SETTING(tips, "One of these is shown to everyone from time to time, one after the other.");

		uint tipInterval = 600;
		SETTING(tipInterval, "After how many seconds the next tip is shown. 0 switches it off.");

		std::vector<MessageLine> announcement;
		SETTING(announcement, "All of these lines are shown to everyone from time to time, for example for an event or for the rules.");

		uint announcementInterval = 3600;
		SETTING(announcementInterval, "After how many seconds the announcement is shown again. 0 switches it off.");

		Swearing swearing;
		SETTING(swearing, "What happens to players who swear.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		Config config;

		std::map<uint, ClientInfo> info;

		// The time is a message too, which must not get a time of its own
		bool sendingTime = false;
	};
	extern const std::unique_ptr<Global> global;

	// SavedMessages.cpp

	/**
	 * @brief Reads the saved messages of a player from the character file.
	 * @param client The player.
	 */
	void LoadMsgs(ClientId client);

	/**
	 * @brief The command /setmsg: saves a message, or lists the saved ones.
	 * @param client The player.
	 * @param slot The number of the message.
	 * @param message The message.
	 */
	void UserCmdSetMsg(ClientId client, std::optional<uint> slot, const std::optional<Text>& message);

	/**
	 * @brief The command /s<0-9>: sends a saved message to the system.
	 * @param client The player.
	 * @param slot The number of the message.
	 */
	void UserCmdSMsg(ClientId client, uint slot);

	/**
	 * @brief The command /l<0-9>: sends a saved message to the players nearby.
	 * @param client The player.
	 * @param slot The number of the message.
	 */
	void UserCmdLMsg(ClientId client, uint slot);

	/**
	 * @brief The command /u<0-9>: sends a saved message to everyone on the server.
	 * @param client The player.
	 * @param slot The number of the message.
	 */
	void UserCmdUMsg(ClientId client, uint slot);

	/**
	 * @brief The command /<0-9>: sends a saved message to those who also read it when the player types something.
	 * @param client The player.
	 * @param slot The number of the message.
	 */
	void UserCmdMsg(ClientId client, uint slot);

	/**
	 * @brief The command /r<0-9>: sends a saved message to whoever has sent the last private message.
	 * @param client The player.
	 * @param slot The number of the message.
	 */
	void UserCmdRMsg(ClientId client, uint slot);

	/**
	 * @brief The command /g<0-9>: sends a saved message to the group.
	 * @param client The player.
	 * @param slot The number of the message.
	 */
	void UserCmdGMsg(ClientId client, uint slot);

	/**
	 * @brief The command /t<0-9>: sends a saved message to the last target.
	 * @param client The player.
	 * @param slot The number of the message.
	 */
	void UserCmdTMsg(ClientId client, uint slot);

	// PrivateMessages.cpp

	/**
	 * @brief Makes sure that /reply and /target don't reach a player who has left, or whoever gets the same client ID after that.
	 * @param client The player.
	 */
	void ForgetPlayer(ClientId client);

	/**
	 * @brief Remembers which player was targeted last.
	 * @param client The player.
	 * @param target The target.
	 */
	void SetTarget(const ClientId& client, struct XSetTarget const& target);

	/**
	 * @brief The command /reply: without a message it tells who has sent the last private message.
	 * @param client The player.
	 * @param message The message.
	 */
	void UserCmdReplyToLastPMSender(ClientId client, const std::optional<Text>& message);

	/**
	 * @brief The command /target: sends a private message to the player who is targeted.
	 * @param client The player.
	 * @param message The message.
	 */
	void UserCmdSendToLastTarget(ClientId client, const Text& message);

	/**
	 * @brief The command /privatemsg: if the player is offline, they get the message as mail.
	 * @param client The player.
	 * @param targetCharacterName The name of the player who receives it.
	 * @param message The message.
	 */
	void UserCmdPrivateMsg(ClientId client, const CharacterName& targetCharacterName, const Text& message);

	/**
	 * @brief The command /factionmsg: sends a message to all players with a tag in their name.
	 * @param client The player.
	 * @param namePrefix The tag.
	 * @param message The message.
	 */
	void UserCmdFactionMsg(ClientId client, const std::wstring& namePrefix, const Text& message);

	// Swearing.cpp

	/**
	 * @brief Warns players who swear, and bans them the third time.
	 * @param client The player.
	 * @param message The message in small letters.
	 * @return True if the message must not be sent.
	 */
	bool CheckSwearing(ClientId client, const std::wstring& message);
} // namespace Plugins::Chat
