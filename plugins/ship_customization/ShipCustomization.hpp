#pragma once

#include <FLHook.hpp>

namespace Plugins::ShipCustomization
{
	/** @brief The lights that players can choose. */
	struct Lights final : Reflectable
	{
		std::vector<std::wstring> options = {L"SmallWhite",
		    L"SmallOrange",
		    L"SmallYellow",
		    L"SmallGreen",
		    L"SmallBlue",
		    L"SmallRed",
		    L"SlowSmallPurple",
		    L"SlowSmallWhite",
		    L"SlowSmallBlue",
		    L"SlowSmallYellow",
		    L"SlowSmallGreen",
		    L"SlowSmallOrange",
		    L"SlowSmallRed"};
		SETTING(options, "The lights that players can choose. If this is empty, all lights of the game are added.", Pick(GameList::Equipment));

		uint cost = 0;
		SETTING(cost, "What it costs to change a light, in credits.");

		uint perPage = 24;
		SETTING(perPage, "How many lights /lights options shows at a time.", Min(1));
	};

	/** @brief The engines that players can choose. The defaults all fly the same, they only look and sound different. */
	struct Engines final : Reflectable
	{
		std::map<std::string, std::vector<std::string>> groups = {
		    {"Light fighters",
		        {"ge_gf1_engine_01",
		            "ge_gf2_engine_01",
		            "ge_gf3_engine_01",
		            "ge_gf4_engine_01",
		            "ge_bwf_engine_01",
		            "ge_cof_engine_01",
		            "ge_bhf_engine_01",
		            "ge_lf_engine_01",
		            "ge_bf_engine_01",
		            "ge_kf_engine_01",
		            "ge_rf_engine_01",
		            "ge_pf_engine_01"}},
		    {"Heavy fighters",
		        {"ge_gf5_engine_01",
		            "ge_gf6_engine_01",
		            "ge_bwe_engine_01",
		            "ge_bwe2_engine_01",
		            "ge_coe_engine_01",
		            "ge_coe2_engine_01",
		            "ge_bhe_engine_01",
		            "ge_bhe2_engine_01",
		            "ge_le_engine_01",
		            "ge_be_engine_01",
		            "ge_ke_engine_01",
		            "ge_re_engine_01",
		            "ge_pe_engine_01",
		            "ge_oe_engine_01"}},
		    {"Freighters", {"ge_bwfr_engine_01", "ge_lfr_engine_01", "ge_bfr_engine_01", "ge_kfr_engine_01", "ge_rfr_engine_01", "ge_pfr_engine_01"}},
		};
		SETTING(groups, "An engine can only be changed to another one of the same group. The names of the groups are only for you.", Pick(GameList::Equipment),
		    Columns("Group", "Engines"));

		std::vector<std::string> notOffered;
		SETTING(notOffered, "Engines of these groups that players can't choose. A ship that already has one can still change it to another one of the group.",
		    Pick(GameList::Equipment));

		uint cost = 0;
		SETTING(cost, "What it costs to change the engine, in credits.");
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/ship_customization.json"; }

		std::vector<std::string> bases;
		SETTING(bases, "The bases where ships can be changed. If this is empty, it is possible on all of them.", Pick(GameList::Bases));

		Lights lights;
		SETTING(lights, "The lights that players can change, and what it costs.");

		Engines engines;
		SETTING(engines, "The engines that players can change, and what it costs.");

		bool showIntro = false;
		SETTING(showIntro, "Tells players about it when they dock at such a base.");

		std::vector<std::wstring> introLines = {
		    L"You can change the lights and the engine of your ship here.", L"Type /lights options or /engine in the chat to see what you can choose."};
		SETTING(introLines, "What they are told.");
	};

	/** @brief Tells other plugins what players can change on their ships, and what it costs. */
	class ShipCustomizationCommunicator : public PluginCommunicator
	{
	  public:
		inline static const char* pluginName = "Ship Customization";
		explicit ShipCustomizationCommunicator(const std::string& plug);

		/**
		 * @brief Checks whether players can change their ships at a base.
		 * @param base The base.
		 * @return True if that is the case.
		 */
		bool PluginCall(IsAllowedAt, BaseId base);

