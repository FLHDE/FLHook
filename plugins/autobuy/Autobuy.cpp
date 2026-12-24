/**
 * @date Unknown
 * @author unknown (Ported by Aingar 2023)
 * @defgroup Autobuy Autobuy
 * @brief
 * The "Autobuy" plugin allows players to set up automatic purchases of various munition/consumable type items.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - autobuy [missiles/torps/mines/shells/cd/cm/bb/repairs/all] [on/off] - enables or disables autobuy feature for selected munition types on this
 * character. Without them, it lists the status.
 *
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * None
 */

// Includes
#include "Autobuy.h"

namespace Plugins::Autobuy
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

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

	struct Setting
	{
		Item item;
		std::wstring label;
		bool AutobuyInfo::* isOn;

		//! The name in the character file, e.g. "autobuy.missiles".
		std::wstring GetIniName() const { return L"autobuy." + ToLower(stows(std::string(magic_enum::enum_name(item)))); }
	};

	const std::vector<Setting> settings = {
	    {Item::Missiles, L"Missiles", &AutobuyInfo::missiles},
	    {Item::Mines, L"Mines", &AutobuyInfo::mines},
	    {Item::Shells, L"Shells", &AutobuyInfo::shells},
	    {Item::Torps, L"Torpedos", &AutobuyInfo::torps},
	    {Item::CD, L"Cruise Disruptors", &AutobuyInfo::cd},
	    {Item::CM, L"Countermeasures", &AutobuyInfo::cm},
	    {Item::BB, L"Nanobots/Shield Batteries", &AutobuyInfo::bb},
	    {Item::Repairs, L"Repairs", &AutobuyInfo::repairs},
	};

	struct AmmoType
	{
		EquipmentType launcher;
		std::wstring description;
		bool AutobuyInfo::* isOn;
	};

	const std::vector<AmmoType> ammoTypes = {
	    {ET_MINE, L"Mines", &AutobuyInfo::mines},
	    {ET_CM, L"Countermeasures", &AutobuyInfo::cm},
	    {ET_TORPEDO, L"Torpedoes", &AutobuyInfo::torps},
	    {ET_CD, L"Cruise Disrupters", &AutobuyInfo::cd},
	    {ET_MISSILE, L"Missiles", &AutobuyInfo::missiles},
	    {ET_GUN, L"Shells", &AutobuyInfo::shells},
	};

	void LoadPlayerAutobuy(ClientId client)
	{
		AutobuyInfo playerAutobuyInfo {};
		for (const auto& setting : settings)
			playerAutobuyInfo.*setting.isOn = Hk::Ini::GetCharacterIniBool(client, setting.GetIniName());
		global->autobuyInfo[client] = playerAutobuyInfo;
	}

	void ClearClientInfo(ClientId& client)
	{
		global->autobuyInfo.erase(client);
	}

	int PlayerGetAmmoCount(const std::list<CARGO_INFO>& cargoList, uint itemArchId)
	{
		if (auto foundCargo = std::ranges::find_if(cargoList, [itemArchId](const CARGO_INFO& cargo) { return cargo.iArchId == itemArchId; });
		    foundCargo != cargoList.end())
		{
			return foundCargo->iCount;
		}

		return 0;
	}

	static uint GetHullRepairCost(ClientId client)
	{
		// If there is no error with finding the base the correct repair cost can be calculated
		auto baseCost = 0.33;
		if (const auto base = Hk::Player::GetCurrentBase(client); base.has_value())
			baseCost = BaseDataList_get()->get_base_data(base.value())->get_ship_repair_cost();

		return static_cast<uint>((1 - Players[client].fRelativeHealth) * Archetype::GetShip(Players[client].shipArchetype)->fHitPoints * baseCost);
	}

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

	static void RepairEquipment(ClientId client)
	{
		auto& equip = Players[client].equipDescList.equip;

		bool isDamaged = false;
		st6::vector<EquipDesc> eqVector;
		for (auto& item : equip)
		{
			if (item.bMounted && item.fHealth != 1)
			{
				isDamaged = true;
				item.fHealth = 1.0f;
			}
			eqVector.push_back(item);
		}

		if (!isDamaged)
			return;

		if (&equip != &Players[client].lShadowEquipDescList.equip)
			Players[client].lShadowEquipDescList.equip = equip;

		HookClient->Send_FLPACKET_SERVER_SETEQUIPMENT(client, eqVector);
	}

	static void RepairCollisionGroups(ClientId client)
	{
		auto& playerCollision = Players[client].collisionGroupDesc.data;
		if (playerCollision.empty())
			return;

		st6::list<XCollision> componentList;
		for (auto& colGrp : playerCollision)
		{
			auto* newColGrp = reinterpret_cast<XCollision*>(colGrp.data);
			newColGrp->componentHP = 1.0f;
			componentList.push_back(*newColGrp);
		}
		HookClient->Send_FLPACKET_SERVER_SETCOLLISIONGROUPS(client, componentList);
	}

	void handleRepairs(ClientId& client)
	{
		const uint repairCost = GetHullRepairCost(client) + GetEquipmentRepairCost(client);

		if (Hk::Player::GetCash(client).value() < repairCost)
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
			HookClient->Send_FLPACKET_SERVER_SETHULLSTATUS(client, 1.0f);
		}
	}

	AutobuyInfo& LoadAutobuyInfo(ClientId client)
	{
		if (!global->autobuyInfo.contains(client))
		{
			LoadPlayerAutobuy(client);
		}

		return global->autobuyInfo[client];
	}

	static void AddToCart(std::list<AutobuyCartItem>& cart, const std::list<CARGO_INFO>& cargo, uint archId, int limit, const std::wstring& description)
	{
		if (const int missing = limit - PlayerGetAmmoCount(cargo, archId); missing > 0)
			cart.push_back({archId, static_cast<uint>(missing), description});
	}

	/// What the player wants to have refilled, whether the base sells it or not
	static std::list<AutobuyCartItem> FillCart(ClientId client, const AutobuyInfo& clientInfo, const std::list<CARGO_INFO>& cargo)
	{
		std::list<AutobuyCartItem> cart;

		if (clientInfo.bb)
		{
			const Archetype::Ship* ship = Archetype::GetShip(Players[client].shipArchetype);
			uint nanobotsId = 0;
			pub::GetGoodID(nanobotsId, global->config->nanobot.c_str());
			uint shieldBatsId = 0;
			pub::GetGoodID(shieldBatsId, global->config->shieldBattery.c_str());

			AddToCart(cart, cargo, nanobotsId, ship->iMaxNanobots, L"Nanobots");
			AddToCart(cart, cargo, shieldBatsId, ship->iMaxShieldBats, L"Shield Batteries");
		}

		std::set<uint> ammoIds; // a ship can have several launchers with the same ammo
		for (const auto& item : cargo)
		{
			if (!item.bMounted)
				continue;

			Archetype::Equipment* equipment = Archetype::GetEquipment(item.iArchId);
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

	/// Whether the base has the item, and the player has the reputation to buy it
	static bool CanBuy(ClientId client, const BaseInfo& base, uint archId)
	{
		const auto available = std::ranges::find_if(base.lstMarketMisc, [archId](const auto& good) { return good.iArchId == archId; });
		if (available == base.lstMarketMisc.end())
			return false;

		const auto baseRep = Hk::Solar::GetAffiliation(base.iObjectId);
		if (baseRep.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(baseRep.error()));
			return false;
		}

		const auto playerRep = Hk::Player::GetRep(client, baseRep.value());
		if (playerRep.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(playerRep.error()));
			return false;
		}

		return playerRep.value() >= available->fRep;
	}

	/// Buys the item, or as much of it as there is room for.
	static void Buy(ClientId client, const BaseInfo& base, AutobuyCartItem& item, uint& cash, int& remHoldSize)
	{
		if (!item.count || !Arch2Good(item.archId) || !CanBuy(client, base, item.archId))
			return;

		const auto price = Hk::Solar::GetCommodityPrice(base.baseId, item.archId);
		if (price.has_error())
			return;

		const float volume = Archetype::GetEquipment(item.archId)->fVolume;
		if (static_cast<float>(remHoldSize) < std::ceil(volume * static_cast<float>(item.count))) // never the case if the volume is 0
		{
			item.count = static_cast<uint>(static_cast<float>(remHoldSize) / volume);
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
		remHoldSize -= static_cast<int>(std::ceil(volume * static_cast<float>(item.count)));

		// add the item, dont use addcargo for performance/bug reasons
		// assume we only mount multicount goods (missiles, ammo, bots
		Hk::Player::AddCargo(client, item.archId, item.count, false);

		PrintUserCmdText(client, std::format(L"Autobuy: bought {} {} for {} credits.", item.count, item.description, ToMoneyStr(cost)));
	}

	void OnBaseEnter(BaseId& baseId, ClientId& client)
	{
		const AutobuyInfo& clientInfo = LoadAutobuyInfo(client);

		int remHoldSize = 0;
		const auto cargo = Hk::Player::EnumCargo(client, remHoldSize);
		if (cargo.has_error())
			return;

		auto cart = FillCart(client, clientInfo, cargo.value());

		if (clientInfo.repairs)
			handleRepairs(client);

		const auto& allBases = CoreGlobals::c()->allBases;
		const auto base = std::ranges::find(allBases, baseId, &BaseInfo::baseId);
		if (base == allBases.end())
			return;

		const auto playerCash = Hk::Player::GetCash(client);
		if (playerCash.has_error())
			return;

		uint cash = playerCash.value();
		for (auto& item : cart)
			Buy(client, *base, item, cash, remHoldSize);

		Hk::Player::SaveChar(client);
	}

	static void ShowSettings(ClientId client)
	{
		const AutobuyInfo& autobuyInfo = LoadAutobuyInfo(client);
		for (const auto& setting : settings)
			PrintUserCmdText(client, std::format(L"{}: {}", setting.label, autobuyInfo.*setting.isOn ? L"On" : L"Off"));
	}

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

	// Define usable chat commands here
	const std::vector commands = {
	    PlayerCommand(L"/autobuy", L"[missiles/torps/mines/shells/cd/cm/bb/repairs/all] [on/off]", UserCmdAutobuy,
	        L"Sets what is bought automatically when you dock: missiles, torpedos, mines, shells and other ammo, cruise disruptors (cd), countermeasures (cm), "
	        L"nanobots and shield batteries (bb), repairs, or all of these. /autobuy alone shows what is on."),
	};

	//! The files that say how much ammo a ship can carry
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

	// Load Settings
	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();
		global->config = std::make_unique<Config>(config);

		global->ammoLimits.clear();
		for (const auto& file : GetEquipmentFiles())
			ReadAmmoLimits(file);
	}
} // namespace Plugins::Autobuy

using namespace Plugins::Autobuy;

REFL_AUTO(type(Config), field(nanobot, AttrPick(GameList::Goods), AttrHelp("What is bought as nanobots.")),
    field(shieldBattery, AttrPick(GameList::Goods), AttrHelp("What is bought as shield batteries.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Autobuy");
	pi->shortName("autobuy");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__BaseEnter, &OnBaseEnter, HookStep::After);
}
