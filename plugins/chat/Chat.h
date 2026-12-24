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

		//! True if the login banner has been displayed.
		bool greetingShown = true;

		//! Swear word warn level
		int swearWordWarnings = 0;
	};

	//! Config data for this plugin
	struct Config : Reflectable
	{
		//! The json file we load out of
		std::string File() override { return "config/chat.json"; }
		std::vector<std::wstring> greetingBannerLines;
		std::vector<std::wstring> specialBannerLines;
		std::vector<std::wstring> standardBannerLines;
		int specialBannerTimeout = 5;
		int standardBannerTimeout = 60;
		bool suppressMistypedCommands = true;
		bool enableSetMessage = false;
		bool enableMe = true;
		bool enableDo = true;
		std::wstring disconnectSwearingInSpaceMsg = L"%player has been kicked for swearing";
		uint swearingTempBanDuration = 10;
		float disconnectSwearingInSpaceRange = 5000.0f;
		std::vector<std::wstring> swearWords;
	};

	//! Global data for this plugin
	struct Global final
	{
		ReturnCode returncode = ReturnCode::Default;
		std::unique_ptr<Config> config = nullptr;

		//! Cache of preset messages for the online players (by client Id)
		std::map<uint, ClientInfo> info;

		//! This parameter is sent when we send a chat time line so that we don't print a time chat line recursively.
		bool sendingTime = false;
	};

//! A random macro to make things easier
#define HAS_FLAG(a, b) ((a).wscFlags.find(b) != -1)
} // namespace Plugins::Chat
