/**
 * @date Dec, 2026
 * @author Based on build by ||KOS||Acid
 * @defgroup Crafting Crafting
 * @brief
 * The Crafting plugin lets players turn cargo into equipment, ammo or other cargo.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - craft - Lists what can be made, and what is needed for it.
 * - craft <number> [count] - Makes the item with this number from the list.
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

#include "Crafting.h"

namespace Plugins::Crafting
{
	const auto global = std::make_unique<Global>();

	//! Returns true if the item exists in the game and can be in a cargo hold
	static bool IsGood(const std::string& item)
	{
		const uint id = CreateID(item.c_str());
		return Archetype::GetEquipment(id) && GoodList::find_by_id(id);
	}

	/** @ingroup Crafting
	 * @brief Loads the settings. The items are only known after the server has started.
	 */
	void LoadSettingsAfterStartup()
	{
		const auto config = Serializer::JsonToObject<Config>();

		global->products.clear();
		for (const auto& [item, recipe] : config.recipes)
		{
			// Without this, players could make as much as they want
			if (recipe.amount <= 0 || recipe.parts.empty() || std::ranges::any_of(recipe.parts, [](const auto& part) { return part.second <= 0; }))
			{
				Console::ConErr(std::format("The recipe for {} is left out, because it needs parts, and all amounts have to be at least 1.", item));
				continue;
			}

			if (!IsGood(item) || !std::ranges::all_of(recipe.parts, [](const auto& part) { return IsGood(part.first); }))
			{
				Console::ConErr(std::format("The recipe for {} is left out, because the item or one of its parts doesn't exist.", item));
				continue;
			}

			Product product {CreateID(item.c_str()), recipe.amount, {}};
			for (const auto& [part, amount] : recipe.parts)
				product.parts.emplace_back(CreateID(part.c_str()), amount);
			global->products.push_back(std::move(product));
		}
	}

	/** @ingroup Crafting
	 * @brief How many times a player can make something with what they have in their cargo hold.
	 */
	static int CountPossible(ClientId client, const Product& product)
	{
		int possible = std::numeric_limits<int>::max();
		for (const auto& [part, amount] : product.parts)
			possible = std::min(possible, Hk::Player::CountCargo(client, part) / amount);
		return possible;
	}

	static void ListProducts(ClientId client)
	{
		if (global->products.empty())
			PrintUserCmdText(client, L"There is nothing that you can make.");

		int number = 0;
		for (const auto& product : global->products)
		{
			std::wstring parts;
			for (const auto& [part, amount] : product.parts)
				parts += std::format(L"{}{} {}", parts.empty() ? L"" : L", ", amount, Hk::Message::GetItemName(part));

			number++;
			PrintUserCmdText(client,
			    std::format(L"{}) {} {} from {}. You can make this {} times.",
			        number,
			        product.amount,
			        Hk::Message::GetItemName(product.item),
			        parts,
			        CountPossible(client, product)));
		}
	}

	/** @ingroup Crafting
	 * @brief Returns true if there is enough space on the ship for what is made, after its parts are gone. If not, the player is told why.
	 */
	static bool HasSpace(ClientId client, const Product& product, int64 count)
	{
		const int64 amount = product.amount * count;
		if (const int64 limit = Hk::Player::GetCargoLimit(client, product.item); amount > limit - Hk::Player::CountCargo(client, product.item))
		{
			PrintUserCmdText(client, std::format(L"Your ship can only carry {} of this item.", limit));
			return false;
		}

		int remainingHoldSize = 0;
		Hk::Player::EnumCargo(client, remainingHoldSize);
		float needed = Archetype::GetEquipment(product.item)->fVolume * static_cast<float>(amount);
		for (const auto& [part, partAmount] : product.parts)
			needed -= Archetype::GetEquipment(part)->fVolume * static_cast<float>(partAmount * count);

		if (needed > static_cast<float>(remainingHoldSize))
		{
			PrintUserCmdText(client, L"There is not enough space in your cargo hold.");
			return false;
		}
		return true;
	}

	void UserCmdCraft(ClientId client, std::optional<uint> number, std::optional<uint> count)
	{
		if (!number)
		{
			ListProducts(client);
			return;
		}

		if (*number == 0 || *number > global->products.size())
		{
			PrintUserCmdText(client, L"There is no such item. Type /craft to see what you can make.");
			return;
		}

		const uint times = count.value_or(1);
		if (times == 0)
		{
			PrintUserCmdText(client, L"The count has to be at least 1.");
			return;
		}

		// The parts could be in the offer of the player
		if (ClientInfo[client].iTradePartner)
		{
			PrintUserCmdText(client, L"You can't make anything while you are trading.");
			return;
		}

		const auto& product = global->products[*number - 1];
		const int possible = CountPossible(client, product);
		if (times > static_cast<uint>(possible))
		{
			PrintUserCmdText(client, std::format(L"You don't have the parts for this. You can make it {} times.", possible));
			return;
		}

		if (!HasSpace(client, product, times))
			return;

		for (const auto& [part, amount] : product.parts)
			Hk::Player::TakeCargo(client, part, amount * static_cast<int>(times));

		const int amount = product.amount * static_cast<int>(times);
		Hk::Player::AddCargo(client, product.item, amount, false);
		Hk::Player::SaveChar(client);
		PrintUserCmdText(client, std::format(L"You have made {} {}.", amount, Hk::Message::GetItemName(product.item)));
	}

	const std::vector commands = {
	    PlayerCommand(L"/craft", L"[number] [count]", UserCmdCraft,
	        L"Makes an item from your cargo. The number is the one in the list that /craft shows. The count is how often you make it, 1 if you leave it out."),
	};
} // namespace Plugins::Crafting

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::Crafting;

REFL_AUTO(type(Recipe), field(parts, AttrPick(GameList::Goods), AttrColumns("Part", "Amount"), AttrHelp("What is taken from the cargo hold of the player.")),
    field(amount, AttrMin {1}, AttrHelp("How many of the item the player gets for these parts.")));
REFL_AUTO(type(Config), field(recipes, AttrPick(GameList::Goods), AttrColumns("Item"), AttrHelp("What players can make with /craft, and from what.")));

DefaultDllMainSettings(LoadSettingsAfterStartup);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Crafting");
	pi->shortName("crafting");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IServerImpl__Startup, &LoadSettingsAfterStartup, HookStep::After);
}
