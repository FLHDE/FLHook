#include "SolarControl.h"

#include <ranges>

namespace Plugins::SolarControl
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief The admin command "solarcreate": creates solars at the ship of the admin.
	 * @param commands Who has typed the command.
	 * @param amount How many.
	 * @param solarType The name of the solar in the settings.
	 */
	void AdminCommandSolarCreate(CCmds* commands, uint amount, const std::wstring& solarType)
	{
		if (amount == 0)
		{
			amount = 1;
		}

		if (!global->config.solars.contains(solarType))
		{
			commands->Fail(std::format("There is no solar {} in the settings.", wstos(solarType)));
			return;
		}

		const auto ship = Hk::Player::GetShip(commands->GetAdminName());
		if (commands->HasFailed(ship))
			return;

		const uint system = Hk::Player::GetSystem(commands->GetAdminName()).value();

		Vector pos {};
		Matrix rot {};
		pub::SpaceObj::GetLocation(ship.value(), pos, rot);

		for (uint i = 0; i < amount; i++)
		{
			CreateUserDefinedSolar(solarType, pos, rot, system, true, false);
		}
		commands->Print(std::format("Created {} x {}.", amount, wstos(solarType)));
	}

	/**
	 * @brief The admin command "solarformationcreate": creates a formation of solars at the ship of the admin.
	 * @param commands Who has typed the command.
	 * @param formationName The name of the formation in the settings.
	 */
	void AdminCommandSolarFormationCreate(CCmds* commands, const std::wstring& formationName)
	{
		if (!global->config.formations.contains(formationName))
		{
			commands->Fail(std::format("There is no formation {} in the settings.", wstos(formationName)));
			return;
		}

		const auto ship = Hk::Player::GetShip(commands->GetAdminName());
		if (commands->HasFailed(ship))
			return;

		const uint system = Hk::Player::GetSystem(commands->GetAdminName()).value();

		Vector pos {};
		Matrix rot {};
		pub::SpaceObj::GetLocation(ship.value(), pos, rot);

		CreateUserDefinedSolarFormation(formationName, pos, system);
		commands->Print(std::format("Created the formation {}.", wstos(formationName)));
	}

	/**
	 * @brief The admin command "solardestroy": destroys all solars that this plugin has created.
	 * @param commands Who has typed the command.
	 */
	void AdminCommandSolarKill(CCmds* commands)
	{
		for (auto const& [id, name] : global->spawnedSolars)
		{
			pub::SpaceObj::SetRelativeHealth(id, 0.0f);
		}

		const auto count = global->spawnedSolars.size();
		global->spawnedSolars.clear();
		commands->Print("OK", count ? std::format("Destroyed {} solar{}.", count, count == 1 ? "" : "s") : "There are no solars to destroy.");
	}

	const std::vector adminCommands = {
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"solarcreate", L"<count> <solar name>", AdminCommandSolarCreate, L"Creates solars next to you.")),
	    OnlyInGame(AdminCommand(
	        RIGHT_SUPERADMIN, L"solarformationcreate", L"<formation name>", AdminCommandSolarFormationCreate, L"Creates a formation of solars next to you.")),
	    CannotBeUndone(AdminCommand(RIGHT_SUPERADMIN, L"solardestroy", L"", AdminCommandSolarKill, L"Destroys all solars that were created.")),
	};

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();

		global->baseRedirects.clear();
		for (const auto& [from, to] : global->config.baseRedirects)
			global->baseRedirects[CreateID(from.c_str())] = CreateID(to.c_str());
	}

	/** @brief Called when the server has started. Only then there are solars to create, but not if the plugin is loaded later. */
	void Startup([[maybe_unused]] const SStartupInfo& info)
	{
		global->isFirstLogin = true;
	}

	/**
	 * @brief Creates the solars that are there from the start. The server and its content.dll are only ready for that when the first player logs in.
	 * @param loginInfo The account and the password of the player.
	 * @param client The player.
	 */
	void Login([[maybe_unused]] struct SLoginInfo const& loginInfo, [[maybe_unused]] const uint& client)
	{
		HookMissionSolarCreation();

		// Cleared before anything is spawned. If spawning one solar throws, the next login must not spawn the ones before it a second time
		if (!std::exchange(global->isFirstLogin, false))
			return;

		for (const auto& name : global->config.solars | std::views::keys)
			CheckSolar(name);

		for (const auto& solar : global->config.startupSolars)
		{
			if (Hk::Math::RandomFloat(0, 100) < solar.chance)
				CreateUserDefinedSolar(solar.solar, solar.position, EulerMatrix(solar.rotation), CreateID(solar.system.c_str()), false, false);
		}
	}

	const std::vector<Timer> timers = {{RelativeHealthTimer, 5}, {ClearDockingRequestsTimer, 5}};

	SolarCommunicator::SolarCommunicator(const std::string& plug) : PluginCommunicator(plug)
	{
		this->CreateSolar = CreateUserDefinedSolar;
		this->CreateSolarFormation = CreateUserDefinedSolarFormation;
	}
} // namespace Plugins::SolarControl

