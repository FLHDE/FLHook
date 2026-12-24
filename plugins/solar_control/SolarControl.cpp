/**
 * @date August, 2023
 * @author Raikkonen
 * @defgroup SolarControl Solar Control
 * @brief
 * The Solar Control plugin allows Solar Objects to be spawned.
 * It also contains fixes for Nomad Airlocks not being dockable, and mission solars missing a loadout
 *
 * @paragraph cmds Player Commands
 * None
 *
 * @paragraph adminCmds Admin Commands
 * All commands are prefixed with '.' unless explicitly specified.
 * - solarcreate <number> <name> - Creates X amount of the specified Solars. The name for the Solar is configured in the json file.
 * - solarformationcreate <name> - Creates a specified premade formation of solars. The name for the formation is configured in the json file.
 * - solardestroy - Destroys all spawned solars.
 *
 * @paragraph ipc IPC Interfaces Exposed
 * SolarCommunicator: exposes CreateUserDefinedSolar method with parameters (const std::wstring& name, Vector position, const Matrix& rotation, SystemId
 * systemId, bool varyPosition, bool mission) and CreateUserDefinedSolarFormation method with parameters (SolarArchFormation& formation, const Vector& position,
 * uint system)
 */

#include "SolarControl.h"

#include <ranges>

namespace Plugins::SolarControl
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @ingroup SolarControl
	 * @brief Admin command to create a user defined solar
	 */
	void AdminCommandSolarCreate(CCmds* commands, uint amount, const std::wstring& solarType)
	{
		if (amount == 0)
		{
			amount = 1;
		}

		if (!global->config->solars.contains(solarType))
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
		commands->Ok();
	}

	void AdminCommandSolarFormationCreate(CCmds* commands, const std::wstring& formationName)
	{
		if (!global->config->formations.contains(formationName))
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
		commands->Ok();
	}

	/** @ingroup SolarControl
	 * @brief Admin command to delete all spawned solars
	 */
	void AdminCommandSolarKill(CCmds* commands)
	{
		for (auto const& [id, name] : global->spawnedSolars)
		{
			pub::SpaceObj::SetRelativeHealth(id, 0.0f);
		}

		global->spawnedSolars.clear();
		commands->Ok();
	}

	const std::vector adminCommands = {
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"solarcreate", L"<count> <solar name>", AdminCommandSolarCreate, L"Creates solars next to you.")),
	    OnlyInGame(AdminCommand(
	        RIGHT_SUPERADMIN, L"solarformationcreate", L"<formation name>", AdminCommandSolarFormationCreate, L"Creates a formation of solars next to you.")),
	    CannotBeUndone(AdminCommand(RIGHT_SUPERADMIN, L"solardestroy", L"", AdminCommandSolarKill, L"Destroys all solars that were created.")),
	};

	/** @ingroup SolarControl
	 * @brief Load settings hook
	 */
	void LoadSettings()
	{
		global->config = std::make_unique<Config>(Serializer::JsonToObject<Config>());

		global->baseRedirects.clear();
		for (const auto& [from, to] : global->config->baseRedirects)
			global->baseRedirects[CreateID(from.c_str())] = CreateID(to.c_str());
	}

	/** @ingroup SolarControl
	 * @brief We have to spawn and hook content.dll here since the Startup/LoadSettings hooks are too early
	 */
	void Login([[maybe_unused]] struct SLoginInfo const& loginInfo, [[maybe_unused]] const uint& client)
	{
		if (!global->firstRun)
			return;

		// Cleared before anything is spawned. If spawning one solar throws, the next login must not spawn the ones before it a second time
		global->firstRun = false;

		HookMissionSolarCreation();

		for (const auto& name : global->config->solars | std::views::keys)
			CheckSolar(name);

		for (const auto& solar : global->config->startupSolars)
		{
			if (Hk::Math::RandomFloat(0, 100) < solar.chance)
				CreateUserDefinedSolar(solar.solar, solar.position, EulerMatrix(solar.rotation), CreateID(solar.system.c_str()), false, false);
		}
	}

	// Timers
	const std::vector<Timer> timers = {{RelativeHealthTimer, 5}, {ClearDockingRequestsTimer, 5}};

	// IPC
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

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pluginInfo)
{
	pluginInfo->name(SolarCommunicator::pluginName);
	pluginInfo->shortName("solar_control");
	pluginInfo->mayUnload(true);
	pluginInfo->settings<Config>();
	pluginInfo->returnCode(&global->returnCode);
	pluginInfo->timers(&timers);
	pluginInfo->adminCommands(&adminCommands);
	pluginInfo->versionMajor(PluginMajorVersion::VERSION_04);
	pluginInfo->versionMinor(PluginMinorVersion::VERSION_00);

	using enum HookStep;
	pluginInfo->emplaceHook(HookedCall::IServerImpl__Login, &Login);
	pluginInfo->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, After);
	pluginInfo->emplaceHook(HookedCall::IServerImpl__SetTarget, &SetTarget, After);
	pluginInfo->emplaceHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter);
	pluginInfo->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch, After);
	pluginInfo->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, After);

	// Register IPC
	global->communicator = new SolarCommunicator(SolarCommunicator::pluginName);
	PluginCommunicator::ExportPluginCommunicator(global->communicator);
}
