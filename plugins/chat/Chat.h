#pragma once

#include <FLHook.hpp>

namespace Plugins::Chat
{
	//! Number of auto message slots
	constexpr int NumberOfSlots = 10;

	//! A struct to represent each client
	class ClientInfo
	{
	  public:
		ClientInfo() = default;

		//! Slots that contain prewritten messages
		std::array<std::wstring, NumberOfSlots> slots;

		//! Client Id of last PM.
		uint lastPmClientId = UINT_MAX;

		//! Client Id of selected target
		uint targetClientId = UINT_MAX;

		//! Current chat time settings
		bool showChatTime = false;

		//! Swear word warn level
		int swearWordWarnings = 0;
	};

	//! What happens to players who write one of these words
	struct Swearing final : Reflectable
	{
		std::vector<std::wstring> words = {L"exampleswearword"};
		uint banDuration = 10;
		std::wstring message = L"%player has been kicked for swearing";
		float messageRange = 5000.0f;
	};

	//! Config data for this plugin
	struct Config : Reflectable
	{
		//! The json file we load out of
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

	//! Global data for this plugin
	struct Global final
	{
		ReturnCode returncode = ReturnCode::Default;
		std::unique_ptr<Config> config = nullptr;

		//! Cache of saved messages for the online players (by client Id)
		std::map<uint, ClientInfo> info;

		//! This parameter is sent when we send a chat time line so that we don't print a time chat line recursively.
		bool sendingTime = false;
	};
	extern const std::unique_ptr<Global> global;

	// SavedMessages.cpp
	void LoadMsgs(ClientId client);
	void UserCmd_SetMsg(ClientId client, std::optional<uint> slot, const std::optional<Text>& msg);
	void UserCmd_SMsg(ClientId client, uint slot);
	void UserCmd_LMsg(ClientId client, uint slot);
	void UserCmd_Msg(ClientId client, uint slot);
	void UserCmd_RMsg(ClientId client, uint slot);
	void UserCmd_GMsg(ClientId client, uint slot);
	void UserCmd_TMsg(ClientId client, uint slot);

	// PrivateMessages.cpp
	void ForgetPlayer(ClientId client);
	void SetTarget(const ClientId& client, struct XSetTarget const& target);
	void UserCmd_ReplyToLastPMSender(ClientId client, const std::optional<Text>& msg);
	void UserCmd_SendToLastTarget(ClientId client, const Text& msg);
	void UserCmd_PrivateMsg(ClientId client, const CharacterName& targetCharname, const Text& msg);
	void UserCmd_FactionMsg(ClientId client, const std::wstring& charnamePrefix, const Text& msg);

	// Swearing.cpp
	bool CheckSwearing(ClientId client, const std::wstring& message);
} // namespace Plugins::Chat
