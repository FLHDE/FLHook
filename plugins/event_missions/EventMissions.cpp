/**
 * @date June, 2022
 * @author Cannon (Ported by Raikkonen)
 * @defgroup EventMissions Event Missions
 * @brief
 * This plugin is used to create NPC and Cargo missions. For example, a base needs to be sold a certain amount of a commodity.
 *
 * @paragraph cmds Player Commands
 * There are no player commands in this plugin.
 *
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * This plugin has no dependencies.
 */

#include "EventMissions.h"

namespace Plugins::EventMissions
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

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

	/** @ingroup EventMissions
	 * @brief Hook on ShipDestroyed to see if an NPC mission needs to be updated.
	 */
	void ShipDestroyed([[maybe_unused]] DamageList** _dmg, const DWORD** ecx, const uint& iKill)
	{
		if (!iKill || global->config.npcMissions.empty())
			return;

		const CShip* cShip = Hk::Player::CShipFromShipDestroyed(ecx);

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

	/** @ingroup EventMissions
	 * @brief Updates the cargo missions for this item at the base of the player. The count is negative if the player has bought the item. A mission that is
	 * completed stays completed.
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

	/** @ingroup EventMissions
	 * @brief Hook on GFGoodBuy to see if a cargo mission needs to be updated.
	 */
	void GFGoodBuy(struct SGFGoodBuyInfo const& gbi, ClientId& client)
	{
		UpdateCargoMissions(client, gbi.iGoodId, -gbi.iCount);
	}

	/** @ingroup EventMissions
	 * @brief Hook on GFGoodSell to see if a cargo mission needs to be updated. It runs after the sale, because FLHook refuses to sell items that the player
	 * does not have.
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

/** Functions to hook */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Event Missions");
	pi->shortName("event_missions");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->returnCode(&global->returncode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IServerImpl__Startup, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__ShipDestroyed, &ShipDestroyed);
	pi->emplaceHook(HookedCall::IServerImpl__GFGoodBuy, &GFGoodBuy);
	pi->emplaceHook(HookedCall::IServerImpl__GFGoodSell, &GFGoodSell, HookStep::After);
}
