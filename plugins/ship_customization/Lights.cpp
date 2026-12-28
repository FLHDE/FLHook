#include "ShipCustomization.hpp"

#include <set>

namespace Plugins::ShipCustomization
{
	/**
	 * @brief Makes the nickname of a light easier to read by adding a space before each capital letter, other than in the first two characters.
	 * @param light The nickname.
	 * @return The readable name.
	 */
	static std::wstring GetDisplayName(const std::wstring& light)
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

	/** @brief Prepares the settings of the lights. */
	void LoadLights(Lights& lights)
	{
		if (lights.options.empty())
		{
			for (const auto& [id, light] : DataManager::GetConst()->GetLights())
				lights.options.emplace_back(ToWide(light.nickname));
		}
		std::ranges::sort(lights.options);

		global->lights.clear();
		for (const auto& light : lights.options)
			global->lights.push_back(CreateID(ToNarrow(light).c_str()));
	}

	/**
	 * @brief Finds the lights of the ship that can be changed. Their light points are their positions in this list, starting with 1.
	 * @param client The player.
	 * @return The lights.
	 */
	static std::vector<EquipDesc> GetLights(ClientId client)
	{
		std::vector<EquipDesc> lights;
		for (const auto& item : Players[client].equipDescList.equip)
		{
			if (std::ranges::find(global->lights, item.iArchId) != global->lights.end())
				lights.emplace_back(item);
		}

		std::ranges::sort(lights, [](const EquipDesc& a, const EquipDesc& b) { return a.get_hardpoint().value < b.get_hardpoint().value; });
		return lights;
	}

	/** @brief The command /lights: lists the lights of the ship. */
	void UserCmdShowLights(ClientId client)
	{
		const auto lights = GetLights(client);
		if (lights.empty())
		{
			PrintUserCmdText(client, L"Your ship has no lights that can be changed.");
			return;
		}

		uint lightPoint = 1;
		for (const auto& light : lights)
		{
			const auto index = std::ranges::find(global->lights, light.iArchId) - global->lights.begin();
			PrintUserCmdText(client, std::format(L"{} = {}", lightPoint++, GetDisplayName(global->config.lights.options[index])));
		}
	}

	/** @brief The command /lights options: lists what players can choose. */
	void UserCmdListLights(ClientId client, std::optional<uint> page)
	{
		const auto& [options, cost, perPage] = global->config.lights;
		if (options.empty())
		{
			PrintUserCmdText(client, L"There are no lights that you could choose.");
			return;
		}

		// Rounded up, because the last page can have fewer items.
		const uint pages = (options.size() + perPage - 1) / perPage;
		const uint pageNumber = page.value_or(1);
		if (pageNumber == 0 || pageNumber > pages)
		{
			PrintUserCmdText(client, std::format(L"There is no page {}. The last one is {}.", pageNumber, pages));
			return;
		}

		PrintUserCmdText(client, std::format(L"Lights (page {} of {}):", pageNumber, pages));
		for (size_t i = (pageNumber - 1) * perPage; i < options.size() && i < pageNumber * perPage; i++)
			PrintUserCmdText(client, GetDisplayName(options[i]));

		if (cost > 0)
			PrintUserCmdText(client, std::format(L"Changing a light costs {} credits.", ToMoneyStr(cost)));
	}

	/** @brief The command /lights change: changes lights of the ship. */
	void UserCmdChangeLights(ClientId client, const std::wstring& lightPoints, const Text& light)
	{
		if (!CanChangeShip(client))
			return;

		const bool all = lightPoints == L"all";
		if (!all && lightPoints.find_first_not_of(L"0123456789-") != std::wstring::npos)
		{
			PrintUserCmdText(client, L"Type the number of a light, several like 1-2-3, or all.");
			return;
		}

		const auto lights = GetLights(client);
		if (lights.empty())
		{
			PrintUserCmdText(client, L"Your ship has no lights that can be changed.");
			return;
		}

		const auto lightId = CreateID(ToNarrow(ReplaceStr<std::wstring>(light, L" ", L"")).c_str());
		if (std::ranges::find(global->lights, lightId) == global->lights.end())
		{
			PrintUserCmdText(client, std::format(L"There is no light {}. Type /lights options to see them all.", light));
			return;
		}

		std::set<uint> selected;
		if (!all)
		{
			for (const auto& number : Split(lightPoints + L"-", L'-'))
				selected.insert(ToUInt(number));
		}

		if (std::ranges::any_of(selected, [&lights](uint number) { return number == 0 || number > lights.size(); }))
		{
			PrintUserCmdText(client, std::format(L"Your ship only has the lights 1 to {}.", lights.size()));
			return;
		}

		std::vector<ushort> items;
		for (uint i = 0; i < lights.size(); i++)
		{
			if (all || selected.contains(i + 1))
				items.push_back(lights[i].get_id());
		}

		if (ReplaceItems(client, items, lightId, global->config.lights.cost))
			PrintUserCmdText(client, L"The lights are changed. Log out for this to take effect.");
	}
} // namespace Plugins::ShipCustomization
