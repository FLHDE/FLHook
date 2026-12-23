/**
 * @date Unknown
 * @author unknown (Ported by Aingar 2023)
 * @defgroup Autobuy Autobuy
 * @brief
 * The "Autobuy" plugin allows players to set up automatic purchases of various munition/consumable type items.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - autobuy info - Lists status of autobuy features for this character.
 * - autobuy <missiles/torps/mines/shells/cd/cm/bb/repairs/all> <on/off> - enables or disables autobuy feature for selected munition types on this character.
 *
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *     "nanobot_nickname": "ge_s_repair_01";
 *     "shield_battery_nickname": "ge_s_battery_01";
 * }
 * @endcode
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

	void handleRepairs(ClientId& client)
	{
		auto base = Hk::Player::GetCurrentBase(client);

		// If there is no error with finding the base the correct repair cost can be calculated
		auto baseCost = 0.33;
		if (base.has_value())
		{
			baseCost = BaseDataList_get()->get_base_data(base.value())->get_ship_repair_cost();
		}
		auto repairCost = static_cast<uint>((1 - Players[client].fRelativeHealth) * Archetype::GetShip(Players[client].shipArchetype)->fHitPoints * baseCost);

		std::set<short> eqToFix;

		for (const auto& item : Players[client].equipDescList.equip)
		{
			if (!item.bMounted || item.fHealth == 1)
				continue;

			const GoodInfo* info = GoodList_get()->find_by_archetype(item.iArchId);
			if (!info)
				continue;

			repairCost += static_cast<uint>(info->fPrice * (1.0f - item.fHealth) / 3);
			eqToFix.insert(item.sId);
		}

		if (uint playerCash = Hk::Player::GetCash(client).value(); playerCash < repairCost)
		{
			PrintUserCmdText(client, L"Insufficient Cash");
			return;
		}

		if (repairCost)
		{
			PrintUserCmdText(client, std::format(L"Auto-Buy: Ship repair costed {}$", repairCost));
			Hk::Player::RemoveCash(client, repairCost);
		}

		if (!eqToFix.empty())
		{
			for (auto& item : Players[client].equipDescList.equip)
			{
				if (eqToFix.contains(item.sId))
					item.fHealth = 1.0f;
			}

			auto& equip = Players[client].equipDescList.equip;

			if (&equip != &Players[client].lShadowEquipDescList.equip)
				Players[client].lShadowEquipDescList.equip = equip;

			st6::vector<EquipDesc> eqVector;
			for (auto& eq : equip)
			{
				if (eq.bMounted)
					eq.fHealth = 1.0f;
				eqVector.push_back(eq);
			}

			HookClient->Send_FLPACKET_SERVER_SETEQUIPMENT(client, eqVector);
		}

		if (auto& playerCollision = Players[client].collisionGroupDesc.data; !playerCollision.empty())
		{
			st6::list<XCollision> componentList;
			for (auto& colGrp : playerCollision)
			{
				auto* newColGrp = reinterpret_cast<XCollision*>(colGrp.data);
				newColGrp->componentHP = 1.0f;
				componentList.push_back(*newColGrp);
			}
			HookClient->Send_FLPACKET_SERVER_SETCOLLISIONGROUPS(client, componentList);
		}

		if (Players[client].fRelativeHealth < 1.0f)
		{
			Players[client].fRelativeHealth = 1.0f;
			HookClient->Send_FLPACKET_SERVER_SETHULLSTATUS(client, 1.0f);
		}
	}

	void AddEquipToCart(const Archetype::Launcher* launcher, const std::list<CARGO_INFO>& cargo, std::list<AutobuyCartItem>& cart, AutobuyCartItem& item,
		const std::wstring_view& desc)
	{
		item.archId = launcher->iProjectileArchId;
		uint itemId = Arch2Good(item.archId);
		if (global->ammoLimits.contains(Arch2Good(item.archId)))
		{
			item.count = global->ammoLimits[itemId] - PlayerGetAmmoCount(cargo, item.archId);
		}
		else
		{
			item.count = MAX_PLAYER_AMMO - PlayerGetAmmoCount(cargo, item.archId);
		}

		item.description = desc;
		cart.emplace_back(item);
	}

	AutobuyInfo& LoadAutobuyInfo(ClientId client)
	{
		if (!global->autobuyInfo.contains(client))
		{
			LoadPlayerAutobuy(client);
		}

		return global->autobuyInfo[client];
	}

	void OnBaseEnter(BaseId& baseId, ClientId& client)
	{
		const AutobuyInfo& clientInfo = LoadAutobuyInfo(client);

		Archetype::Ship const* ship = Archetype::GetShip(Players[client].shipArchetype);

		// player cargo
		int remHoldSize;
		const auto cargo = Hk::Player::EnumCargo(client, remHoldSize);
		if (cargo.has_error())
		{
			return;
		}

		// shopping cart
		std::list<AutobuyCartItem> cartList;

		if (clientInfo.bb)
		{
			// shield bats & nanobots

			uint nanobotsId;
			pub::GetGoodID(nanobotsId, global->config->nanobot_nickname.c_str());
			uint shieldBatsId;
			pub::GetGoodID(shieldBatsId, global->config->shield_battery_nickname.c_str());
			bool nanobotsFound = false;
			bool shieldBattsFound = false;
			for (auto& item : cargo.value())
			{
				AutobuyCartItem aci;
				if (item.iArchId == nanobotsId)
				{
					aci.archId = nanobotsId;
					aci.count = ship->iMaxNanobots - item.iCount;
					aci.description = L"Nanobots";
					cartList.push_back(aci);
					nanobotsFound = true;
				}
				else if (item.iArchId == shieldBatsId)
				{
					aci.archId = shieldBatsId;
					aci.count = ship->iMaxShieldBats - item.iCount;
					aci.description = L"Shield Batteries";
					cartList.push_back(aci);
					shieldBattsFound = true;
				}
			}

			if (!nanobotsFound)
			{ // no nanos found -> add all
				AutobuyCartItem aci;
				aci.archId = nanobotsId;
				aci.count = ship->iMaxNanobots;
				aci.description = L"Nanobots";
				cartList.push_back(aci);
			}

			if (!shieldBattsFound)
			{ // no batts found -> add all
				AutobuyCartItem aci;
				aci.archId = shieldBatsId;
				aci.count = ship->iMaxShieldBats;
				aci.description = L"Shield Batteries";
				cartList.push_back(aci);
			}
		}

		if (clientInfo.cd || clientInfo.cm || clientInfo.mines || clientInfo.missiles || clientInfo.torps || clientInfo.shells)
		{
			// add mounted equip to a new list and eliminate double equipment(such
			// as 2x lancer etc)
			std::list<CARGO_INFO> mountedList;
			for (auto& item : cargo.value())
			{
				if (!item.bMounted)
					continue;

				bool found = false;
				for (const auto& mounted : mountedList)
				{
					if (mounted.iArchId == item.iArchId)
					{
						found = true;
						break;
					}
				}

				if (!found)
					mountedList.push_back(item);
			}

			// check mounted equip
			for (const auto& mounted : mountedList)
			{
				AutobuyCartItem aci;
				Archetype::Equipment* eq = Archetype::GetEquipment(mounted.iArchId);
				auto eqType = Hk::Client::GetEqType(eq);

				switch (eqType)
				{
					case ET_MINE: {
						if (clientInfo.mines)
							AddEquipToCart(static_cast<Archetype::Launcher*>(eq), cargo.value(), cartList, aci, L"Mines");

						break;
					}
					case ET_CM: {
						if (clientInfo.cm)
							AddEquipToCart(static_cast<Archetype::Launcher*>(eq), cargo.value(), cartList, aci, L"Countermeasures");

						break;
					}
					case ET_TORPEDO: {
						if (clientInfo.torps)
							AddEquipToCart(static_cast<Archetype::Launcher*>(eq), cargo.value(), cartList, aci, L"Torpedoes");

						break;
					}
					case ET_CD: {
						if (clientInfo.cd)
							AddEquipToCart(static_cast<Archetype::Launcher*>(eq), cargo.value(), cartList, aci, L"Cruise Disrupters");

						break;
					}
					case ET_MISSILE: {
						if (clientInfo.missiles)
							AddEquipToCart(static_cast<Archetype::Launcher*>(eq), cargo.value(), cartList, aci, L"Missiles");

						break;
					}
					case ET_GUN: {
						if (clientInfo.shells)
							AddEquipToCart(static_cast<Archetype::Launcher*>(eq), cargo.value(), cartList, aci, L"Shells");

						break;
					}

					default:
						break;
				}
			}
		}

		if (clientInfo.repairs)
		{
			handleRepairs(client);
		}

		// search base in base-info list
		BaseInfo const* bi = nullptr;

		if (auto foundBase = std::ranges::find_if(CoreGlobals::c()->allBases, [baseId](const BaseInfo& base) { return base.baseId == baseId; });
			foundBase != CoreGlobals::c()->allBases.end())
		{
			bi = std::to_address(foundBase);
		}

		if (!bi)
			return; // base not found

		const auto cashErr = Hk::Player::GetCash(client);
		if (cashErr.has_error())
		{
			return;
		}

		auto cash = cashErr.value();

		for (auto& buy : cartList)
		{
			if (!buy.count || !Arch2Good(buy.archId))
				continue;

			// check if good is available and if player has the neccessary rep
			bool goodAvailable = false;
			for (const auto& available : bi->lstMarketMisc)
			{
				if (available.iArchId == buy.archId)
				{
					auto baseRep = Hk::Solar::GetAffiliation(bi->iObjectId);
					if (baseRep.has_error())
					{
						PrintUserCmdText(client, Hk::Err::ErrGetText(baseRep.error()));
						break;
					}

					const auto playerRep = Hk::Player::GetRep(client, baseRep.value());
					if (playerRep.has_error())
					{
						PrintUserCmdText(client, Hk::Err::ErrGetText(playerRep.error()));
						break;
					}

					// good rep, allowed to buy
					if (playerRep.value() >= available.fRep)
						goodAvailable = true;
					break;
				}
			}

			if (!goodAvailable)
				continue; // base does not sell this item or bad rep
			auto goodPrice = Hk::Solar::GetCommodityPrice(baseId, buy.archId);
			if (goodPrice.has_error())
				continue; // good not available

			const Archetype::Equipment* eq = Archetype::GetEquipment(buy.archId);
			// will always fail for fVolume == 0, no need to worry about potential div by 0
			if (static_cast<float>(remHoldSize) < std::ceil(eq->fVolume * static_cast<float>(buy.count)))
			{
				// round to the nearest possible
				auto newCount = static_cast<uint>(static_cast<float>(remHoldSize) / eq->fVolume);
				if (!newCount)
				{
					PrintUserCmdText(client, std::format(L"Auto-Buy({}): FAILED! Insufficient Cargo Space", buy.description));
					continue;
				}
				else
					buy.count = newCount;
			}

			if (uint uCost = (static_cast<uint>(goodPrice.value()) * buy.count); cash < uCost)
				PrintUserCmdText(client, std::format(L"Auto-Buy({}): FAILED! Insufficient Credits", buy.description));
			else
			{
				Hk::Player::RemoveCash(client, uCost);
				remHoldSize -= ((int)eq->fVolume * buy.count);

				// add the item, dont use addcargo for performance/bug reasons
				// assume we only mount multicount goods (missiles, ammo, bots
				Hk::Player::AddCargo(client, buy.archId, buy.count, false);

				PrintUserCmdText(client, std::format(L"Auto-Buy({}): Bought {} unit(s), cost: {}$", buy.description, buy.count, ToMoneyStr(uCost)));
			}
		}
		Hk::Player::SaveChar(client);
	}

	void UserCmdAutobuyInfo(ClientId client)
	{
		const AutobuyInfo& autobuyInfo = LoadAutobuyInfo(client);
		for (const auto& setting : settings)
			PrintUserCmdText(client, std::format(L"{}: {}", setting.label, autobuyInfo.*setting.isOn ? L"On" : L"Off"));
	}

	void UserCmdAutobuy(ClientId client, Item item, bool enable)
	{
		AutobuyInfo& autobuyInfo = LoadAutobuyInfo(client);
		for (const auto& setting : settings)
		{
			if (item != Item::All && item != setting.item)
				continue;

			autobuyInfo.*setting.isOn = enable;
			Hk::Ini::SetCharacterIni(client, setting.GetIniName(), enable ? L"true" : L"false");
		}

		Hk::Player::SaveChar(client);
		PrintUserCmdText(client, L"OK");
	}

	// Define usable chat commands here
	const std::vector commands = {
	    PlayerCommand(L"/autobuy info", L"", UserCmdAutobuyInfo, L"Shows what is bought automatically when you dock."),
	    PlayerCommand(L"/autobuy", L"<missiles/torps/mines/shells/cd/cm/bb/repairs/all> <on/off>", UserCmdAutobuy,
	        L"Sets what is bought automatically when you dock: missiles, torpedos, mines, shells and other ammo, cruise disruptors (cd), countermeasures (cm), "
	        L"nanobots and shield batteries (bb), repairs, or all of these."),
	};

	// Load Settings
	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();
		global->config = std::make_unique<Config>(config);

		// Get ammo limits
		for (const auto& iniPath : global->config->ammoIniPaths)
		{
			INI_Reader ini;
			if (!ini.open(iniPath.c_str(), false))
			{
				Console::ConErr(std::format("Was unable to read ammo limits from the following file: {}", iniPath));
				return;
			}

			while (ini.read_header())
			{
				if (ini.is_header("Munition"))
				{
					uint itemname = 0;
					int itemlimit = 0;
					bool valid = false;

					while (ini.read_value())
					{
						if (ini.is_value("nickname"))
						{
							itemname = CreateID(ini.get_value_string(0));
						}
						else if (ini.is_value("ammo_limit"))
						{
							valid = true;
							itemlimit = ini.get_value_int(0);
						}
					}

					if (valid)
					{
						global->ammoLimits.insert(std::pair<uint, int>(itemname, itemlimit));
					}
				}
			}
		}
	}
} // namespace Plugins::Autobuy

using namespace Plugins::Autobuy;

REFL_AUTO(type(Config), field(nanobot_nickname), field(shield_battery_nickname), field(ammoIniPaths))

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Autobuy");
	pi->shortName("autobuy");
	pi->mayUnload(true);
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__BaseEnter, &OnBaseEnter, HookStep::After);
}