using namespace Plugins::SolarControl;

DefaultDllMainSettings(LoadSettings);

REFL_AUTO(type(Solar), field(archetype, AttrPick(GameList::SolarArchetypes), AttrHelp("What it looks like.")),
    field(loadout, AttrPick(GameList::Loadouts), AttrHelp("What is mounted on it, for example lights and weapons. This can be empty.")),
    field(faction, AttrPick(GameList::Factions), AttrHelp("Who it belongs to. This can be empty.")),
    field(nameId, AttrPick(GameList::Texts), AttrHelp("Its name. The button searches in all texts of the game.")),
    field(base, AttrPick(GameList::Bases), AttrHelp("The base that players get to if they dock at it. This can be empty.")),
    field(pilot, AttrPick(GameList::Pilots), AttrHelp("How well it fights, if it has weapons. This can be empty.")));
REFL_AUTO(type(StartupSolar), field(solar, AttrPickFrom("solars"), AttrHelp("One of the solars from the settings.")),
    field(system, AttrPick(GameList::Systems), AttrHelp("The system where it appears.")),
    field(position, AttrHelp("Where it appears in the system, in metres from the middle. y is the height.")),
    field(rotation, AttrHelp("How it is turned around x, y and z, in degrees.")),
    field(chance, AttrMin {0.0f}, AttrMax {100.0f}, AttrHelp("How likely it is to appear, in percent. With 0 it never does, and with 100 always.")));
REFL_AUTO(type(FormationPart), field(solar, AttrPickFrom("solars"), AttrHelp("One of the solars from the settings.")),
    field(position, AttrHelp("Where it is compared to the middle of the formation, in metres. y is the height.")),
    field(rotation, AttrHelp("How it is turned around x, y and z, in degrees.")));
REFL_AUTO(type(Config), field(solars, AttrColumns("Solar"), AttrHelp("The solars that admins can create with .solarcreate, and that other plugins use.")),
    field(startupSolars, AttrHelp("The solars that appear when the first player logs in after the start of the server.")),
    field(formations, AttrColumns("Formation", "Solars"), AttrHelp("Groups of solars that admins can create with .solarformationcreate.")),
    field(baseRedirects, AttrPick(GameList::Bases, GameList::Bases), AttrColumns("From", "To"),
        AttrHelp("Players who have docked at the first base get to the second one when they leave.")),
    field(airlockDockRange, AttrHelp("How close players must be to an airlock to dock at it, in metres.")));

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pluginInfo What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pluginInfo)
{
	pluginInfo->name(SolarCommunicator::pluginName);
	pluginInfo->shortName("solar_control");
	pluginInfo->description("Admins can create stations and other objects in space. It also lets players dock at Nomad airlocks, and adds the loadouts that "
	                        "stations from missions lack.");
	pluginInfo->settings<Config>();
	pluginInfo->returnCode(&global->returnCode);
	pluginInfo->timers(&timers);
	pluginInfo->adminCommands(&adminCommands);

	using enum HookStep;
	pluginInfo->emplaceHook(HookedCall::IServerImpl__Startup, &Startup, After);
	pluginInfo->emplaceHook(HookedCall::IServerImpl__Login, &Login);
	pluginInfo->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, After);
	pluginInfo->emplaceHook(HookedCall::IServerImpl__SetTarget, &SetTarget, After);
	pluginInfo->emplaceHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter);
	pluginInfo->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch, After);
	pluginInfo->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, After);

	global->communicator = new SolarCommunicator(SolarCommunicator::pluginName);
	PluginCommunicator::ExportPluginCommunicator(global->communicator);
}
