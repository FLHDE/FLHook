/**
 * @date Feb, 2010
 * @author Cannon (Ported by Nen)
 * @defgroup ShipCustomization Ship Customization
 * @brief
 * Players can change the lights and the engine of their ships at a base.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - lights - Shows the current equipped lights.
 * - lights options [Page Number] - Shows a page of lights that can be swapped to.
 * - lights change <Light Point> <Item> - Swap a light.
 * - engine - Shows the engine, and those that it can be swapped for.
 * - engine change <Number> - Swap the engine.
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
#include "ShipCustomization.h"
#include "refl.hpp"

namespace Plugins::ShipCustomization
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();

		global->bases.clear();
		for (const auto& base : config.bases)
			global->bases.push_back(CreateID(base.c_str()));

		LoadLights(config.lights);
		LoadEngines(config.engines);
		global->config = std::make_unique<Config>(config);
	}

	static bool IsAllowedAt(BaseId base)
	{
		return global->bases.empty() || std::ranges::find(global->bases, base) != global->bases.end();
	}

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

	bool ReplaceItems(ClientId client, const std::vector<ushort>& items, EquipId newItem, uint costOfEach)
	{
		const uint cost = costOfEach * items.size();
		if (const uint cash = Hk::Player::GetCash(client).value(); cash < cost)
		{
			PrintUserCmdText(client, std::format(L"This costs {} credits, but you only have {}.", ToMoneyStr(cost), ToMoneyStr(cash)));
			return false;
		}

		auto& equipment = Players[client].equipDescList.equip;
		for (auto& item : equipment)
		{
			if (std::ranges::find(items, item.get_id()) != items.end())
				item.iArchId = newItem;
		}

		if (const auto result = Hk::Player::SetEquip(client, equipment); result.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(result.error()));
			return false;
		}

		Hk::Player::RemoveCash(client, cost);
		Hk::Player::SaveChar(client);
		return true;
	}

	/** @ingroup ShipCustomization
	 * @brief Hook on BaseEnter. Shows availability messages if configured.
	 */
	void BaseEnter(const uint& baseId, ClientId& client)
	{
		if (!global->config->showIntro || !IsAllowedAt(baseId))
			return;

		for (const auto& line : global->config->introLines)
			PrintUserCmdText(client, line);
	}

	// Client command processing
	const std::vector commands = {
	    PlayerCommand(L"/lights", L"", UserCmdShowLights, L"Lists the lights of your ship."),
	    PlayerCommand(L"/lights options", L"[page]", UserCmdListLights, L"Lists the lights that you can change to, and what a change costs."),
	    PlayerCommand(L"/lights change", L"<number> <light>", UserCmdChangeLights,
	        L"Changes lights of your ship. Type a number that /lights shows, several like 1-2-3, or all. Log out for this to take effect."),
	    PlayerCommand(L"/engine", L"", UserCmdShowEngines, L"Shows the engine of your ship, and those that you can change it to."),
	    PlayerCommand(L"/engine change", L"<number>", UserCmdChangeEngine,
	        L"Changes the engine. The number is the one that /engine shows. Log out for this to take effect."),
	};
} // namespace Plugins::ShipCustomization

using namespace Plugins::ShipCustomization;

REFL_AUTO(type(Lights),
    field(options, AttrPick(GameList::Equipment), AttrHelp("The lights that players can choose. If this is empty, all lights of the game are added.")),
    field(cost, AttrHelp("What it costs to change a light, in credits.")),
    field(perPage, AttrMin {1u}, AttrHelp("How many lights /lights options shows at a time.")));
REFL_AUTO(type(Engines),
    field(groups, AttrColumns("Group", "Engines"), AttrPick(GameList::Equipment),
        AttrHelp("An engine can only be changed to another one of the same group. The names of the groups are only for you.")),
    field(cost, AttrHelp("What it costs to change the engine, in credits.")));
REFL_AUTO(type(Config),
    field(bases, AttrPick(GameList::Bases), AttrHelp("The bases where ships can be changed. If this is empty, it is possible on all of them.")), field(lights),
    field(engines), field(showIntro, AttrHelp("Tells players about it when they dock at such a base.")), field(introLines, AttrHelp("What they are told.")));

DefaultDllMainSettings(LoadSettings);

// Functions to hook
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Ship Customization");
	pi->shortName("ship_customization");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
