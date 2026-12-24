#pragma once

#include <FLHook.hpp>

namespace Plugins::Chat
{
	constexpr int NumberOfSlots = 10;

	/** @brief What the plugin knows about a player. */
	class ClientInfo
	{
	  public:
		ClientInfo() = default;

		// The messages of the player for /0 to /9
		std::array<std::wstring, NumberOfSlots> slots;

		// Who has written to the player last, for /r
		uint lastPmClientId = UINT_MAX;

		// For #t in a message
		uint targetClientId = UINT_MAX;

		bool showChatTime = false;

		int swearWordWarnings = 0;
	};

	/** @brief What happens to players who write one of these words. */
	struct Swearing final : Reflectable
	{
		std::vector<std::wstring> words = {L"exampleswearword"};
		uint banDuration = 10;
		std::wstring message = L"%player has been kicked for swearing";
		float messageRange = 5000.0f;
	};

	/** @brief The settings of the plugin. */
	struct Config : Reflectable
	{
		std::string File() override { return "config/chat.json"; }

		std::vector<MessageLine> greeting = {{L"Welcome to the server!", MessageColor::Orchid, MessageFormat::Big},
		    {L"Type /help to see the commands that you can use.", MessageColor::LimeGreen}};
		std::vector<MessageLine> tips = {{L"Tip: type /pm and a name to write to someone, even if they are offline.", MessageColor::LimeGreen},
		    {L"Tip: type /time to see the time of the server.", MessageColor::LimeGreen}};
		uint tipInterval = 600;
		std::vector<MessageLine> announcement;
		uint announcementInterval = 3600;

		Swearing swearing;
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
	 * @param msg The message.
	 */
	void UserCmd_SetMsg(ClientId client, std::optional<uint> slot, const std::optional<Text>& msg);

	/**
	 * @brief The command /s<0-9>: sends a saved message to the system.
	 * @param client The player.
	 * @param slot The number of the message.
	 */
	void UserCmd_SMsg(ClientId client, uint slot);

	/**
	 * @brief The command /l<0-9>: sends a saved message to the players nearby.
	 * @param client The player.
	 * @param slot The number of the message.
	 */
	void UserCmd_LMsg(ClientId client, uint slot);

	/**
	 * @brief The command /<0-9>: sends a saved message to the system or to the players nearby, the same as when a player types something.
	 * @param client The player.
	 * @param slot The number of the message.
	 */
	void UserCmd_Msg(ClientId client, uint slot);

	/**
	 * @brief The command /r<0-9>: sends a saved message to whoever has sent the last private message.
	 * @param client The player.
	 * @param slot The number of the message.
	 */
	void UserCmd_RMsg(ClientId client, uint slot);

	/**
	 * @brief The command /g<0-9>: sends a saved message to the group.
	 * @param client The player.
	 * @param slot The number of the message.
	 */
	void UserCmd_GMsg(ClientId client, uint slot);

	/**
	 * @brief The command /t<0-9>: sends a saved message to the last target.
	 * @param client The player.
	 * @param slot The number of the message.
	 */
	void UserCmd_TMsg(ClientId client, uint slot);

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
	 * @param msg The message.
	 */
	void UserCmd_ReplyToLastPMSender(ClientId client, const std::optional<Text>& msg);

	/**
	 * @brief The command /target: sends a private message to the player who is targeted.
	 * @param client The player.
	 * @param msg The message.
	 */
	void UserCmd_SendToLastTarget(ClientId client, const Text& msg);

	/**
	 * @brief The command /privatemsg: if the player is offline, they get the message as mail.
	 * @param client The player.
	 * @param targetCharname The name of the player who receives it.
	 * @param msg The message.
	 */
	void UserCmd_PrivateMsg(ClientId client, const CharacterName& targetCharname, const Text& msg);

	/**
	 * @brief The command /factionmsg: sends a message to all players with a tag in their name.
	 * @param client The player.
	 * @param charnamePrefix The tag.
	 * @param msg The message.
	 */
	void UserCmd_FactionMsg(ClientId client, const std::wstring& charnamePrefix, const Text& msg);

	// Swearing.cpp

	/**
	 * @brief Warns players who swear, and bans them the third time.
	 * @param client The player.
	 * @param message The message in small letters.
	 * @return True if the message must not be sent.
	 */
	bool CheckSwearing(ClientId client, const std::wstring& message);
} // namespace Plugins::Chat
