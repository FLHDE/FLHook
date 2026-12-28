#include "SolarControl.hpp"

#include <ranges>

namespace Plugins::SolarControl
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief The admin command "solarcreate": creates solars at the ship of the admin.
	 * @param admin Who has typed the command.
	 * @param amount How many.
	 * @param solarType The name of the solar in the settings.
	 */
	void AdminCmdSolarCreate(CCmds* admin, uint amount, const std::wstring& solarType)
	{
		if (amount == 0)
		{
			amount = 1;
		}

		if (!global->config.solars.contains(solarType))
		{
			admin->Fail(std::format("There is no solar {} in the settings.", ToNarrow(solarType)));
			return;
		}

		const auto ship = Hk::Player::GetShip(admin->GetAdminName());
		if (admin->HasFailed(ship))
			return;

		const auto system = Hk::Player::GetSystem(admin->GetAdminName());
		if (admin->HasFailed(system))
			return;

		Vector position {};
		Matrix orientation {};
		pub::SpaceObj::GetLocation(ship.value(), position, orientation);

		for (uint i = 0; i < amount; i++)
		{
			CreateUserDefinedSolar(solarType, position, orientation, system.value(), true, false);
		}
		admin->Print(std::format("Created {} x {}.", amount, ToNarrow(solarType)));
	}

	/**
	 * @brief The admin command "solarformationcreate": creates a formation of solars at the ship of the admin.
	 * @param admin Who has typed the command.
	 * @param formationName The name of the formation in the settings.
	 */
	void AdminCmdSolarFormationCreate(CCmds* admin, const std::wstring& formationName)
	{
		if (!global->config.formations.contains(formationName))
		{
			admin->Fail(std::format("There is no formation {} in the settings.", ToNarrow(formationName)));
			return;
		}

		const auto ship = Hk::Player::GetShip(admin->GetAdminName());
		if (admin->HasFailed(ship))
			return;

		const auto system = Hk::Player::GetSystem(admin->GetAdminName());
		if (admin->HasFailed(system))
			return;

		Vector position {};
		Matrix orientation {};
		pub::SpaceObj::GetLocation(ship.value(), position, orientation);

		CreateUserDefinedSolarFormation(formationName, position, system.value());
		admin->Print(std::format("Created the formation {}.", ToNarrow(formationName)));
	}

	/**
	 * @brief The admin command "solardestroy": destroys all solars that this plugin has created.
	 * @param admin Who has typed the command.
	 */
	void AdminCmdSolarKill(CCmds* admin)
	{
		for (auto const& [id, name] : global->spawnedSolars)
		{
			pub::SpaceObj::SetRelativeHealth(id, 0.0f);
		}

		const auto count = global->spawnedSolars.size();
		global->spawnedSolars.clear();
		admin->Print("OK", count ? std::format("Destroyed {}.", CountOf(count, "solar")) : "There are no solars to destroy.");
	}

	const std::vector adminCommands = {
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"solarcreate", L"<count> <solar name>", AdminCmdSolarCreate, L"Creates solars next to you.")),
	    OnlyInGame(AdminCommand(
	        RIGHT_SUPERADMIN, L"solarformationcreate", L"<formation name>", AdminCmdSolarFormationCreate, L"Creates a formation of solars next to you.")),
	    CannotBeUndone(AdminCommand(RIGHT_SUPERADMIN, L"solardestroy", L"", AdminCmdSolarKill, L"Destroys all solars that were created.")),
	};

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();

		global->baseRedirects.clear();
		for (const auto& [from, to] : global->config.baseRedirects)
			global->baseRedirects[CreateID(from.c_str())] = CreateID(to.c_str());
	}

	/**
	 * @brief Called when the server has started. Only then there are solars to create, but not if the plugin is loaded later.
	 * @param info What the server was started with.
	 */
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

	/** @brief Lets other plugins use the functions of this one. */
	SolarCommunicator::SolarCommunicator(const std::string& plug) : PluginCommunicator(plug)
	{
		this->CreateSolar = CreateUserDefinedSolar;
		this->CreateSolarFormation = CreateUserDefinedSolarFormation;
	}
} // namespace Plugins::SolarControl

using namespace Plugins::SolarControl;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName(SolarCommunicator::pluginName);
	info->SetShortName("solar_control");
	info->SetDescription("Admins can create stations and other objects in space. It also lets players dock at Nomad airlocks, and adds the loadouts that "
	                     "stations from missions lack.");
	info->SetSettings<Config>();
	info->SetReturnCode(&global->returnCode);
	info->SetTimers(&timers);
	info->SetAdminCommands(&adminCommands);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(IServerImpl__Startup, &Startup, After);
	info->AddHook(IServerImpl__Login, &Login);
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(IServerImpl__SetTarget, &SetTarget, After);
	info->AddHook(IServerImpl__BaseEnter, &BaseEnter);
	info->AddHook(IServerImpl__PlayerLaunch, &PlayerLaunch, After);
	info->AddHook(FLHook__ClearClientInfo, &ClearClientInfo, After);

	global->communicator = std::make_unique<SolarCommunicator>(SolarCommunicator::pluginName);
	PluginCommunicator::ExportPluginCommunicator(global->communicator.get());
}
