#include "DockingRules.h"

namespace Plugins::DockingRules
{
	const auto global = std::make_unique<Global>();

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();

		global->rules.clear();
		const auto add = [](const Rule& rule, const std::vector<std::string>& places) {
			for (const auto& place : places)
			{
				if (!global->rules.try_emplace(CreateID(place.c_str()), &rule).second)
					Console::ConWarn(std::format("There are several docking rules for {}. Only the first one is used.", place));
			}
		};
		for (const auto& rule : global->config.rules)
		{
			add(rule, rule.bases);
			add(rule, rule.gatesAndHoles);
		}
	}

	/**
	 * @brief Finds the rule for something that players can dock at. A base can have several docking rings and planets, so its rule is also used for these.
	 * @param target What they want to dock at.
	 * @return The rule, or null if there is none.
	 */
	static const Rule* FindRule(uint target)
	{
		if (global->rules.empty())
			return nullptr;

		if (const auto rule = global->rules.find(target); rule != global->rules.end())
			return rule->second;

		uint base = 0;
		pub::SpaceObj::GetDockingTarget(target, base);
		const auto rule = global->rules.find(base);
		return rule == global->rules.end() ? nullptr : rule->second;
	}

	/**
	 * @brief Gives a player back what they have paid, if they have not docked yet.
	 * @param client The player.
	 */
	static void ReturnToll(ClientId client)
	{
		const Toll toll = std::exchange(global->tolls[client], {});
		if (!toll.target)
			return;

		Hk::Player::AddCargo(client, toll.item, toll.amount, false);
		PrintUserCmdText(client, std::format(L"You got your {} {} back.", toll.amount, Hk::Message::GetItemName(toll.item)));
	}

	/**
	 * @brief Checks whether the player has what the rule asks for. If that is a toll, it is taken.
	 * @param client The player.
	 * @param rule The rule.
	 * @param target What they want to dock at.
	 * @return True if that is the case.
	 */
	static bool MeetsRule(ClientId client, const Rule& rule, uint target)
	{
		const auto name = Hk::Client::GetCharacterNameByID(client);
		if (name.has_value() && std::ranges::any_of(rule.tags, [&name](const std::wstring& tag) { return name.value().find(tag) != std::wstring::npos; }))
			return true;
		if (rule.item.empty())
			return false;

		const uint item = CreateID(rule.item.c_str());
		if (rule.itemUse == ItemUse::Mount)
			return Hk::Player::HasMounted(client, item);
		if (rule.itemUse == ItemUse::Carry)
			return Hk::Player::CountCargo(client, item) >= rule.amount;

		if (!Hk::Player::TakeCargo(client, item, rule.amount))
			return false;
		global->tolls[client] = {target, item, rule.amount};
		PrintUserCmdText(client, std::format(L"You have paid {} {}.", rule.amount, Hk::Message::GetItemName(item)));
		return true;
	}

	/**
	 * @brief Checks whether a player can dock, and tells them why if not.
	 * @param client The player.
	 * @param target What they want to dock at.
	 * @return True if that is the case.
	 */
	static bool MayDock(ClientId client, uint target)
	{
		if (global->tolls[client].target == target)
			return true; // they have paid already

		ReturnToll(client);
		const Rule* rule = FindRule(target);
		if (!rule || MeetsRule(client, *rule, target))
			return true;

		pub::Player::SendNNMessage(client, pub::GetNicknameId("info_access_denied"));
		const auto message = ReplaceStr(rule->message, L"%amount", std::to_wstring(rule->amount));
		PrintUserCmdText(client, ReplaceStr(message, L"%item", Hk::Message::GetItemName(CreateID(rule->item.c_str()))));
		return false;
	}

	// The type of these events is 0 for docking, and 1 for formations.
	constexpr int DOCKING = 0;

	/**
	 * @brief Called when a player wants to dock.
	 * @param eventType What the player wants.
	 * @param ship The ship.
	 * @param target What they want to dock at.
	 * @param unknown1 Not known.
	 * @param unknown2 Not known.
	 * @param client The player.
	 */
	void RequestEvent(const int& eventType, [[maybe_unused]] const uint& ship, const uint& target, [[maybe_unused]] const uint& unknown1,
	    [[maybe_unused]] const ulong& unknown2, ClientId& client)
	{
		if (eventType == DOCKING && !MayDock(client, target))
			global->returnCode = ReturnCode::SkipAll;
	}

	/**
	 * @brief Called when a player does not want to dock after all.
	 * @param eventType What the player has wanted.
	 * @param ship The ship.
	 * @param target What they have wanted to dock at.
	 * @param unknown Not known.
	 * @param client The player.
	 */
	void RequestCancel(
	    const int& eventType, [[maybe_unused]] const uint& ship, [[maybe_unused]] const uint& target, [[maybe_unused]] const ulong& unknown, ClientId& client)
	{
		if (eventType == DOCKING)
			ReturnToll(client);
	}

	/**
	 * @brief Called when a ship gets permission to dock. This is where ships dock that did not ask for it, for example those who follow the leader of a
	 * formation.
	 * @param ship The ship.
	 * @param target What the ship docks at.
	 * @param dockPortIndex The docking point.
	 * @param response What the base answers.
	 */
	void DockCall(const uint& ship, const uint& target, [[maybe_unused]] const int& dockPortIndex, const DOCK_HOST_RESPONSE& response)
	{
		const auto client = Hk::Client::GetClientIdByShip(ship);
		if (client.has_error())
			return;

		if (response == PROCEED_DOCK && !MayDock(client.value(), target))
			global->returnCode = ReturnCode::SkipAll;
	}

	/**
	 * @brief Forgets that a player has paid. After this they have docked, have died or have left, so they don't get the toll back.
	 * @param client The player.
	 */
	static void ForgetToll(ClientId client)
	{
		global->tolls[client] = {};
	}

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		ForgetToll(client);
	}

	/**
	 * @brief Called when a player has docked.
	 * @param base The base.
	 * @param client The player.
	 */
	void BaseEnter([[maybe_unused]] const uint& base, ClientId& client)
	{
		ForgetToll(client);
	}

	/**
	 * @brief Called when a player has undocked.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void PlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		ForgetToll(client);
	}

	/**
	 * @brief Called when a player begins to jump to another system.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void SystemSwitchOutComplete([[maybe_unused]] const uint& ship, ClientId& client)
	{
		ForgetToll(client);
	}
} // namespace Plugins::DockingRules

using namespace Plugins::DockingRules;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->name("Docking Rules");
	info->shortName("docking_rules");
	info->description("Decides who can use a base, a jump gate or a jump hole. Players need a tag in their name, or an item, or they have to pay a toll.");
	info->settings<Config>();
	info->returnCode(&global->returnCode);
	info->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	info->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	info->emplaceHook(HookedCall::IServerImpl__RequestEvent, &RequestEvent);
	info->emplaceHook(HookedCall::IServerImpl__RequestCancel, &RequestCancel, HookStep::After);
	info->emplaceHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter);
	info->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	info->emplaceHook(HookedCall::IServerImpl__SystemSwitchOutComplete, &SystemSwitchOutComplete);
	info->emplaceHook(HookedCall::IEngine__DockCall, &DockCall);
}
