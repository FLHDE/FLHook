/**
 * @date January, 2014
 * @author w0dk4
 * @defgroup DynamicMissions Dynamic Missions
 * @brief
 * The Dynamic Missions plugin allows admins to start a mission of the single player story for a player on the server.
 *
 * Only one mission can run at a time, because the ships of a mission are found by names that are the same each time it runs. It ends when the player
 * completes or fails it, leaves the server or changes the character.
 *
 * @paragraph cmds Player Commands
 * None
 *
 * @paragraph adminCmds Admin Commands
 * All commands are prefixed with '.' unless explicitly specified.
 * - startmission <charname> <mission> - Starts this mission of the story for the player, e.g. "startmission Bob mission_01a".
 * - endmission - Ends the mission that is running.
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *     "showTriggers": false
 * }
 * @endcode
 * With showTriggers, the console and the player see each trigger of the mission that is activated, and the messages of Act_DebugMsg.
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * Solar Control. Without it, players do not see the equipment of the stations that a mission creates.
 */

#include "DynamicMissions.h"

namespace Plugins::DynamicMissions
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Hooks in content.dll
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	void ShowTrigger(const std::string& text)
	{
		Console::ConInfo(text);
		PrintUserCmdText(global->client, stows(text));
	}

	DWORD activateTriggerRest;

	/** @ingroup DynamicMissions
	 * @brief The start of the function in content.dll that activates a trigger, which the hook has overwritten. It goes on with the rest of the function.
	 */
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

	/** @ingroup DynamicMissions
	 * @brief Runs whenever a trigger of any mission is activated. The second argument is only there because the game passes the third one on the stack.
	 */
	void __fastcall ActivateTrigger(const Mission* mission, void* unused, const uint* trigger)
	{
		if (global->config->showTriggers && mission->controllerId == global->controllerId)
		{
			const auto name = global->triggerNames.find(*trigger);
			ShowTrigger(std::format("Mission trigger {}", name == global->triggerNames.end() ? std::to_string(*trigger) : name->second));
		}

		reinterpret_cast<decltype(&ActivateTrigger)>(ActivateTriggerOriginal)(mission, unused, trigger);
	}

	/** @ingroup DynamicMissions
	 * @brief Runs for the action Act_DebugMsg of a trigger. The game does nothing for it.
	 */
	bool __fastcall DebugMessage(const DebugMessageAction* action)
	{
		if (global->config->showTriggers && action->mission->controllerId == global->controllerId)
			ShowTrigger(std::format("Mission message: {}", action->text));

		return true;
	}

	/** @ingroup DynamicMissions
	 * @brief Returns the ship of the player for whom this mission runs, or 0.
	 */
	uint GetPlayerShip(uint controllerId)
	{
		return controllerId == global->controllerId ? Hk::Player::GetShip(global->client).value_or(0) : 0;
	}

	/** @ingroup DynamicMissions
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

	/** @ingroup DynamicMissions
	 * @brief Runs instead of pub::Controller::Destroy when content.dll removes a mission, e.g. because the player has failed it.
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

	void WriteJump(DWORD address, const void* target)
	{
		WriteProcMem(CONTENT_ADDR(address), "\xE9", 1);
		PatchCallAddr(hModContent, address, target);
	}

	/** @ingroup DynamicMissions
	 * @brief Changes content.dll. This happens when the first mission is started, so a server that does not use this plugin is not affected by it.
	 */
	void InstallHooks()
	{
		static bool installed = false;
		if (std::exchange(installed, true))
			return;

		activateTriggerRest = reinterpret_cast<DWORD>(CONTENT_ADDR(0x182C7));
		WriteJump(0x182C0, ActivateTrigger);
		WriteJump(0xD3B05, FindPlayer);

		const void* debugMessage = DebugMessage;
		WriteProcMem(CONTENT_ADDR(0x115BC4), &debugMessage, sizeof(debugMessage));

		const void* destroyController = DestroyController;
		WriteProcMem(CONTENT_ADDR(0x113610), &destroyController, sizeof(destroyController));
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Missions
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	void MissionListener::OnMissionEvent(MissionEvent event, [[maybe_unused]] int mission, uint controllerId)
	{
		if (event == MissionEvent::Completed)
			DestroyController(controllerId);
	}

	/** @ingroup DynamicMissions
	 * @brief The game only knows the hashes of the names of triggers, so this reads the names from the file of the mission.
	 */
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

	void ClearClientInfo(ClientId& client)
	{
		if (global->controllerId && client == global->client)
			DestroyController(global->controllerId);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Admin commands
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @ingroup DynamicMissions
	 * @brief Starts a mission in the same way as the single player story does.
	 */
	void AdminCmdStartMission(CCmds* cmds, const CharacterName& player, StoryMission mission)
	{
		if (global->controllerId)
		{
			cmds->Print(
			    std::format("ERR {} is running for {}. End it with endmission first", magic_enum::enum_name(global->mission), wstos(global->characterName)));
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
		if (global->config->showTriggers)
			LoadTriggerNames();

		static MissionListener listener;
		const StoryParams params {{CONTENT_ADDR(0x114328), global->client}, &listener};
		global->controllerId =
		    pub::Controller::Create("Content.dll", std::string(magic_enum::enum_name(mission)).c_str(), &params, static_cast<pub::Controller::PRIORITY>(1));
		if (!global->controllerId)
		{
			cmds->Print("ERR The mission could not be created");
			return;
		}

		// This activates the first triggers of the mission.
		pub::Controller::_SendMessage(global->controllerId, 0x1000, nullptr);
		cmds->Print("OK");
	}

	void AdminCmdEndMission(CCmds* cmds)
	{
		if (!global->controllerId)
		{
			cmds->Print("ERR No mission is running");
			return;
		}

		DestroyController(global->controllerId);
		cmds->Print("OK");
	}

	const std::vector adminCommands = {
	    AdminCommand(
	        RIGHT_SUPERADMIN, L"startmission", L"<charname> <mission>", AdminCmdStartMission, L"Starts a mission of the story for a player and their group."),
	    AdminCommand(RIGHT_SUPERADMIN, L"endmission", L"", AdminCmdEndMission, L"Ends the mission that is running."),
	};

	void LoadSettings()
	{
		global->config = std::make_unique<Config>(Serializer::JsonToObject<Config>());
	}
} // namespace Plugins::DynamicMissions

using namespace Plugins::DynamicMissions;

REFL_AUTO(type(Config), field(showTriggers, AttrHelp("Shows in the console and to the player which triggers of the mission are activated.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Dynamic Missions");
	pi->shortName("dynamic_missions");
	pi->mayUnload(false);
	pi->settings<Config>();
	pi->adminCommands(&adminCommands);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
}
