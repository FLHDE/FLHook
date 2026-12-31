#include "CommunityGoals.hpp"

namespace Plugins::CommunityGoals
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief Reads the settings, and how far the players are. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		global->progress = Serializer::JsonToObject<Progress>();

		global->config.cargoGoals.erase("Example");
		global->config.npcGoals.erase("Example");

		for (auto& [name, goal] : global->config.cargoGoals)
		{
			goal.baseId = CreateID(goal.base.c_str());
			goal.itemId = CreateID(goal.item.c_str());
		}

		for (auto& [name, goal] : global->config.npcGoals)
		{
			goal.systemId = CreateID(goal.system.c_str());
			goal.factionId = FindFaction(goal.faction).value_or(UINT_MAX);
		}

		Console::ConInfo(std::format("CargoGoalSettings loaded [{}]", global->config.cargoGoals.size()));
		Console::ConInfo(std::format("NpcGoalSettings loaded [{}]", global->config.npcGoals.size()));
	}

	/**
	 * @brief Called when a ship was destroyed. Counts it for the goals.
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

		for (const auto& [name, goal] : global->config.npcGoals)
		{
			int& amount = global->progress.npcGoals[name];
			if (affiliation != goal.factionId || ship->iSystem != goal.systemId || (!goal.sector.empty() && goal.sector != sector) || amount >= goal.amount)
				continue;

			amount++;
			Serializer::SaveToJson(global->progress);
		}
	}

	/**
	 * @brief Updates the goals for an item at the base of the player.
	 * @param client The player.
	 * @param itemId The item.
	 * @param count How many the player has sold. It is negative if they have bought it.
	 */
	void UpdateCargoGoals(ClientId client, uint itemId, int count)
	{
		const auto base = Hk::Player::GetCurrentBase(client);
		if (base.has_error())
			return;

		for (const auto& [name, goal] : global->config.cargoGoals)
		{
			int& amount = global->progress.cargoGoals[name];
			if (goal.baseId != base.value() || goal.itemId != itemId || amount >= goal.amount)
				continue;

			amount = std::clamp(amount + count, 0, goal.amount);
			Serializer::SaveToJson(global->progress);

			if (amount == goal.amount)
				PrintUserCmdText(client, L"The community goal is reached.");
			else if (count > 0)
				PrintUserCmdText(client, std::format(L"The community goal needs {} more.", goal.amount - amount));
		}
	}

	/**
	 * @brief Called when a player buys something. It runs after the purchase, because another plugin can refuse it.
	 * @param buyInfo What is bought.
	 * @param client The player.
	 */
	void GFGoodBuy(struct SGFGoodBuyInfo const& buyInfo, ClientId& client)
	{
		UpdateCargoGoals(client, buyInfo.iGoodId, -buyInfo.iCount);
	}

	/**
	 * @brief Called when a player sells something. It runs after the sale, because FLHook refuses to sell what the player does not have.
	 * @param sellInfo What is sold.
	 * @param client The player.
	 */
	void GFGoodSell(const struct SGFGoodSellInfo& sellInfo, ClientId& client)
	{
		UpdateCargoGoals(client, sellInfo.iArchId, sellInfo.iCount);
	}

	/**
	 * @brief Describes a goal.
	 * @param name The name of the goal.
	 * @param amount How far the players are.
	 * @param wanted How far they have to come.
	 * @param task What they have to do.
	 * @return The line for the player.
	 */
	static std::wstring DescribeGoal(const std::string& name, int amount, int wanted, const std::wstring& task)
	{
		if (amount >= wanted)
			return std::format(L"{}: reached", Utf8ToWString(name));
		return std::format(L"{}: {} of {}. {}", Utf8ToWString(name), ToMoneyStr(amount), ToMoneyStr(wanted), task);
	}

	/**
	 * @brief The command /goals: shows how far the goals are.
	 * @param client The player.
	 */
	static void UserCmdGoals(ClientId client)
	{
		const auto& cargoGoals = global->config.cargoGoals;
		const auto& npcGoals = global->config.npcGoals;
		if (cargoGoals.empty() && npcGoals.empty())
			PrintUserCmdText(client, L"There are no community goals at the moment.");

		for (const auto& [name, goal] : cargoGoals)
		{
			const auto* base = Universe::get_base(goal.baseId);
			const auto task =
			    std::format(L"Sell {} at {}.", Hk::Message::GetItemName(goal.itemId), base ? Hk::Message::GetWStringFromIdS(base->baseIdS) : ToWide(goal.base));
			PrintUserCmdText(client, DescribeGoal(name, global->progress.cargoGoals[name], goal.amount, task));
		}
		for (const auto& [name, goal] : npcGoals)
		{
			const auto where = Hk::Message::GetSystemName(ToWide(goal.system)) + (goal.sector.empty() ? L"" : L", sector " + ToWide(goal.sector));
			const auto task = std::format(L"Destroy ships belonging to {} in {}.", Hk::Message::GetFactionName(ToWide(goal.faction)), where);
			PrintUserCmdText(client, DescribeGoal(name, global->progress.npcGoals[name], goal.amount, task));
		}
	}

	const std::vector commands = {{
	    PlayerCommand(L"/goals", L"", UserCmdGoals, L"Shows how far the goals of the community are."),
	}};
} // namespace Plugins::CommunityGoals

using namespace Plugins::CommunityGoals;

DefaultDllMainSettings(LoadSettings);

DescribePlugin("Community Goals", "community_goals",
    "Goals for all players together, for example to sell an amount of goods to a base, or to destroy a number of ships of a faction.");

/**
 * @brief Tells FLHook about the plugin: its settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetSettings<Config>();
	info->SetReturnCode(&global->returnCode);
	info->SetCommands(&commands);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(IServerImpl__Startup, &LoadSettings, After);
	info->AddHook(IEngine__ShipDestroyed, &ShipDestroyed);
	info->AddHook(IServerImpl__GFGoodBuy, &GFGoodBuy, After);
	info->AddHook(IServerImpl__GFGoodSell, &GFGoodSell, After);
}
