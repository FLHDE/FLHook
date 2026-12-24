#pragma once
#include <FLHook.hpp>

namespace Plugins::SolarControl
{
	/** @brief A solar that can be created. */
	struct Solar final : Reflectable
	{
		std::string archetype = "largestation1";
		std::string loadout;
		std::string faction;
		uint nameId = 197808;
		std::string base;
		std::string pilot;
	};

	/** @brief A solar that is created when the server starts. */
	struct StartupSolar final : Reflectable
	{
		std::wstring solar = L"example";
		std::string system = "li01";
		Vector position = {-30367, 120, -25810};
		Vector rotation = {0, 0, 0};
		float chance = 0;
	};

	/** @brief One of the solars in a formation. */
	struct FormationPart final : Reflectable
	{
		std::wstring solar = L"example";
		Vector position = {0, 0, 0};
		Vector rotation = {0, 0, 0};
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
		std::vector<StartupSolar> startupSolars = {StartupSolar()};
		std::map<std::wstring, std::vector<FormationPart>> formations = {{L"example", {CreateFormationPart({0, 0, 0}), CreateFormationPart({0, 0, 5000})}}};
		std::map<std::string, std::string> baseRedirects = {{"intro1_base", "intro2_base"}};
		float airlockDockRange = 1000.0f;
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
		SolarCommunicator* communicator = nullptr;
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