		/**
		 * @brief Finds the lights that players can choose. Only those can be replaced as well.
		 * @return The IDs of the lights.
		 */
		std::vector<uint> PluginCall(GetLights);

		/**
		 * @brief Finds what it costs to change a light.
		 * @return The price of each light in credits.
		 */
		uint PluginCall(GetLightCost);

		/**
		 * @brief Finds the engines that players can choose, if their ship has one of the same group.
		 * @return The IDs of the engines.
		 */
		std::vector<uint> PluginCall(GetEngines);

		/**
		 * @brief Finds the group of an engine, also if players can't choose it.
		 * @param engine The engine.
		 * @return The name of the group, or an empty text if the engine is in none.
		 */
		std::string PluginCall(GetEngineGroup, EquipId engine);

		/**
		 * @brief Finds what an engine can be changed to.
		 * @param engine The engine that the ship has.
		 * @return The IDs of the engines. There are none if this engine can't be changed.
		 */
		std::vector<uint> PluginCall(GetEngineOptions, EquipId engine);

		/**
		 * @brief Finds what it costs to change the engine.
		 * @return The price in credits.
		 */
		uint PluginCall(GetEngineCost);
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		std::vector<uint> bases;
		std::vector<uint> lights;
		std::map<std::string, std::vector<uint>> engineGroups;
		std::vector<uint> enginesNotOffered;

		ReturnCode returnCode = ReturnCode::Default;
		std::unique_ptr<ShipCustomizationCommunicator> communicator;
	};
	extern const std::unique_ptr<Global> global;

	// ShipCustomization.cpp

	/**
	 * @brief Checks whether a player can change their ship here, and tells them if not.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	bool CanChangeShip(ClientId client);

	/**
	 * @brief Replaces mounted items by others of the same kind, for example lights. The player pays for each of them, or is told why it is not possible.
	 * @param client The player.
	 * @param items The IDs of the items on the ship.
	 * @param newItem What they are replaced by.
	 * @param costOfEach The price of each in credits.
	 * @return False if it is not possible.
	 */
	bool ReplaceItems(ClientId client, const std::vector<ushort>& items, EquipId newItem, uint costOfEach);

	// Lights.cpp

	/**
	 * @brief Prepares the settings of the lights. Without a list, players can choose all lights of the game.
	 * @param lights The settings.
	 */
	void LoadLights(Lights& lights);

	/**
	 * @brief The command /lights: lists the lights of the ship.
	 * @param client The player.
	 */
	void UserCmdShowLights(ClientId client);

	/**
	 * @brief The command /lights options: lists what players can choose.
	 * @param client The player.
	 * @param page The page of the list.
	 */
	void UserCmdListLights(ClientId client, std::optional<uint> page);

	/**
	 * @brief The command /lights change: changes lights of the ship.
	 * @param client The player.
	 * @param lightPoints Which lights: one number, several like "1-2-3", or "all".
	 * @param light The new light.
	 */
	void UserCmdChangeLights(ClientId client, const std::wstring& lightPoints, const Text& light);

	// Engines.cpp

	/**
	 * @brief Prepares the settings of the engines.
	 * @param engines The settings.
	 */
	void LoadEngines(const Engines& engines);

	/**
	 * @brief Finds all engines that players can choose, if their ship has one of the same group.
	 * @return The IDs of the engines.
	 */
	std::vector<uint> GetEngines();

	/**
	 * @brief Finds the group of an engine, also if players can't choose it.
	 * @param engine The engine.
	 * @return The name of the group, or an empty text if the engine is in none.
	 */
	std::string GetEngineGroup(EquipId engine);

	/**
	 * @brief Finds what an engine can be changed to.
	 * @param engine The engine that the ship has.
	 * @return The other engines of its group that players can choose.
	 */
	std::vector<uint> GetEngineOptions(EquipId engine);

	/**
	 * @brief The command /engine: shows the engine of the ship, and what it can be changed to.
	 * @param client The player.
	 */
	void UserCmdShowEngines(ClientId client);

	/**
	 * @brief The command /engine change: changes the engine of the ship.
	 * @param client The player.
	 * @param number The number of the engine in the list.
	 */
	void UserCmdChangeEngine(ClientId client, uint number);
} // namespace Plugins::ShipCustomization
