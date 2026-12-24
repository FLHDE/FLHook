/**
 * @date Dec, 2026
 * @author Based on DockRestrict and docktag by ||KOS||Acid
 * @defgroup DockingRules Docking Rules
 * @brief
 * The Docking Rules plugin decides who can use a base, a jump gate or a jump hole. Players need a tag in their name, or an item that is mounted, in their
 * cargo hold, or that they pay as a toll.
 *
 * @paragraph cmds Player Commands
 * None
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

#include "DockingRules.h"

namespace Plugins::DockingRules
{
	const auto global = std::make_unique<Global>();

	//! Load settings from json file
	void LoadSettings()
	{
		global->config = std::make_unique<Config>(Serializer::JsonToObject<Config>());

		global->rules.clear();
		const auto add = [](const Rule& rule, const std::vector<std::string>& places) {
			for (const auto& place : places)
			{
				if (!global->rules.try_emplace(CreateID(place.c_str()), &rule).second)
					Console::ConWarn(std::format("There are several docking rules for {}. Only the first one is used.", place));
			}
		};
		for (const auto& rule : global->config->rules)
		{
			add(rule, rule.bases);
			add(rule, rule.gatesAndHoles);
		}
	}

	/** @ingroup DockingRules
	 * @brief Returns the rule for something that players can dock at, or nullptr if there is none. A base can have several docking rings and moors.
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

	/** @ingroup DockingRules
	 * @brief Gives a player back what they have paid, if they have not docked yet.
	 */
	static void ReturnToll(ClientId client)
	{
		const Toll toll = std::exchange(global->tolls[client], {});
		if (!toll.target)
			return;

		Hk::Player::AddCargo(client, toll.item, toll.amount, false);
		PrintUserCmdText(client, std::format(L"You got your {} {} back.", toll.amount, Hk::Message::GetItemName(toll.item)));
	}

	/** @ingroup DockingRules
	 * @brief Returns true if the player has what the rule asks for. If that is a toll, it is taken.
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

	/** @ingroup DockingRules
	 * @brief Returns true if a player can dock. If not, they are told why.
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

	//! The type of these events is 0 for docking, and 1 for formations.
	constexpr int DOCKING = 0;

	/** @ingroup DockingRules
	 * @brief Hook on RequestEvent, when a player wants to dock.
	 */
	void RequestEvent(const int& eventType, [[maybe_unused]] const uint& ship, const uint& target, [[maybe_unused]] const uint& unknown1,
	    [[maybe_unused]] const ulong& unknown2, ClientId& client)
	{
		if (eventType == DOCKING && !MayDock(client, target))
			global->returnCode = ReturnCode::SkipAll;
	}

	/** @ingroup DockingRules
	 * @brief Hook on RequestCancel, when a player does not want to dock after all.
	 */
	void RequestCancel(
	    const int& eventType, [[maybe_unused]] const uint& ship, [[maybe_unused]] const uint& target, [[maybe_unused]] const ulong& unknown, ClientId& client)
	{
		if (eventType == DOCKING)
			ReturnToll(client);
	}

	/** @ingroup DockingRules
	 * @brief Hook on DockCall. This is where ships dock that did not ask for it, for example those who follow the leader of a formation.
	 */
	void DockCall(const uint& ship, const uint& target, [[maybe_unused]] const int& dockPortIndex, const DOCK_HOST_RESPONSE& response)
	{
		const auto client = Hk::Client::GetClientIdByShip(ship);
		if (client.has_error())
			return;

		if (response == PROCEED_DOCK && !MayDock(client.value(), target))
			global->returnCode = ReturnCode::SkipAll;
		else if (response == DOCK)
			global->tolls[client.value()] = {}; // it is too late to turn back
	}

	/** @ingroup DockingRules
	 * @brief After this, a player has docked, has died or has left, so that they don't get the toll back.
	 */
	static void ForgetToll(ClientId client)
	{
		global->tolls[client] = {};
	}

	void ClearClientInfo(ClientId& client)
	{
		ForgetToll(client);
	}

	void BaseEnter([[maybe_unused]] const uint& base, ClientId& client)
	{
		ForgetToll(client);
	}

	void PlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		ForgetToll(client);
	}

	void SystemSwitchOutComplete([[maybe_unused]] const uint& ship, ClientId& client)
	{
		ForgetToll(client);
	}
} // namespace Plugins::DockingRules

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::DockingRules;

REFL_AUTO(type(Rule), field(bases, AttrPick(GameList::Bases), AttrHelp("The rule is for all ways to dock at these bases.")),
    field(gatesAndHoles, AttrPick(GameList::Jumps), AttrHelp("The rule is for these jump gates and jump holes.")),
    field(tags, AttrHelp("Players with one of these in their name can always dock, for example [LN]. Small and large letters matter.")),
    field(item, AttrPick(GameList::Goods), AttrHelp("Players without a tag need this item. If it is empty, only players with a tag can dock.")),
    field(itemUse, AttrName("Players have to"), AttrHelp("What players have to do with the item. If they pay it, it is gone after docking.")),
    field(amount, AttrMin {1}, AttrHelp("How many of the item players have to carry or pay.")),
    field(message, AttrHelp("What the others are told. %amount and %item are replaced.")));
REFL_AUTO(type(Config), field(rules, AttrHelp("Who can use which bases, gates and holes. Everything that is in no rule is open to everyone.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Docking Rules");
	pi->shortName("docking_rules");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__RequestEvent, &RequestEvent);
	pi->emplaceHook(HookedCall::IServerImpl__RequestCancel, &RequestCancel, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	pi->emplaceHook(HookedCall::IServerImpl__SystemSwitchOutComplete, &SystemSwitchOutComplete);
	pi->emplaceHook(HookedCall::IEngine__DockCall, &DockCall);
}
