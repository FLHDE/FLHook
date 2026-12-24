#pragma once
#include <FLHook.hpp>

namespace Plugins::SolarControl
{
	//! A solar that can be created
	struct Solar final : Reflectable
	{
		std::string archetype = "largestation1";
		std::string loadout;
		std::string faction;
		uint nameId = 197808;
		std::string base;
		std::string pilot;
	};

	//! A solar that is created when the server starts
	struct StartupSolar final : Reflectable
	{
		std::wstring solar = L"example";
		std::string system = "li01";
		Vector position = {-30367, 120, -25810};
		Vector rotation = {0, 0, 0};
		float chance = 0;
	};

	//! One of the solars in a formation
	struct FormationPart final : Reflectable
	{
		std::wstring solar = L"example";
		Vector position = {0, 0, 0};
		Vector rotation = {0, 0, 0};
	};

	inline FormationPart CreateFormationPart(const Vector& position)
	{
		FormationPart part;
		part.position = position;
		return part;
	}

	struct Config final : Reflectable
	{
		//! The config file we load out of
		std::string File() override { return "config/solar_control.json"; }

		std::map<std::wstring, Solar> solars = {{L"example", Solar()}};
		std::vector<StartupSolar> startupSolars = {StartupSolar()};
		std::map<std::wstring, std::vector<FormationPart>> formations = {{L"example", {CreateFormationPart({0, 0, 0}), CreateFormationPart({0, 0, 5000})}}};
		std::map<std::string, std::string> baseRedirects = {{"intro1_base", "intro2_base"}};
		float airlockDockRange = 1000.0f;
	};

	//! Communicator class for this plugin. This is used by other plugins
	class SolarCommunicator : public PluginCommunicator
	{
	  public:
		inline static const char* pluginName = "Solar Control";
		explicit SolarCommunicator(const std::string& plug);

		uint PluginCall(CreateSolar, const std::wstring& name, Vector position, const Matrix& rotation, SystemId system, bool varyPosition, bool mission);
		std::vector<uint> PluginCall(CreateSolarFormation, const std::wstring& formation, const Vector& position, uint system);
	};

	//! Global data for this plugin
	struct Global final
	{
		std::vector<uint> pendingDockingRequests;
		std::map<uint, pub::SpaceObj::SolarInfo> spawnedSolars;
		bool firstRun = true;
		ReturnCode returnCode = ReturnCode::Default;
		std::unique_ptr<Config> config = nullptr;
		std::map<uint, uint> baseRedirects;
		SolarCommunicator* communicator = nullptr;
		std::map<uint, uint> pendingRedirects;
	};
	extern const std::unique_ptr<Global> global;

	// Solars.cpp
	void HookMissionSolarCreation();
	bool CheckSolar(const std::wstring& name);
	uint CreateUserDefinedSolar(const std::wstring& name, Vector position, const Matrix& rotation, SystemId system, bool varyPosition, bool mission);
	std::vector<uint> CreateUserDefinedSolarFormation(const std::wstring& formation, const Vector& position, uint system);

	// Docking.cpp
	void SetTarget(const ClientId& client, struct XSetTarget const& target);
	void PlayerLaunch(ShipId& shipId, ClientId& client);
	void BaseEnter(const uint& baseId, ClientId& client);
	void ClearClientInfo(ClientId& client);
	void RelativeHealthTimer();
	void ClearDockingRequestsTimer();
} // namespace Plugins::SolarControl
