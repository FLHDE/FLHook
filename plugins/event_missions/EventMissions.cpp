#include "EventMissions.h"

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
	 * @param ecx The ship.
	 * @param kill 1 if the ship was destroyed, and 0 if it disappears for another reason.
	 */
	void ShipDestroyed(DamageList** damage, const DWORD** ecx, const uint& kill)
	{
		const CShip* cShip = Hk::Player::CShipFromShipDestroyed(ecx);
		if (!kill || !Hk::Player::GetKiller(*damage, cShip))
			return;

		int reputation = 0;
		pub::SpaceObj::GetRep(cShip->get_id(), reputation);

		uint affiliation = 0;
		pub::Reputation::GetAffiliation(reputation, affiliation);

		const auto sector = wstos(Hk::Math::VectorToSectorCoord(cShip->iSystem, cShip->get_position()));

		for (const auto& [name, mission] : global->config.npcMissions)
		{
			int& amount = global->progress.npcMissions[name];
			if (affiliation != mission.factionId || cShip->iSystem != mission.systemId || (!mission.sector.empty() && mission.sector != sector) ||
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
	 * @param gbi What is bought.
	 * @param client The player.
	 */
	void GFGoodBuy(struct SGFGoodBuyInfo const& gbi, ClientId& client)
	{
		UpdateCargoMissions(client, gbi.iGoodId, -gbi.iCount);
	}

	/**
	 * @brief Called when a player sells something. It runs after the sale, because FLHook refuses to sell what the player does not have.
	 * @param gsi What is sold.
	 * @param client The player.
	 */
	void GFGoodSell(const struct SGFGoodSellInfo& gsi, ClientId& client)
	{
		UpdateCargoMissions(client, gsi.iArchId, gsi.iCount);
	}
} // namespace Plugins::EventMissions

using namespace Plugins::EventMissions;

REFL_AUTO(type(Config::CargoMission), field(base, AttrPick(GameList::Bases), AttrHelp("Where the cargo has to be brought.")),
    field(item, AttrPick(GameList::Goods), AttrHelp("What has to be brought.")), field(amount, AttrHelp("How much of it all players together have to bring.")));
REFL_AUTO(type(Config::NpcMission), field(system, AttrPick(GameList::Systems), AttrHelp("Where the ships have to be destroyed.")),
    field(sector, AttrHelp("The sector in the system, for example D-6. If this is empty, the whole system counts.")),
    field(faction, AttrPick(GameList::Factions), AttrHelp("The faction of the ships.")),
    field(amount, AttrHelp("How many of them all players together have to destroy.")));
REFL_AUTO(type(Config), field(cargoMissions, AttrColumns("Mission"), AttrHelp("Missions to bring cargo to a base. One with the name Example is ignored.")),
    field(npcMissions, AttrColumns("Mission"), AttrHelp("Missions to destroy ships of a faction. One with the name Example is ignored.")));
REFL_AUTO(type(Progress), field(cargoMissions), field(npcMissions))

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Event Missions");
	pi->shortName("event_missions");
	pi->description("Missions for all players together, for example to sell an amount of goods to a base, or to destroy a number of ships of a faction.");
	pi->settings<Config>();
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::IServerImpl__Startup, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__ShipDestroyed, &ShipDestroyed);
	pi->emplaceHook(HookedCall::IServerImpl__GFGoodBuy, &GFGoodBuy);
	pi->emplaceHook(HookedCall::IServerImpl__GFGoodSell, &GFGoodSell, HookStep::After);
}
