#include "Autobuy.hpp"

namespace Plugins::Autobuy
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief What the command can switch on or off. */
	enum class Item
	{
		Missiles,
		Torps,
		Mines,
		Shells,
		CD,
		CM,
		BB,
		Repairs,
		All,
	};

	/** @brief Something that a player can have bought. */
	struct Setting
	{
		Item item;
		std::wstring label;
		bool AutobuyInfo::* isOn;

		/**
		 * @brief The name in the character file.
		 * @return For example "autobuy.missiles".
		 */
		std::wstring GetIniName() const { return L"autobuy." + ToLower(ToWide(std::string(magic_enum::enum_name(item)))); }
	};

	const std::vector<Setting> settings = {
	    {Item::Missiles, L"Missiles", &AutobuyInfo::missiles},
	    {Item::Mines, L"Mines", &AutobuyInfo::mines},
	    {Item::Shells, L"Shells", &AutobuyInfo::shells},
	    {Item::Torps, L"Torpedos", &AutobuyInfo::torpedoes},
	    {Item::CD, L"Cruise Disruptors", &AutobuyInfo::cruiseDisruptors},
	    {Item::CM, L"Countermeasures", &AutobuyInfo::countermeasures},
	    {Item::BB, L"Nanobots/Shield Batteries", &AutobuyInfo::botsAndBatteries},
	    {Item::Repairs, L"Repairs", &AutobuyInfo::repairs},
	};

	/** @brief Ammo that a player can have bought. */
	struct AmmoType
	{
		EquipmentType launcher;
		std::wstring description;
		bool AutobuyInfo::* isOn;
	};

	const std::vector<AmmoType> ammoTypes = {
	    {EquipmentType::Mine, L"Mines", &AutobuyInfo::mines},
	    {EquipmentType::Countermeasure, L"Countermeasures", &AutobuyInfo::countermeasures},
	    {EquipmentType::Torpedo, L"Torpedoes", &AutobuyInfo::torpedoes},
	    {EquipmentType::CruiseDisruptor, L"Cruise Disrupters", &AutobuyInfo::cruiseDisruptors},
	    {EquipmentType::Missile, L"Missiles", &AutobuyInfo::missiles},
	    {EquipmentType::Gun, L"Shells", &AutobuyInfo::shells},
	};

	/**
	 * @brief Reads from the character file what a player wants to buy.
	 * @param client The player.
	 */
	void LoadPlayerAutobuy(ClientId& client)
	{
		AutobuyInfo playerAutobuyInfo {};
		for (const auto& setting : settings)
			playerAutobuyInfo.*setting.isOn = Hk::Ini::GetCharacterIniBool(client, setting.GetIniName());
		global->autobuyInfo[client] = playerAutobuyInfo;
	}

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->autobuyInfo.erase(client);
	}

	/**
	 * @brief Counts how many of an item are in the cargo hold.
	 * @param cargoList The cargo.
	 * @param itemArchetypeId The item.
	 * @return The number.
	 */
	int PlayerGetAmmoCount(const std::list<CargoInfo>& cargoList, uint itemArchetypeId)
	{
		if (auto foundCargo = std::ranges::find_if(cargoList, [itemArchetypeId](const CargoInfo& cargo) { return cargo.archId == itemArchetypeId; });
		    foundCargo != cargoList.end())
		{
			return foundCargo->count;
		}

		return 0;
	}

	/**
	 * @brief Calculates what it costs to repair the hull.
	 * @param client The player.
	 * @return The price in credits.
	 */
	static uint GetHullRepairCost(ClientId client)
	{
		// If there is no error with finding the base the correct repair cost can be calculated
		auto baseCost = 0.33;
		if (const auto base = Hk::Player::GetCurrentBase(client); base.has_value())
			baseCost = BaseDataList_get()->get_base_data(base.value())->get_ship_repair_cost();

		return static_cast<uint>((1 - Players[client].fRelativeHealth) * Archetype::GetShip(Players[client].shipArchetype)->fHitPoints * baseCost);
	}

	/**
	 * @brief Calculates what it costs to repair the equipment.
	 * @param client The player.
	 * @return The price in credits.
	 */
	static uint GetEquipmentRepairCost(ClientId client)
	{
		uint cost = 0;
		for (const auto& item : Players[client].equipDescList.equip)
		{
			if (!item.bMounted || item.fHealth == 1)
				continue;

			if (const GoodInfo* info = GoodList_get()->find_by_archetype(item.iArchId))
				cost += static_cast<uint>(info->fPrice * (1.0f - item.fHealth) / 3);
		}
		return cost;
	}

	/**
	 * @brief Repairs the equipment.
	 * @param client The player.
	 */
	static void RepairEquipment(ClientId client)
	{
		auto& equip = Players[client].equipDescList.equip;

		bool isDamaged = false;
		st6::vector<EquipDesc> repairedItems;
		for (auto& item : equip)
		{
			if (item.bMounted && item.fHealth != 1)
			{
				isDamaged = true;
				item.fHealth = 1.0f;
			}
			repairedItems.push_back(item);
		}

		if (!isDamaged)
			return;

		if (&equip != &Players[client].lShadowEquipDescList.equip)
			Players[client].lShadowEquipDescList.equip = equip;

		hookClient->Send_FLPACKET_SERVER_SETEQUIPMENT(client, repairedItems);
	}

	/**
	 * @brief Repairs the parts of the ship, for example its wings.
	 * @param client The player.
	 */
	static void RepairCollisionGroups(ClientId client)
	{
		auto& playerCollision = Players[client].collisionGroupDesc.data;
		if (playerCollision.empty())
			return;

		st6::list<XCollision> collisionGroups;
		for (auto& group : playerCollision)
		{
			group.health = 1.0f;
			collisionGroups.push_back({group.id, group.health});
		}
		hookClient->Send_FLPACKET_SERVER_SETCOLLISIONGROUPS(client, collisionGroups);
	}

	/**
	 * @brief Repairs the ship if the player can pay for it.
	 * @param client The player.
	 */
	void HandleRepairs(ClientId& client)
	{
		const uint repairCost = GetHullRepairCost(client) + GetEquipmentRepairCost(client);

		if (Hk::Player::GetCash(client).value_or(0) < repairCost)
		{
			PrintUserCmdText(client, L"Autobuy: you don't have enough credits to repair your ship.");
			return;
		}

		if (repairCost)
		{
			PrintUserCmdText(client, std::format(L"Autobuy: repaired your ship for {} credits.", ToMoneyStr(repairCost)));
			Hk::Player::RemoveCash(client, repairCost);
		}

		RepairEquipment(client);
		RepairCollisionGroups(client);

		if (Players[client].fRelativeHealth < 1.0f)
		{
			Players[client].fRelativeHealth = 1.0f;
			hookClient->Send_FLPACKET_SERVER_SETHULLSTATUS(client, 1.0f);
		}
	}

	/**
	 * @brief Finds what a player wants to buy, and reads it from the character file if necessary.
	 * @param client The player.
	 * @return The choices of the player.
	 */
	AutobuyInfo& LoadAutobuyInfo(ClientId client)
	{
		if (!global->autobuyInfo.contains(client))
		{
			LoadPlayerAutobuy(client);
		}

		return global->autobuyInfo[client];
	}

	/**
	 * @brief Adds what is missing of an item to the shopping list.
	 * @param cart The shopping list.
	 * @param cargo The cargo of the player.
	 * @param archId The item.
	 * @param limit How many the player should have.
	 * @param description What the player is told about it.
	 */
	static void AddToCart(std::list<AutobuyCartItem>& cart, const std::list<CargoInfo>& cargo, uint archId, int limit, const std::wstring& description)
	{
		if (const int missing = limit - PlayerGetAmmoCount(cargo, archId); missing > 0)
			cart.push_back({archId, static_cast<uint>(missing), description});
	}

	/**
	 * @brief Lists what the player wants to have refilled, whether the base sells it or not.
	 * @param client The player.
	 * @param clientInfo The choices of the player.
	 * @param cargo The cargo of the player.
	 * @return The shopping list.
	 */
	static std::list<AutobuyCartItem> FillCart(ClientId client, const AutobuyInfo& clientInfo, const std::list<CargoInfo>& cargo)
	{
		std::list<AutobuyCartItem> cart;

		if (clientInfo.botsAndBatteries)
		{
			const Archetype::Ship* ship = Archetype::GetShip(Players[client].shipArchetype);
			uint nanobotsId = 0;
			pub::GetGoodID(nanobotsId, global->config.nanobot.c_str());
			uint shieldBatteriesId = 0;
			pub::GetGoodID(shieldBatteriesId, global->config.shieldBattery.c_str());

			AddToCart(cart, cargo, nanobotsId, ship->iMaxNanobots, L"Nanobots");
			AddToCart(cart, cargo, shieldBatteriesId, ship->iMaxShieldBats, L"Shield Batteries");
		}

		std::set<uint> ammoIds; // a ship can have several launchers with the same ammo
		for (const auto& item : cargo)
		{
			if (!item.isMounted)
				continue;

			Archetype::Equipment* equipment = Archetype::GetEquipment(item.archId);
			const auto ammoType = std::ranges::find(ammoTypes, Hk::Client::GetEqType(equipment), &AmmoType::launcher);
			if (ammoType == ammoTypes.end() || !(clientInfo.*ammoType->isOn))
				continue;

			const uint ammoId = static_cast<Archetype::Launcher*>(equipment)->iProjectileArchId;
			if (!ammoIds.insert(ammoId).second)
				continue;

			const auto limit = global->ammoLimits.find(Arch2Good(ammoId));
			AddToCart(cart, cargo, ammoId, limit == global->ammoLimits.end() ? MAX_PLAYER_AMMO : limit->second, ammoType->description);
		}

		return cart;
	}

	/**
	 * @brief Checks whether the base sells an item, and the player has the reputation to buy it.
	 * @param client The player.
	 * @param base The base.
	 * @param archId The item.
	 * @return True if that is the case.
	 */
	static bool CanBuy(ClientId client, const BaseInfo& base, uint archId)
	{
		const auto available = std::ranges::find_if(base.marketMisc, [archId](const auto& good) { return good.archId == archId; });
		if (available == base.marketMisc.end())
			return false;

		const auto faction = Hk::Solar::GetAffiliation(base.objectId);
		if (faction.has_error()) // nobody owns the base, so it sells to everybody
			return true;

		const auto reputation = Hk::Player::GetRep(client, faction.value());
		return reputation.has_value() && reputation.value() >= available->reputation;
	}

	/**
	 * @brief Buys an item, or as much of it as there is room for.
	 * @param client The player.
	 * @param base The base.
	 * @param item The item.
	 * @param cash The credits of the player. What it costs is subtracted.
	 * @param remainingHoldSize The space in the cargo hold. What it needs is subtracted.
	 */
	static void Buy(ClientId client, const BaseInfo& base, AutobuyCartItem& item, uint& cash, int& remainingHoldSize)
	{
		if (!item.count || !Arch2Good(item.archId) || !CanBuy(client, base, item.archId))
			return;

		const auto price = Hk::Solar::GetCommodityPrice(base.baseId, item.archId);
		if (price.has_error())
			return;

		const float volume = Archetype::GetEquipment(item.archId)->fVolume;
		if (static_cast<float>(remainingHoldSize) < std::ceil(volume * static_cast<float>(item.count))) // never the case if the volume is 0
		{
			item.count = static_cast<uint>(static_cast<float>(remainingHoldSize) / volume);
			if (!item.count)
			{
				PrintUserCmdText(client, std::format(L"Autobuy: there is no room for {}.", item.description));
				return;
			}
		}

		const uint cost = static_cast<uint>(price.value()) * item.count;
		if (cash < cost)
		{
			PrintUserCmdText(client, std::format(L"Autobuy: you don't have enough credits for {}.", item.description));
			return;
		}

		Hk::Player::RemoveCash(client, cost);
		cash -= cost;
		remainingHoldSize -= static_cast<int>(std::ceil(volume * static_cast<float>(item.count)));

		Hk::Player::AddCargo(client, item.archId, item.count, false);

		PrintUserCmdText(client, std::format(L"Autobuy: bought {} {} for {} credits.", item.count, item.description, ToMoneyStr(cost)));
	}

	/**
	 * @brief Buys everything when a player docks.
	 * @param baseId The base.
	 * @param client The player.
	 */
	void OnBaseEnter(BaseId& baseId, ClientId& client)
	{
		const AutobuyInfo& clientInfo = LoadAutobuyInfo(client);

		int remainingHoldSize = 0;
		const auto cargo = Hk::Player::EnumCargo(client, remainingHoldSize);
		if (cargo.has_error())
			return;

		auto cart = FillCart(client, clientInfo, cargo.value());

		if (clientInfo.repairs)
			HandleRepairs(client);

		const auto& allBases = CoreGlobals::GetConst()->allBases;
		const auto base = std::ranges::find(allBases, baseId, &BaseInfo::baseId);
		if (base == allBases.end())
			return;

		const auto playerCash = Hk::Player::GetCash(client);
		if (playerCash.has_error())
			return;

		uint cash = playerCash.value();
		for (auto& item : cart)
			Buy(client, *base, item, cash, remainingHoldSize);

		Hk::Player::SaveChar(client);
	}

	/**
	 * @brief Tells a player what is bought.
	 * @param client The player.
	 */
	static void ShowSettings(ClientId client)
	{
		const AutobuyInfo& autobuyInfo = LoadAutobuyInfo(client);
		for (const auto& setting : settings)
			PrintUserCmdText(client, std::format(L"{}: {}", setting.label, autobuyInfo.*setting.isOn ? L"On" : L"Off"));
	}

	/**
	 * @brief The command /autobuy: without arguments it shows what is on.
	 * @param client The player.
	 * @param item What should be bought.
	 * @param enable Whether it should be bought.
	 */
	void UserCmdAutobuy(ClientId client, std::optional<Item> item, std::optional<bool> enable)
	{
		if (!item)
		{
			ShowSettings(client);
			return;
		}
		if (!enable)
		{
			PrintUserCmdText(client, L"Type on or off after it, for example /autobuy missiles on.");
			return;
		}

		AutobuyInfo& autobuyInfo = LoadAutobuyInfo(client);
		for (const auto& setting : settings)
		{
			if (item != Item::All && item != setting.item)
				continue;

			autobuyInfo.*setting.isOn = *enable;
			Hk::Ini::SetCharacterIni(client, setting.GetIniName(), *enable ? L"true" : L"false");
		}

		Hk::Player::SaveChar(client);
		ShowSettings(client);
	}

	const std::vector commands = {
	    PlayerCommand(L"/autobuy", L"[missiles/torps/mines/shells/cd/cm/bb/repairs/all] [on/off]", UserCmdAutobuy,
	        L"Sets what is bought automatically when you dock: missiles, torpedos, mines, shells and other ammo, cruise disruptors (cd), countermeasures (cm), "
	        L"nanobots and shield batteries (bb), repairs, or all of these. /autobuy alone shows what is on."),
	};

	/**
	 * @brief Finds the files that say how much ammo a ship can carry.
	 * @return The paths.
	 */
	static std::vector<std::string> GetEquipmentFiles()
	{
		INI_Reader ini;
		if (!ini.open("freelancer.ini", false))
			return {};

		std::vector<std::string> files;
		std::string folder = "..\\data";
		while (ini.read_header())
		{
			const bool isData = ini.is_header("Data");
			while (ini.read_value())
			{
				if (ini.is_value("data path"))
					folder = ini.get_value_string();
				else if (isData && ini.is_value("equipment"))
					files.emplace_back(ini.get_value_string());
			}
		}
		ini.close();

		for (auto& file : files)
			file.insert(0, folder + "\\");
		return files;
	}

	/**
	 * @brief Reads from a file how much ammo a ship can carry.
	 * @param path The path of the file.
	 */
	static void ReadAmmoLimits(const std::string& path)
	{
		INI_Reader ini;
		if (!ini.open(path.c_str(), false))
		{
			Console::ConErr(std::format("Unable to read how much ammo ships can carry from {}", path));
			return;
		}

		while (ini.read_header())
		{
			if (!ini.is_header("Munition"))
				continue;

			uint item = 0;
			std::optional<int> limit;
			while (ini.read_value())
			{
				if (ini.is_value("nickname"))
					item = CreateID(ini.get_value_string(0));
				else if (ini.is_value("ammo_limit"))
					limit = ini.get_value_int(0);
			}
			if (limit)
				global->ammoLimits.emplace(item, *limit);
		}
		ini.close();
	}

	/** @brief Reads the settings, and how much ammo ships can carry. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();

		global->ammoLimits.clear();
		for (const auto& file : GetEquipmentFiles())
			ReadAmmoLimits(file);
	}
} // namespace Plugins::Autobuy

using namespace Plugins::Autobuy;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Autobuy");
	info->SetShortName("autobuy");
	info->SetDescription("Buys ammo, nanobots, shield batteries and repairs when a player docks. Each player chooses what they want to have bought.");
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetReturnCode(&global->returnCode);
	info->AddHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	info->AddHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	info->AddHook(HookedCall::FLHook__LoadCharacterSettings, &LoadPlayerAutobuy, HookStep::After);
	info->AddHook(HookedCall::IServerImpl__BaseEnter, &OnBaseEnter, HookStep::After);
}
