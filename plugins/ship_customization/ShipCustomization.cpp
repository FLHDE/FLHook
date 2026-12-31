#include "ShipCustomization.hpp"

namespace Plugins::ShipCustomization
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		auto& config = global->config;

		global->bases = CreateIDs(config.bases);

		LoadLights(config.lights);
		LoadEngines(config.engines);
	}

	/**
	 * @brief Checks whether players can change their ships at a base.
	 * @param base The base.
	 * @return True if that is the case.
	 */
	static bool IsAllowedAt(BaseId base)
	{
		return global->bases.empty() || std::ranges::find(global->bases, base) != global->bases.end();
	}

	/** @brief Checks whether a player can change their ship here, and tells them if not. */
	bool CanChangeShip(ClientId client)
	{
		const auto base = Hk::Player::GetCurrentBase(client);
		if (base.has_error())
		{
			PrintUserCmdText(client, L"You have to be docked at a base.");
			return false;
		}

		if (!IsAllowedAt(base.value()))
		{
			PrintUserCmdText(client, L"You can't change your ship at this base.");
			return false;
		}

		return true;
	}

	/** @brief Replaces mounted items by others of the same kind, for example lights. */
	bool ReplaceItems(ClientId client, const std::vector<ushort>& items, EquipId newItem, uint costOfEach)
	{
		const uint cost = costOfEach * items.size();
		if (!Hk::Player::CanPay(client, cost))
			return false;

		auto& equipment = Players[client].equipDescList.equip;
		for (auto& item : equipment)
		{
			if (std::ranges::find(items, item.get_id()) != items.end())
				item.iArchId = newItem;
		}

		if (HasFailed(client, Hk::Player::SetEquip(client, equipment)))
			return false;

		Hk::Player::RemoveCash(client, cost);
		Hk::Player::SaveChar(client);
		return true;
	}

	/**
	 * @brief Tells a player who docks that they can change their ship here.
	 * @param baseId The base.
	 * @param client The player.
	 */
	void BaseEnter(const uint& baseId, ClientId& client)
	{
		if (!global->config.showIntro || !IsAllowedAt(baseId))
			return;

		for (const auto& line : global->config.introLines)
			PrintUserCmdText(client, line);
	}

	const std::vector commands = {
	    PlayerCommand(L"/lights", L"", UserCmdShowLights, L"Lists the lights of your ship."),
	    PlayerCommand(L"/lights options", L"[page]", UserCmdListLights, L"Lists the lights that you can change to, and what a change costs."),
	    PlayerCommand(L"/lights change", L"<number> <light>", UserCmdChangeLights,
	        L"Changes lights of your ship. Type a number that /lights shows, several like 1-2-3, or all. Log out for this to take effect."),
	    PlayerCommand(L"/engine", L"", UserCmdShowEngines, L"Shows the engine of your ship, and those that you can change it to."),
	    PlayerCommand(L"/engine change", L"<number>", UserCmdChangeEngine,
	        L"Changes the engine. The number is the one that /engine shows. Log out for this to take effect."),
	};

	/** @brief Lets other plugins use the functions of this one. */
	ShipCustomizationCommunicator::ShipCustomizationCommunicator(const std::string& plug) : PluginCommunicator(plug)
	{
		this->IsAllowedAt = ShipCustomization::IsAllowedAt;
		this->GetLights = [] {
			return global->lights;
		};
		this->GetLightCost = [] {
			return global->config.lights.cost;
		};
		this->GetEngines = ShipCustomization::GetEngines;
		this->GetEngineGroup = ShipCustomization::GetEngineGroup;
		this->GetEngineOptions = ShipCustomization::GetEngineOptions;
		this->GetEngineCost = [] {
			return global->config.engines.cost;
		};
	}
} // namespace Plugins::ShipCustomization

using namespace Plugins::ShipCustomization;

DefaultDllMainSettings(LoadSettings);

DescribePlugin("Ship Customization", "ship_customization", "Players can change the lights and the engine of their ship at a base.");

/**
 * @brief Tells FLHook about the plugin: its settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetReturnCode(&global->returnCode);
	info->AddHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter);
	info->AddHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);

	global->communicator = std::make_unique<ShipCustomizationCommunicator>(ExportPluginName);
	PluginCommunicator::ExportPluginCommunicator(global->communicator.get());
}
