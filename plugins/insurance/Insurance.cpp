// Players pay a deposit when they undock, and get their ship repaired and refilled for it at the next base. After the insurance of Freelancer: Sirius Revival.

#include "Insurance.hpp"

namespace Plugins::Insurance
{
	const auto global = std::make_unique<Global>();

	/** @brief The names of the values in the file of the character. */
	constexpr auto COVER = L"insurance.cover";
	constexpr auto DEPOSIT = L"insurance.deposit";

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
	}

	/**
	 * @brief Finds out where an insured item is stored.
	 * @param index The number of the item.
	 * @return The name of the value in the file of the character.
	 */
	static std::wstring GetPlaceOfItem(size_t index)
	{
		return std::format(L"insurance.item{}", index);
	}

	/**
	 * @brief Finds out what a player has insured.
	 * @param client The player.
	 * @return What they have chosen, or the default.
	 */
	static Cover GetCover(ClientId client)
	{
		return magic_enum::enum_cast<Cover>(ToNarrow(Hk::Ini::GetCharacterIniString(client, COVER))).value_or(global->config.defaultCover);
	}

	/**
	 * @brief Finds the contract of a player who is in space.
	 * @param client The player.
	 * @return The contract, or nothing if there is none.
	 */
	static std::optional<Contract> LoadContract(ClientId client)
	{
		if (Hk::Ini::GetCharacterIniString(client, DEPOSIT).empty())
			return std::nullopt;

		Contract contract {Hk::Ini::GetCharacterIniUint(client, DEPOSIT)};
		for (size_t index = 0;; index++)
		{
			const auto text = Hk::Ini::GetCharacterIniString(client, GetPlaceOfItem(index));
			if (text.empty())
				return contract;
			contract.items.emplace_back(ToUInt(GetParam(text, ' ', 0)), ToInt(GetParam(text, ' ', 1)), ToNarrow(GetParam(text, ' ', 2)));
		}
	}

	/**
	 * @brief Stores a contract together with the credits of the player, so that nobody can lose or double something if the server crashes.
	 * @param client The player.
	 * @param contract The contract.
	 */
	static void StoreContract(ClientId client, const Contract& contract)
	{
		Hk::Ini::SetCharacterIni(client, DEPOSIT, std::to_wstring(contract.deposit));
		for (size_t index = 0; index < contract.items.size(); index++)
		{
			const auto& item = contract.items[index];
			Hk::Ini::SetCharacterIni(client, GetPlaceOfItem(index), std::format(L"{} {} {}", item.archId, item.count, ToWide(item.hardpoint)));
		}
	}

	/**
	 * @brief Removes the contract of a player.
	 * @param client The player.
	 * @param contract The contract.
	 */
	static void EndContract(ClientId client, const Contract& contract)
	{
		Hk::Ini::SetCharacterIni(client, DEPOSIT, L"");
		for (size_t index = 0; index < contract.items.size(); index++)
			Hk::Ini::SetCharacterIni(client, GetPlaceOfItem(index), L"");
	}

	/**
	 * @brief Checks whether something is a piece of equipment that can be shot off, and that players choose themselves.
	 * @param type The kind of item.
	 * @return True if that is the case.
	 */
	static bool IsEquipment(Archetype::AClassType type)
	{
		using enum Archetype::AClassType;
		return type == SHIELD_GENERATOR || type == THRUSTER || type == LAUNCHER || type == GUN || type == MINE_DROPPER || type == COUNTER_MEASURE_DROPPER;
	}

	/**
	 * @brief Checks whether something is used up in a fight.
	 * @param type The kind of item.
	 * @return True if that is the case.
	 */
	static bool IsConsumable(Archetype::AClassType type)
	{
		using enum Archetype::AClassType;
		return type == MINE || type == MUNITION || type == COUNTER_MEASURE || type == SHIELD_BATTERY || type == REPAIR_KIT;
	}

	/**
	 * @brief Finds the price of an item.
	 * @param archId The item.
	 * @return The price in credits.
	 */
	static float GetPrice(uint archId)
	{
		const GoodInfo* good = GoodList_get()->find_by_archetype(archId);
		return good ? good->fPrice : 0;
	}

	/**
	 * @brief Calculates what a contract would be for the ship of a player as it is now.
	 * @param client The player.
	 * @return The contract. The deposit is enough if everything has to be replaced.
	 */
	static Contract PrepareContract(ClientId client)
	{
		const Cover cover = GetCover(client);
		// This has what it costs to replace the equipment, because it is the same as repairing it
		Contract contract {cover == Cover::None ? 0 : Hk::Player::GetRepairCost(client, true)};

		std::map<uint, int> consumables;
		for (const auto& item : Players[client].equipDescList.equip)
		{
			const auto* equipment = Archetype::GetEquipment(item.iArchId);
			if (!equipment || item.bMission || !GoodList_get()->find_by_archetype(item.iArchId))
				continue;

			// What costs nothing belongs to the ship and can't be bought, so nobody should lose it forever
			const bool hasEquipment = cover == Cover::Equipment || cover == Cover::All || GetPrice(item.iArchId) == 0;
			const auto type = equipment->get_class_type();
			if (item.bMounted && IsEquipment(type) && hasEquipment)
				contract.items.emplace_back(item.iArchId, 1, item.szHardPoint.value);
			else if (!item.bMounted && IsConsumable(type) && (cover == Cover::Consumables || cover == Cover::All))
				consumables[item.iArchId] += item.iCount;
		}

		for (const auto& [archId, count] : consumables)
		{
			contract.deposit += static_cast<uint>(GetPrice(archId)) * count;
			contract.items.emplace_back(archId, count);
		}
		return contract;
	}

	/**
	 * @brief Mounts a piece of equipment again if it is gone.
	 * @param client The player.
	 * @param item The piece of equipment.
	 * @return What it costs in credits.
	 */
	static uint RestoreEquipment(ClientId client, const InsuredItem& item)
	{
		const auto isThere = [&item](const EquipDesc& other) {
			return other.bMounted && item.hardpoint == other.szHardPoint.value;
		};
		const auto& equipment = Players[client].equipDescList.equip;
		if (std::find_if(equipment.begin(), equipment.end(), isThere) != equipment.end())
			return 0;

		Hk::Player::AddEquip(client, Arch2Good(item.archId), item.hardpoint);
		return static_cast<uint>(GetPrice(item.archId) / 3);
	}

	/**
	 * @brief Refills ammo and other things that were used up, as far as there is room for them.
	 * @param client The player.
	 * @param item What the player had.
	 * @return What it costs in credits.
	 */
	static uint RestoreConsumable(ClientId client, const InsuredItem& item)
	{
		int missing = item.count - Hk::Player::CountCargo(client, item.archId);
		int remainingHoldSize = 0;
		if (missing <= 0 || Hk::Player::EnumCargo(client, remainingHoldSize).has_error())
			return 0;

		if (const float volume = Archetype::GetEquipment(item.archId)->fVolume; volume > 0)
			missing = std::min(missing, static_cast<int>(static_cast<float>(remainingHoldSize) / volume));
		if (missing <= 0 || Hk::Player::AddCargo(client, Arch2Good(item.archId), missing, false).has_error())
			return 0;
		return static_cast<uint>(GetPrice(item.archId)) * missing;
	}

	/**
	 * @brief Describes what is insured.
	 * @param cover What the player has chosen.
	 * @return The text.
	 */
	static std::wstring Describe(Cover cover)
	{
		switch (cover)
		{
			case Cover::Equipment:
				return L"Your ship and its equipment are insured.";
			case Cover::Consumables:
				return L"Your ship, ammo, nanobots and shield batteries are insured.";
			case Cover::All:
				return L"Your ship, equipment, ammo, nanobots and shield batteries are insured.";
			default:
				return L"Your ship is not insured.";
		}
	}

	/**
	 * @brief Called after a player has undocked. Takes the deposit.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void AfterPlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		if (LoadContract(client)) // they have left the server in space, and come back now
			return;

		const Contract contract = PrepareContract(client);
		if (contract.deposit)
		{
			const auto deposit = ToMoneyStr(contract.deposit);
			if (!Hk::Player::CanPay(client, contract.deposit))
			{
				PrintUserCmdText(client, Describe(Cover::None));
				return;
			}
			Hk::Player::RemoveCash(client, contract.deposit);
			PrintUserCmdText(client, std::format(L"Your ship is insured. You get the deposit of {} credits back when you dock.", deposit));
		}
		if (contract.deposit || !contract.items.empty())
			StoreContract(client, contract);
	}

	/**
	 * @brief Called after a player has docked, or has died and is at a base again. Repairs and refills the ship, and pays back what is left of the deposit.
	 * @param baseId The base.
	 * @param client The player.
	 */
	void AfterBaseEnter([[maybe_unused]] const uint& baseId, ClientId& client)
	{
		const auto contract = LoadContract(client);
		if (!contract)
			return;

		EndContract(client, *contract);
		uint cost = 0;
		if (contract->deposit)
		{
			cost = Hk::Player::GetRepairCost(client);
			Hk::Player::RepairShip(client);
		}
		for (const auto& item : contract->items)
		{
			if (Archetype::GetEquipment(item.archId)) // a mod can have removed it since then
				cost += item.hardpoint.empty() ? RestoreConsumable(client, item) : RestoreEquipment(client, item);
		}

		if (!contract->deposit)
			return;
		cost = std::min(cost, contract->deposit); // some bases want more for repairs
		const auto rest = ToMoneyStr(contract->deposit - cost);
		Hk::Player::AddCash(client, contract->deposit - cost);
		PrintUserCmdText(client,
		    cost ? std::format(L"The insurance has restored your ship for {} credits. You get {} back.", ToMoneyStr(cost), rest)
		         : std::format(L"The insurance pays back your deposit of {} credits.", rest));
	}

	/**
	 * @brief The command /insurance: chooses what is insured, or shows it.
	 * @param client The player.
	 * @param cover What should be insured.
	 */
	void UserCmdInsurance(ClientId client, std::optional<Cover> cover)
	{
		if (Hk::Player::GetCurrentBase(client).has_error())
		{
			const auto contract = LoadContract(client);
			const uint deposit = contract ? contract->deposit : 0;
			PrintUserCmdText(
			    client, deposit ? std::format(L"{} The deposit is {} credits.", Describe(GetCover(client)), ToMoneyStr(deposit)) : Describe(Cover::None));
			if (cover)
				PrintUserCmdText(client, L"You can only change it at a base.");
			return;
		}

		if (cover)
			Hk::Ini::SetCharacterIni(client, COVER, ToWide(std::string(magic_enum::enum_name(*cover))));
		PrintUserCmdText(client, Describe(GetCover(client)));
		if (const uint deposit = PrepareContract(client).deposit)
			PrintUserCmdText(client, std::format(L"The deposit is {} credits when you undock. You get back what is not needed.", ToMoneyStr(deposit)));
	}

	const std::vector commands = {
	    PlayerCommand(L"/insurance", L"[none/equipment/consumables/all]", UserCmdInsurance,
	        L"Chooses what you get back at the next base if you lose it: equipment such as guns, consumables such as ammo and nanobots, or both. The ship is "
	        L"repaired with each of them. /insurance alone shows what is insured."),
	};
} // namespace Plugins::Insurance

using namespace Plugins::Insurance;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	using enum HookedCall;
	using enum HookStep;

	info->SetName("Insurance");
	info->SetShortName("insurance");
	info->SetDescription(
	    "Players pay a deposit when they undock. At the next base, their ship is repaired and lost equipment and ammo are replaced for it, also "
	    "after they have died. They get the rest back.");
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetReturnCode(&global->returnCode);
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(IServerImpl__PlayerLaunch, &AfterPlayerLaunch, After);
	info->AddHook(IServerImpl__BaseEnter, &AfterBaseEnter, After);
}
