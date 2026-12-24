/**
 * @date Feb, 2010
 * @author Cannon (Ported by Nen)
 * @defgroup ShipLights Ship Lights
 * @brief
 * Adds functionality to change the lights on player ships.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - lights show - Shows the current equipped lights.
 * - lights options [Page Number] - Shows a page of lights that can be swapped to.
 * - lights change <Light Point> <Item> - Swap a light.
 *
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *     "bases": ["li01_01_base"],
 *     "cost": 0,
 *     "introMessage1": "Light customization facilities are available here.",
 *     "introMessage2": "Type /lights on your console to see options.",
 *     "lights": ["SmallWhite","LargeGreen"],
 *     "itemsPerPage": 24,
 *     "notifyAvailabilityOnEnter": false
 * }
 * @endcode
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * This plugin has no dependencies.
 */
#include "ShipLights.h"
#include <numeric>
#include "refl.hpp"

namespace Plugins::ShipLights
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @ingroup ShipLights
	 * @brief Makes the nickname of a light easier to read by adding a space before each capital letter, other than in the first two characters.
	 */
	std::wstring GetDisplayName(const std::wstring& light)
	{
		std::wstring name;
		for (size_t i = 0; i < light.size(); i++)
		{
			if (i >= 2 && light[i] >= L'A' && light[i] <= L'Z')
				name += L' ';
			name += light[i];
		}
		return name;
	}

	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();

		if (config.lights.empty())
		{
			for (const auto& lights = DataManager::c()->GetLights(); const auto& [id, light] : lights)
			{
				config.lights.emplace_back(stows(light.nickname));
			}

			// Save to populate it!
			Serializer::SaveToJson(config);
		}

		// Sort into alphabetical order
		std::ranges::sort(config.lights);

		global->config = std::make_unique<Config>(config);

		for (const auto& base : config.bases)
		{
			uint baseIdHash = CreateID(base.c_str());
			global->config->baseIdHashes.emplace_back(baseIdHash);
		}

		for (const auto& light : config.lights)
		{
			uint lightIdHash = CreateID(wstos(light).c_str());
			global->config->lightsHashed.emplace_back(lightIdHash);
		}
	}

	/** @ingroup ShipLights
	 * @brief Hook on BaseEnter. Shows availability messages if configured.
	 */
	void BaseEnter(const uint& baseId, ClientId& client)
	{
		if (!global->config->notifyAvailabilityOnEnter || std::ranges::find(global->config->baseIdHashes, baseId) == global->config->baseIdHashes.end())
		{
			return;
		}

		if (!global->config->introMessage1.empty())
			PrintUserCmdText(client, global->config->introMessage1);

		if (!global->config->introMessage2.empty())
			PrintUserCmdText(client, global->config->introMessage2);
	}

	/** @ingroup ShipLights
	 * @brief Returns a baseId if in a valid base.
	 */
	uint IsInValidBase(ClientId client)
	{
		const auto baseId = Hk::Player::GetCurrentBase(client);
		if (baseId.has_error())
		{
			const std::wstring errorString = Hk::Err::ErrGetText(baseId.error());
			PrintUserCmdText(client, L"ERR:" + errorString);
			return 0;
		}

		if (!global->config->baseIdHashes.empty() && std::ranges::find(global->config->baseIdHashes, baseId.value()) == global->config->baseIdHashes.end())
		{
			PrintUserCmdText(client, L"Light customization is not available at this facility.");
			return 0;
		}

		return baseId.value();
	}

	/// The lights of the ship that can be changed. Their light points are their positions in this list, starting with 1.
	static std::vector<EquipDesc> GetLights(ClientId client)
	{
		std::vector<EquipDesc> lights;
		for (const auto& item : Players[client].equipDescList.equip)
		{
			if (std::ranges::find(global->config->lightsHashed, item.iArchId) != global->config->lightsHashed.end())
				lights.emplace_back(item);
		}

		std::ranges::sort(lights, [](const EquipDesc& a, const EquipDesc& b) { return a.get_hardpoint().value < b.get_hardpoint().value; });
		return lights;
	}

	/** @ingroup ShipLights
	 * @brief Show the setup of the player's ship.
	 */
	void UserCmdShowSetup(ClientId client)
	{
		PrintUserCmdText(client, L"Current light setup:");

		const auto lights = GetLights(client);
		if (lights.empty())
		{
			PrintUserCmdText(client, L"Error: You have no valid hard points that can be changed. ");
			return;
		}

		int itemNumber = 1;
		for (const auto& i : lights)
		{
			const auto& index = std::ranges::find(global->config->lightsHashed, i.iArchId);
			if (index == global->config->lightsHashed.end())
			{
				continue;
			}

			const auto& str = global->config->lights[std::distance(global->config->lightsHashed.begin(), index)];
			PrintUserCmdText(client, std::format(L"|    {}: {}", itemNumber, GetDisplayName(str)));
			itemNumber++;
		}
	}
	/** @ingroup ShipLights
	 * @brief Shows the lights available to be used.
	 */
	void UserCmdListLights(ClientId client, std::optional<uint> page)
	{
		if (global->config->lights.empty())
		{
			PrintUserCmdText(client, L"Error: There are no available options. ");
			return;
		}

		const uint lightsSize = static_cast<int>(global->config->lights.size());

		// Rounded up, because the last page can have fewer items.
		const uint maxPages = (lightsSize + global->config->itemsPerPage - 1) / global->config->itemsPerPage;

		const uint pageNumber = page.value_or(1);
		if (pageNumber == 0 || pageNumber > maxPages)
		{
			PrintUserCmdText(client, std::format(L"Error, invalid page number, the valid page numbers are any integer between 1 and {}", maxPages));
			return;
		}

		PrintUserCmdText(client, std::format(L"Displaying {} items from page {} of {}", global->config->itemsPerPage, pageNumber, maxPages));

		uint j = 0;
		for (uint i = (pageNumber - 1) * global->config->itemsPerPage; (i < lightsSize && j < global->config->itemsPerPage); i++, j++)
		{
			PrintUserCmdText(client, GetDisplayName(global->config->lights[i]));
		}

		if (global->config->cost > 0)
			PrintUserCmdText(client, std::format(L"Each light changed will cost {} credits.", global->config->cost));
	}

	/// Reads one light point, several like 1-2-3, or all.
	static std::vector<uint> ReadLightPoints(const std::wstring& text, uint count)
	{
		if (text == L"all")
		{
			std::vector<uint> all(count);
			std::iota(all.begin(), all.end(), 1);
			return all;
		}

		std::vector<uint> lightPoints;
		for (const auto& number : Split(text + L"-", L'-'))
			lightPoints.emplace_back(ToUInt(number));
		return lightPoints;
	}

	/** @ingroup ShipLights
	 * @brief Change the item on the Slot Id to the specified item.
	 */
	void UserCmdChangeItem(ClientId client, const std::wstring& lightPoints, const Text& item)
	{
		if (!IsInValidBase(client))
			return;

		if (lightPoints != L"all" && lightPoints.find_first_not_of(L"0123456789-") != std::wstring::npos)
		{
			PrintUserCmdText(client,
			    L"Error: Please input an appropriate light point \n"
			    L"Example: 1-2-3 , 1 , or all.");
			return;
		}

		const auto lights = GetLights(client);
		if (lights.empty())
		{
			PrintUserCmdText(client, L"Error: You have no valid hard points that can be changed. ");
			return;
		}

		const std::wstring selectedLight = ReplaceStr<std::wstring>(item, L" ", L"");
		const auto lightId = CreateID(wstos(selectedLight).c_str());
		if (std::ranges::find(global->config->lightsHashed, lightId) == global->config->lightsHashed.end())
		{
			PrintUserCmdText(client, std::format(L"ERR: {} is not a valid option", selectedLight));
			return;
		}

		// All of them are checked before any light is changed, because the player only pays at the end.
		const auto selected = ReadLightPoints(lightPoints, lights.size());
		if (std::ranges::any_of(selected, [&lights](uint number) { return number == 0 || number > lights.size(); }))
		{
			PrintUserCmdText(client, L"Error: Invalid light point");
			return;
		}

		const uint cost = global->config->cost * selected.size();
		if (const uint cash = Hk::Player::GetCash(client).value(); cash < cost)
		{
			PrintUserCmdText(client, std::format(L"This light change require a total {} cash, you only have {} cash.", cost, cash));
			return;
		}

		st6::list<EquipDesc>& eqLst = Players[client].equipDescList.equip;
		for (const uint number : selected)
		{
			const auto light = std::find_if(eqLst.begin(), eqLst.end(), [&](const EquipDesc& eq) { return eq.get_id() == lights[number - 1].get_id(); });
			light->iArchId = lightId;
		}

		if (const auto err = Hk::Player::SetEquip(client, eqLst); err.has_error())
		{
			PrintUserCmdText(client, L"ERR: " + Hk::Err::ErrGetText(err.error()));
			return;
		}

		if (cost != 0)
		{
			const auto err = Hk::Player::RemoveCash(client, cost);
			if (err.has_error())
			{
				PrintUserCmdText(client, L"ERR: " + Hk::Err::ErrGetText(err.error()));
				return;
			}
		}

		Hk::Player::SaveChar(client);
		PrintUserCmdText(client, L"Light(s) successfully changed, when you are finished with all your changes, log off for them to take effect. ");
	}

	// Client command processing
	const std::vector commands = {
	    PlayerCommand(L"/lights show", L"", UserCmdShowSetup, L"Shows the lights of your ship."),
	    PlayerCommand(L"/lights options", L"[page]", UserCmdListLights, L"Lists the lights that you can change to, and what a change costs."),
	    PlayerCommand(L"/lights change", L"<light point> <light>", UserCmdChangeItem,
	        L"Changes lights of your ship. The light point is a number from \"/lights show\", several like 1-2-3, or all. Log off for the change to take "
	        L"effect."),
	};
} // namespace Plugins::ShipLights

using namespace Plugins::ShipLights;

REFL_AUTO(type(Config), field(lights, AttrPick(GameList::Equipment), AttrHelp("The lights that players can choose.")),
    field(cost, AttrHelp("What it costs to change a light, in credits.")),
    field(bases, AttrPick(GameList::Bases), AttrHelp("The bases where lights can be changed.")),
    field(introMessage1, AttrHelp("The first line that players see on such a base.")),
    field(introMessage2, AttrHelp("The second line that players see on such a base.")),
    field(notifyAvailabilityOnEnter, AttrHelp("Whether players see these lines.")), field(itemsPerPage, AttrHelp("How many lights are shown on one page.")));
DefaultDllMainSettings(LoadSettings);

// Functions to hook
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Ship Lights");
	pi->shortName("ship_lights");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
