#pragma once

#include <FLHook.hpp>

namespace Plugins::ShipCustomization
{
	//! The lights that players can choose
	struct Lights final : Reflectable
	{
		std::vector<std::wstring> options;
		uint cost = 0;
		uint perPage = 24;
	};

	//! The engines that players can choose. The defaults all fly the same, they only look and sound different.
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
		uint cost = 0;
	};

	struct Config final : Reflectable
	{
		std::string File() override { return "config/ship_customization.json"; }

		std::vector<std::string> bases;
		Lights lights;
		Engines engines;
		bool showIntro = false;
		std::vector<std::wstring> introLines = {
		    L"You can change the lights and the engine of your ship here.", L"Type /lights options or /engine in the chat to see what you can choose."};
	};

	//! Global data for this plugin
	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;
		std::vector<uint> bases;
		std::vector<uint> lights;
		std::vector<std::vector<uint>> engineGroups;

		ReturnCode returnCode = ReturnCode::Default;
	};
	extern const std::unique_ptr<Global> global;

	// ShipCustomization.cpp

	//! Tells the player if they are not docked, or at a base where this is not possible.
	bool CanChangeShip(ClientId client);
	//! Replaces mounted items by others of the same kind, for example lights. The player pays for each of them, or is told why it is not possible.
	bool ReplaceItems(ClientId client, const std::vector<ushort>& items, EquipId newItem, uint costOfEach);

	// Lights.cpp
	void LoadLights(Lights& lights);
	void UserCmdShowLights(ClientId client);
	void UserCmdListLights(ClientId client, std::optional<uint> page);
	void UserCmdChangeLights(ClientId client, const std::wstring& lightPoints, const Text& light);

	// Engines.cpp
	void LoadEngines(const Engines& engines);
	void UserCmdShowEngines(ClientId client);
	void UserCmdChangeEngine(ClientId client, uint number);
} // namespace Plugins::ShipCustomization
