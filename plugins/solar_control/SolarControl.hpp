#pragma once
#include <FLHook.hpp>

namespace Plugins::SolarControl
{
	/** @brief A solar that can be created. */
	struct Solar final : Reflectable
	{
		std::string archetype = "largestation1";
		SETTING(archetype, "What it looks like.", Pick(GameList::SolarArchetypes));

		std::string loadout;
		SETTING(loadout, "What is mounted on it, for example lights and weapons. This can be empty.", Pick(GameList::Loadouts));

		std::string faction;
		SETTING(faction, "Who it belongs to. This can be empty.", Pick(GameList::Factions));

		uint nameId = 197808;
		SETTING(nameId, "Its name. The button searches in all texts of the game.", Pick(GameList::Texts));

		std::string base;
		SETTING(base, "The base that players get to if they dock at it. This can be empty.", Pick(GameList::Bases));

		std::string pilot;
		SETTING(pilot, "How well it fights, if it has weapons. This can be empty.", Pick(GameList::Pilots));
	};

	/** @brief A solar that is created when the server starts. */
	struct StartupSolar final : Reflectable
	{
		std::wstring solar = L"example";
		SETTING(solar, "One of the solars from the settings.", PickFrom("solars"));

		std::string system = "li01";
		SETTING(system, "The system where it appears.", Pick(GameList::Systems));

		Vector position = {-30367, 120, -25810};
		SETTING(position, "Where it appears in the system, in metres from the middle. y is the height.");

		Vector rotation = {0, 0, 0};
		SETTING(rotation, "How it is turned around x, y and z, in degrees.");

		float chance = 0;
		SETTING(chance, "How likely it is to appear, in percent. With 0 it never does, and with 100 always.", Min(0), Max(100));
	};

	/** @brief One of the solars in a formation. */
	struct FormationPart final : Reflectable
	{
		std::wstring solar = L"example";
		SETTING(solar, "One of the solars from the settings.", PickFrom("solars"));

		Vector position = {0, 0, 0};
		SETTING(position, "Where it is compared to the middle of the formation, in metres. y is the height.");

		Vector rotation = {0, 0, 0};
		SETTING(rotation, "How it is turned around x, y and z, in degrees.");
	};

	/**
	 * @brief Creates a part of a formation, for the example in the settings.
	 * @param position Where it is in the formation.
	 * @return The part.
	 */
	inline FormationPart CreateFormationPart(const Vector& position)
	{
		FormationPart part;
		part.position = position;
		return part;
	}

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/solar_control.json"; }

		std::map<std::wstring, Solar> solars = {{L"example", Solar()}};
		SETTING(solars, "The solars that admins can create with .solarcreate, and that other plugins use.", Columns("Solar"));

		std::vector<StartupSolar> startupSolars = {StartupSolar()};
		SETTING(startupSolars, "The solars that appear when the first player logs in after the start of the server.");

		std::map<std::wstring, std::vector<FormationPart>> formations = {{L"example", {CreateFormationPart({0, 0, 0}), CreateFormationPart({0, 0, 5000})}}};
		SETTING(formations, "Groups of solars that admins can create with .solarformationcreate.", Columns("Formation", "Solars"));

		std::map<std::string, std::string> baseRedirects = {{"intro1_base", "intro2_base"}};
		SETTING(baseRedirects, "Players who have docked at the first base get to the second one when they leave.", Pick(GameList::Bases, GameList::Bases),
		    Columns("From", "To"));

