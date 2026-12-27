#include "DynamicMissions.h"

namespace Plugins::DynamicMissions
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Hooks in content.dll
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Writes what the mission does to the console, and to the player.
	 * @param text The text.
	 */
	void ShowTrigger(const std::string& text)
	{
		Console::ConInfo(text);
		PrintUserCmdText(global->client, stows(text));
	}

	DWORD activateTriggerRest;

	/** @brief The start of the function in content.dll that activates a trigger, which the hook has overwritten. It goes on with the rest of it. */
	__declspec(naked) void ActivateTriggerOriginal()
	{
		__asm
		{
			push ebx
			push esi
			mov esi, [esp + 0x0C]
			push edi
			jmp dword ptr [activateTriggerRest]
		}
	}

	/**
	 * @brief Runs whenever a trigger of any mission is activated. The second argument is only there because the game passes the first one in a register.
	 * @param mission The mission.
	 * @param trigger The hash of its name.
	 */
	void __fastcall ActivateTrigger(const Mission* mission, void* unused, const uint* trigger)
	{
		if (global->config.showTriggers && mission->controllerId == global->controllerId)
		{
			const auto name = global->triggerNames.find(*trigger);
			ShowTrigger(std::format("Mission trigger {}", name == global->triggerNames.end() ? std::to_string(*trigger) : name->second));
		}

		reinterpret_cast<decltype(&ActivateTrigger)>(ActivateTriggerOriginal)(mission, unused, trigger);
	}

	/**
	 * @brief Runs for the action Act_DebugMsg of a trigger. The game does nothing for it.
	 * @param action The action with its text.
	 * @return Always true, which lets the mission go on.
	 */
	bool __fastcall DebugMessage(const DebugMessageAction* action)
	{
		if (global->config.showTriggers && action->mission->controllerId == global->controllerId)
			ShowTrigger(std::format("Mission message: {}", action->text));

		return true;
	}

	/**
	 * @brief Finds the ship of the player for whom a mission runs.
	 * @param controllerId The mission.
	 * @return The ship, or 0.
	 */
	uint GetPlayerShip(uint controllerId)
	{
		return controllerId == global->controllerId ? Hk::Player::GetShip(global->client).value_or(0) : 0;
	}

	/**
	 * @brief "Player" in the file of a mission is the ship of the player who took the mission. As long as nobody did, the game only finds the player in single
	 * player. This replaces that check, and goes on at the end of the function. The value at esp + 0x18 is the ID of the controller of the mission.
	 */
	// clang-format off
	__declspec(naked) void FindPlayer()
	{
		__asm
		{
			mov eax, [esp + 0x18]
			push eax
			call GetPlayerShip
			pop ecx
			pop esi
			pop ebp
			pop ebx
			pop ecx
			ret 8
		}
	}
	// clang-format on

	/**
	 * @brief Runs instead of pub::Controller::Destroy when content.dll removes a mission, for example because the player has failed it.
	 * @param controllerId The mission.
	 */
	void DestroyController(uint controllerId)
	{
		if (controllerId == global->controllerId)
		{
			Console::ConInfo(std::format("{} of {} has ended", magic_enum::enum_name(global->mission), wstos(global->characterName)));
			global->controllerId = 0;
		}

		pub::Controller::Destroy(controllerId);
	}

	/** @brief Changes content.dll. This happens when the first mission is started, so a server that does not use this plugin is not affected by it. */
	void InstallHooks()
	{
		if (global->patches)
			return;

		auto& patches = global->patches.emplace();
		activateTriggerRest = reinterpret_cast<DWORD>(CONTENT_ADDR(0x182C7));
		patches.Jump(CONTENT_ADDR(0x182C0), ActivateTrigger);
		patches.Jump(CONTENT_ADDR(0xD3B05), FindPlayer);
		patches.ReplacePointer(CONTENT_ADDR(0x115BC4), DebugMessage);
		patches.ReplacePointer(CONTENT_ADDR(0x113610), DestroyController);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Missions
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	void MissionListener::OnMissionEvent(MissionEvent event, [[maybe_unused]] int mission, uint controllerId)
	{
		if (event == MissionEvent::Completed)
			DestroyController(controllerId);
	}

	/** @brief Reads the names of the triggers from the file of the mission, because the game only knows their hashes. */
	void LoadTriggerNames()
	{
		global->triggerNames.clear();

		const auto folder = "m" + std::string(magic_enum::enum_name(global->mission)).substr(sizeof("Mission_") - 1);
		INI_Reader ini;
		if (!ini.open(std::format(R"(..\DATA\MISSIONS\{0}\{0}.ini)", folder).c_str(), false))
			return;

		while (ini.read_header())
		{
			if (!ini.is_header("Trigger"))
				continue;

			while (ini.read_value())
			{
				if (ini.is_value("nickname"))
					global->triggerNames[CreateID(ini.get_value_string())] = ini.get_value_string();
			}
		}
		ini.close();
	}

	/**
	 * @brief Ends the mission when its player leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		if (global->controllerId && client == global->client)
			DestroyController(global->controllerId);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Admin commands
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief The admin command "startmission": starts a mission in the same way as the single player story does.
	 * @param cmds Who has typed the command.
	 * @param player The character who gets the mission.
	 * @param mission The mission.
	 */
	void AdminCmdStartMission(CCmds* cmds, const CharacterName& player, StoryMission mission)
	{
		if (global->controllerId)
		{
			cmds->Fail(
			    std::format("{} is running for {}. End it with endmission first.", magic_enum::enum_name(global->mission), wstos(global->characterName)));
			return;
		}

		const auto client = Hk::Client::GetClientIdFromCharName(player);
		if (client.has_error() || Hk::Client::IsInCharSelectMenu(client.value()))
		{
			cmds->PrintError(Error::PlayerNotLoggedIn);
			return;
		}

		InstallHooks();

		global->client = client.value();
		global->characterName = player;
		global->mission = mission;
		if (global->config.showTriggers)
			LoadTriggerNames();

		static MissionListener listener;
		const StoryParams params {{CONTENT_ADDR(0x114328), global->client}, &listener};
		global->controllerId =
		    pub::Controller::Create("Content.dll", std::string(magic_enum::enum_name(mission)).c_str(), &params, static_cast<pub::Controller::PRIORITY>(1));
		if (!global->controllerId)
		{
			cmds->Fail("The mission could not be created.");
			return;
		}

		// This activates the first triggers of the mission.
		pub::Controller::_SendMessage(global->controllerId, 0x1000, nullptr);
		cmds->Print("OK", std::format("Started {} for {}.", magic_enum::enum_name(mission), wstos(player)));
	}

	/**
	 * @brief The admin command "endmission": ends the mission that is running.
	 * @param cmds Who has typed the command.
	 */
	void AdminCmdEndMission(CCmds* cmds)
	{
		if (!global->controllerId)
		{
			cmds->Fail("No mission is running.");
			return;
		}

		const auto ended = std::format("Ended {} for {}.", magic_enum::enum_name(global->mission), wstos(global->characterName));
		DestroyController(global->controllerId);
		cmds->Print("OK", ended);
	}

	const std::vector adminCommands = {
	    AdminCommand(
	        RIGHT_SUPERADMIN, L"startmission", L"<charname> <mission>", AdminCmdStartMission, L"Starts a mission of the story for a player and their group."),
	    AdminCommand(RIGHT_SUPERADMIN, L"endmission", L"", AdminCmdEndMission, L"Ends the mission that is running."),
	};

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
	}
} // namespace Plugins::DynamicMissions

using namespace Plugins::DynamicMissions;

REFL_AUTO(type(Config), field(showTriggers, AttrHelp("Shows in the console and to the player which triggers of the mission are activated.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Dynamic Missions");
	pi->shortName("dynamic_missions");
	pi->description("Admins can start a mission of the single player story for a player.");
	pi->settings<Config>();
	pi->adminCommands(&adminCommands);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
}
