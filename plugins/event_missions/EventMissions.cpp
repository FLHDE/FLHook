#include "EventMissions.hpp"

namespace Plugins::EventMissions
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief Reads the settings, and how far the missions are. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		global->progress = Serializer::JsonToObject<Progress>();

		global->config.cargoMissions.erase("Example");
		global->config.npcMissions.erase("Example");

		for (auto& [name, mission] : global->config.cargoMissions)
		{
			mission.baseId = CreateID(mission.base.c_str());
			mission.itemId = CreateID(mission.item.c_str());
		}

		for (auto& [name, mission] : global->config.npcMissions)
		{
			mission.systemId = CreateID(mission.system.c_str());
			pub::Reputation::GetReputationGroup(mission.factionId, mission.faction.c_str());
		}

		Console::ConInfo(std::format("CargoMissionSettings loaded [{}]", global->config.cargoMissions.size()));
		Console::ConInfo(std::format("NpcMissionSettings loaded [{}]", global->config.npcMissions.size()));
	}

	/**
	 * @brief Called when a ship was destroyed. Counts it for the missions.
	 * @param damage The damage that has destroyed the ship.
	 * @param inspect The ship.
	 * @param kill 1 if the ship was destroyed, and 0 if it disappears for another reason.
	 */
	void ShipDestroyed(DamageList** damage, const DWORD** inspect, const uint& kill)
	{
		const CShip* ship = Hk::Player::CShipFromShipDestroyed(inspect);
		if (!kill || !Hk::Player::GetKiller(*damage, ship))
			return;

		int reputation = 0;
		pub::SpaceObj::GetRep(ship->get_id(), reputation);

		uint affiliation = 0;
		pub::Reputation::GetAffiliation(reputation, affiliation);

		const auto sector = ToNarrow(Hk::Math::VectorToSectorCoord(ship->iSystem, ship->get_position()));

		for (const auto& [name, mission] : global->config.npcMissions)
		{
			int& amount = global->progress.npcMissions[name];
			if (affiliation != mission.factionId || ship->iSystem != mission.systemId || (!mission.sector.empty() && mission.sector != sector) ||
			    amount >= mission.amount)
				continue;

			amount++;
			Serializer::SaveToJson(global->progress);
		}
	}

	/**
	 * @brief Updates the cargo missions for an item at the base of the player.
	 * @param client The player.
	 * @param itemId The item.
	 * @param count How many the player has sold. It is negative if they have bought it.
	 */
	void UpdateCargoMissions(ClientId client, uint itemId, int count)
	{
		const auto base = Hk::Player::GetCurrentBase(client);
		if (base.has_error())
			return;

		for (const auto& [name, mission] : global->config.cargoMissions)
		{
			int& amount = global->progress.cargoMissions[name];
			if (mission.baseId != base.value() || mission.itemId != itemId || amount >= mission.amount)
				continue;

			amount = std::clamp(amount + count, 0, mission.amount);
			Serializer::SaveToJson(global->progress);

			if (amount == mission.amount)
				PrintUserCmdText(client, L"Mission objective completed");
			else if (count > 0)
				PrintUserCmdText(client, std::format(L"{} units remaining to complete mission objective", mission.amount - amount));
		}
	}

	/**
	 * @brief Called when a player buys something.
	 * @param buyInfo What is bought.
	 * @param client The player.
	 */
	void GFGoodBuy(struct SGFGoodBuyInfo const& buyInfo, ClientId& client)
	{
		UpdateCargoMissions(client, buyInfo.iGoodId, -buyInfo.iCount);
	}

	/**
	 * @brief Called when a player sells something. It runs after the sale, because FLHook refuses to sell what the player does not have.
	 * @param sellInfo What is sold.
	 * @param client The player.
	 */
	void GFGoodSell(const struct SGFGoodSellInfo& sellInfo, ClientId& client)
	{
		UpdateCargoMissions(client, sellInfo.iArchId, sellInfo.iCount);
	}
} // namespace Plugins::EventMissions

using namespace Plugins::EventMissions;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Event Missions");
	info->SetShortName("event_missions");
	info->SetDescription("Missions for all players together, for example to sell an amount of goods to a base, or to destroy a number of ships of a faction.");
	info->SetSettings<Config>();
	info->SetReturnCode(&global->returnCode);
	info->AddHook(HookedCall::IServerImpl__Startup, &LoadSettings, HookStep::After);
	info->AddHook(HookedCall::IEngine__ShipDestroyed, &ShipDestroyed);
	info->AddHook(HookedCall::IServerImpl__GFGoodBuy, &GFGoodBuy);
	info->AddHook(HookedCall::IServerImpl__GFGoodSell, &GFGoodSell, HookStep::After);
}