		float airlockDockRange = 1000.0f;
		SETTING(airlockDockRange, "How close players must be to an airlock to dock at it, in metres.");
	};

	/** @brief Lets other plugins create solars. */
	class SolarCommunicator : public PluginCommunicator
	{
	  public:
		inline static const char* pluginName = "Solar Control";
		explicit SolarCommunicator(const std::string& plug);

		/**
		 * @brief Creates a solar. See CreateUserDefinedSolar.
		 * @param name The name of the solar in the settings.
		 * @param position The position.
		 * @param rotation The orientation.
		 * @param system The system.
		 * @param varyPosition Whether it can be a bit away from the position.
		 * @param mission Whether it belongs to a mission.
		 * @return The ID of the solar, or 0 if it is not possible.
		 */
		uint PluginCall(CreateSolar, const std::wstring& name, Vector position, const Matrix& rotation, SystemId system, bool varyPosition, bool mission);

		/**
		 * @brief Creates a formation of solars. See CreateUserDefinedSolarFormation.
		 * @param formation The name of the formation in the settings.
		 * @param position The position.
		 * @param system The system.
		 * @return The IDs of the solars.
		 */
		std::vector<uint> PluginCall(CreateSolarFormation, const std::wstring& formation, const Vector& position, uint system);
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		std::vector<uint> pendingDockingRequests;
		std::map<uint, pub::SpaceObj::SolarInfo> spawnedSolars;
		uint createdSolars = 0;
		bool isFirstLogin = false; // since the server has started
		ReturnCode returnCode = ReturnCode::Default;
		Config config;
		std::map<uint, uint> baseRedirects;
		std::unique_ptr<SolarCommunicator> communicator;
		std::map<uint, uint> pendingRedirects; // where players get to when they undock
		std::set<uint> redirected;             // players who were just moved, and arrive at the other base next
	};
	extern const std::unique_ptr<Global> global;

	// Solars.cpp

	/**
	 * @brief Fixes a mistake of the game, which does not tell the players about the loadout of solars in missions. content.dll is not loaded yet when
	 * LoadSettings is called. Only the first call does something.
	 */
	void HookMissionSolarCreation();

	/**
	 * @brief Checks whether everything about a solar exists in the game, because the game would crash otherwise. Everything but the archetype is optional.
	 * @param name The name of the solar in the settings.
	 * @return True if that is the case.
	 */
	bool CheckSolar(const std::wstring& name);

	/**
	 * @brief Creates a solar.
	 * @param name The name of the solar in the settings.
	 * @param position The position.
	 * @param rotation The orientation.
	 * @param system The system.
	 * @param varyPosition Whether it can be a bit away from the position, so that several solars don't collide.
	 * @param mission Whether it belongs to a mission.
	 * @return The ID of the solar, or 0 if it is not possible.
	 */
	uint CreateUserDefinedSolar(const std::wstring& name, Vector position, const Matrix& rotation, SystemId system, bool varyPosition, bool mission);

	/**
	 * @brief Creates a formation of solars.
	 * @param formation The name of the formation in the settings.
	 * @param position The position.
	 * @param system The system.
	 * @return The IDs of the solars.
	 */
	std::vector<uint> CreateUserDefinedSolarFormation(const std::wstring& formation, const Vector& position, uint system);

	// Docking.cpp

	/**
	 * @brief Called when a player selects a target. Asks for permission to dock if it is an airlock, because the client does not offer that.
	 * @param client The player.
	 * @param target The target.
	 */
	void SetTarget(const ClientId& client, struct XSetTarget const& target);

	/**
	 * @brief Called when a player has undocked. Moves them to another base if there is a redirect.
	 * @param shipId The ship.
	 * @param client The player.
	 */
	void PlayerLaunch(ShipId& shipId, ClientId& client);

	/**
	 * @brief Called when a player has docked. Remembers if there is a redirect for this base.
	 * @param baseId The base.
	 * @param client The player.
	 */
	void BaseEnter(const uint& baseId, ClientId& client);

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client);

	/** @brief Repairs the solars that players can dock at, because docking at them does not work otherwise. Is called regularly. */
	void RelativeHealthTimer();

	/** @brief Lets players ask again for permission to dock. Until then, their requests are ignored so that they are not sent all the time. */
	void ClearDockingRequestsTimer();
} // namespace Plugins::SolarControl
