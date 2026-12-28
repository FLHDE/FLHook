// After the cloaking devices of Freelancer: Sirius Revival by Skotty, and the plugin Cloak by Cannon that FLHook had until 2023.

#include "Cloak.hpp"

#include <sstream>

namespace Plugins::Cloak
{
	const auto global = std::make_unique<Global>();

	static PatchList patches;

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Equipment
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Finds something that is mounted on the ship of a player.
	 * @param client The player.
	 * @param archetype What it is.
	 * @return The item, or null if there is none.
	 */
	static const EquipDesc* FindMounted(ClientId client, uint archetype)
	{
		for (const auto& item : Players[client].equipDescList.equip)
		{
			if (item.bMounted && item.iArchId == archetype)
				return &item;
		}
		return nullptr;
	}

	/**
	 * @brief Checks whether a player has what they need for a cloaking device.
	 * @param client The player.
	 * @param device The cloaking device.
	 * @return True if that is the case.
	 */
	static bool HasItem(ClientId client, const Device& device)
	{
		const uint item = CreateID(device.item.c_str());
		return device.item.empty() || FindMounted(client, item) || (item != CreateID(device.device.c_str()) && Hk::Player::CountCargo(client, item) > 0);
	}

	/**
	 * @brief Finds the cloaking device that a player can use.
	 * @param client The player.
	 * @return The cloaking device, or null if there is none.
	 */
	static const Device* FindDevice(ClientId client)
	{
		const auto& devices = global->config.devices;
		const auto device = std::ranges::find_if(devices, [client](const Device& candidate) {
			const auto ships = CreateIDs(candidate.ships);
			return (ships.empty() || std::ranges::find(ships, Players[client].shipArchetype) != ships.end()) && HasItem(client, candidate);
		});
		return device == devices.end() ? nullptr : &*device;
	}

	/**
	 * @brief Takes the cloaking devices from a ship that this plugin has put there. Those that are also an item belong to the player.
	 * @param client The player.
	 */
	static void RemoveCloaks(ClientId client)
	{
		const auto isItem = [](const Device& device) {
			return std::ranges::any_of(
			    global->config.devices, [&device](const Device& other) { return _stricmp(other.item.c_str(), device.device.c_str()) == 0; });
		};
		for (const auto& device : global->config.devices)
		{
			if (const auto* cloak = FindMounted(client, CreateID(device.device.c_str())); cloak && !isItem(device))
				Hk::Player::RemoveCargo(client, cloak->sId, 1);
		}
	}

	/**
	 * @brief Switches a piece of equipment on or off, for the server and everybody who sees the ship.
	 * @param client The player to whom the ship belongs.
	 * @param equipment The piece of equipment.
	 * @param isOn Whether it should be on.
	 */
	static void SwitchEquipment(ClientId client, ushort equipment, bool isOn)
	{
		XActivateEquip change {global->ships[client].id, equipment, isOn};
		Server.ActivateEquip(client, change); // tells the others
		GetClientInterface()->Send_FLPACKET_COMMON_ACTIVATEEQUIP(client, change);
	}

	/**
	 * @brief Switches the first piece of equipment of a kind on or off, if the ship has one.
	 * @param client The player to whom the ship belongs.
	 * @param object The ship.
	 * @param type What it is.
	 * @param isOn Whether it should be on.
	 */
	static void SwitchEquipment(ClientId client, CShip& object, CEquip::Class type, bool isOn)
	{
		if (const auto* equipment = GetEquipment(object).FindFirst(type); equipment && equipment->IsActive() != isOn)
			SwitchEquipment(client, equipment->GetID(), isOn);
	}

	/**
	 * @brief Switches the item on or off, if it is a weapon. It is in all weapon groups while the ship is cloaked, and in none otherwise. If a player chooses
	 * another group, the game switches off the weapons that are not in it, and that would make the ship visible.
	 * @param client The player.
	 * @param isCloaked Whether the ship is cloaked.
	 */
	static void SwitchWeapon(ClientId client, bool isCloaked)
	{
		constexpr int GROUPS = 6;

		const auto& ship = global->ships[client];
		if (!ship.weapon)
			return;
		SwitchEquipment(client, ship.weapon, isCloaked);

		std::string groups;
		std::istringstream old(Players[client].weaponGroup.value.c_str());
		for (std::string line; std::getline(old, line);)
		{
			if (!line.empty() && !line.ends_with(" " + ship.weaponHardpoint))
				groups += line + "\n";
		}
		for (int i = 0; isCloaked && i < GROUPS; i++)
			groups += std::format("wg = {}, {}\n", i, ship.weaponHardpoint);

		const int size = static_cast<int>(groups.size()) + 1;
		Server.SetWeaponGroup(client, reinterpret_cast<uchar*>(groups.data()), size);
		GetClientInterface()->Send_FLPACKET_COMMON_SET_WEAPON_GROUP(client, reinterpret_cast<uint>(groups.data()), size);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Cloaking
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Finds the jump gates and jump holes of all systems.
	 * @return The places around them where ships become visible.
	 */
	static std::vector<Place> FindJumps()
	{
		std::vector<Place> jumps;
		for (const auto* object = CObject::FindFirst(CObject::CSOLAR_OBJECT); object; object = CObject::FindNext())
		{
			const uint id = static_cast<const CSimple*>(object)->get_id();
			const auto type = Hk::Solar::GetType(id);
			if (type.has_error() || !(type.value() & (OBJ_JUMP_GATE | OBJ_JUMP_HOLE)))
				continue;

			const float radius = type.value() & OBJ_JUMP_GATE ? global->config.gateDistance : global->config.holeDistance;
			const auto system = Hk::Solar::GetSystemBySpaceId(id);
			const auto location = Hk::Solar::GetLocation(id, IdType::Solar);
			if (radius > 0 && system.has_value() && location.has_value())
				jumps.push_back({id, system.value(), location.value().first, radius});
		}
		return jumps;
	}

	/**
	 * @brief Checks whether a ship is in an area where cloaking devices don't work.
	 * @param ship The ship.
	 * @param places The areas.
	 * @return True if that is the case.
	 */
	static bool IsInAny(uint ship, const std::vector<Place>& places)
	{
		const auto system = Hk::Solar::GetSystemBySpaceId(ship);
		const auto location = Hk::Solar::GetLocation(ship, IdType::Ship);
		if (system.has_error() || location.has_error())
			return false;

		return std::ranges::any_of(places, [&system, &location](Place place) {
			if (place.object)
			{
				// It can move, or be destroyed
				const auto objectSystem = Hk::Solar::GetSystemBySpaceId(place.object);
				const auto objectLocation = Hk::Solar::GetLocation(place.object, IdType::Solar);
				if (objectSystem.has_error() || objectLocation.has_error())
					return false;
				place.system = objectSystem.value();
				place.position = objectLocation.value().first;
			}
			return place.system == system.value() && Hk::Math::Distance3D(place.position, location.value().first) < place.radius;
		});
	}

	/**
	 * @brief Finds out why a ship can't be cloaked now.
	 * @param client The player.
	 * @param object The ship.
	 * @return The reason, or an empty text if it can.
	 */
	static std::wstring FindProblem(ClientId client, const CShip& object)
	{
		constexpr float LEAST_ENERGY = 0.1f; // the game of the player can crash without any

		const auto& ship = global->ships[client];
		if (!HasItem(client, ship.device))
			return std::format(L"You need {} to cloak.", Hk::Message::GetItemName(CreateID(ship.device.item.c_str())));
		if (ship.isDocking)
			return L"You can't be cloaked when you dock.";
		if (ClientInfo[client].isInTradelane)
			return L"You can't be cloaked in a trade lane.";
		if (ship.device.usesEnergy && object.get_power() < object.get_max_power() * LEAST_ENERGY)
			return L"Your ship has no energy left for the cloaking device.";

		if (!global->jumps)
			global->jumps = FindJumps();
		if (IsInAny(ship.id, *global->jumps))
			return L"Cloaking devices don't work near jump gates and jump holes.";
		if (IsInAny(ship.id, global->places))
			return L"Cloaking devices don't work here.";
		return L"";
	}

	/**
	 * @brief Lets the cloaking device use fuel.
	 * @param client The player.
	 * @return False if there is none left.
	 */
	static bool UseFuel(ClientId client)
	{
		auto& ship = global->ships[client];
		const auto now = Hk::Time::GetUnixMiliseconds();
		if (ship.device.fuel.empty() || now < ship.fuelEnd)
			return true;

		if (!Hk::Player::TakeCargo(client, CreateID(ship.device.fuel.c_str()), 1))
			return false;
		ship.fuelEnd = now + static_cast<mstime>(ship.device.fuelSeconds) * 1000;
		return true;
	}

	/**
	 * @brief Lets a ship cloak or become visible.
	 * @param client The player.
	 * @param object The ship.
	 * @param isCloaked Whether it should be cloaked.
	 */
	static void Change(ClientId client, CShip& object, bool isCloaked)
	{
		auto& ship = global->ships[client];
		ship.state = isCloaked ? State::Cloaking : State::Uncloaking;
		ship.changed = Hk::Time::GetUnixMiliseconds();

		SwitchEquipment(client, ship.cloak, isCloaked);
		SwitchWeapon(client, isCloaked);

		// Shields would give the ship away, because others see them when they are hit
		if (isCloaked)
			SwitchEquipment(client, object, CEquip::Shield, false);
		if (ship.device.usesEnergy)
			SwitchEquipment(client, object, CEquip::Power, !isCloaked);

		auto* inspect = reinterpret_cast<IObjRW*>(Hk::Client::GetInspect(client).value_or(nullptr));
		const auto& fuse = isCloaked ? ship.device.cloakFuse : ship.device.uncloakFuse;
		if (inspect && !fuse.empty())
		{
			Hk::Admin::UnLightFuse(inspect, CreateID(fuse.c_str())); // it can burn again then
			Hk::Admin::LightFuse(inspect, CreateID(fuse.c_str()));
		}
	}

	/**
	 * @brief Cloaks the ship of a player, or tells them why this is not possible.
	 * @param client The player.
	 */
	static void Cloak(ClientId client)
	{
		auto& ship = global->ships[client];
		auto* object = FindShip(ship.id);
		if (!object || ship.shouldBeCloaked)
			return;

		const auto now = Hk::Time::GetUnixMiliseconds();
		auto problem = FindProblem(client, *object);
		if (problem.empty() && (ship.state != State::Visible || object->get_cloak_percentage() > 0)) // the latter is so after undocking
			problem = L"Your ship is not completely visible yet.";
		if (problem.empty() && now < ship.ready)
			problem = std::format(L"Your cloaking device is ready again in {} seconds.", (ship.ready - now + 999) / 1000);
		if (problem.empty() && !UseFuel(client))
			problem = std::format(L"You need {} to cloak.", Hk::Message::GetItemName(CreateID(ship.device.fuel.c_str())));

		if (!problem.empty())
		{
			PrintUserCmdText(client, problem);
			SwitchWeapon(client, false);
			return;
		}

		ship.shouldBeCloaked = true;
		Change(client, *object, true);
		PrintUserCmdText(client, L"Your ship cloaks.");
	}

	/**
	 * @brief Makes the ship of a player visible, as soon as it is completely cloaked.
	 * @param client The player.
	 * @param reason What the player is told.
	 */
	static void Uncloak(ClientId client, const std::wstring& reason)
	{
		if (auto& ship = global->ships[client]; std::exchange(ship.shouldBeCloaked, false))
			PrintUserCmdText(client, reason);
	}

	/**
	 * @brief Fires the weapon of a cloaked ship, which costs energy.
	 * @param client The player.
	 */
	static void FireWeapon(ClientId client)
	{
		const auto& ship = global->ships[client];
		XFireWeaponInfo shot;
		shot.iObject = ship.id;
		shot.vTarget = {1, 0, 0};
		shot.hpIds.push_back(ship.weapon);
		Server.FireWeapon(client, shot);
		GetClientInterface()->Send_FLPACKET_COMMON_FIREWEAPON(client, shot);
	}

	/**
	 * @brief Lets the cloaking device of a player go on with what it does.
	 * @param client The player.
	 * @param object The ship.
	 */
	static void Update(ClientId client, CShip& object)
	{
		auto& ship = global->ships[client];
		const auto now = Hk::Time::GetUnixMiliseconds();
		const float cloaked = object.get_cloak_percentage(); // from 0 to 1

		// The time is checked as well, because the server needs a moment to begin
		constexpr mstime MOMENT = 500;
		if (ship.state == State::Cloaking && cloaked >= 1 && now >= ship.changed + MOMENT)
			ship.state = State::Cloaked;
		if (ship.state == State::Uncloaking && cloaked <= 0 && now >= ship.changed + MOMENT)
		{
			ship.state = State::Visible;
			ship.ready = now + static_cast<mstime>(ship.device.cooldown) * 1000;
			SwitchEquipment(client, object, CEquip::Shield, true);
		}

		if (ship.shouldBeCloaked)
		{
			if (const auto problem = FindProblem(client, object); !problem.empty())
				Uncloak(client, problem);
			else if (!UseFuel(client))
				Uncloak(client, L"Your cloaking device has no fuel left.");
		}

		if (ship.state != State::Cloaked)
			return;
		if (!ship.shouldBeCloaked)
			Change(client, object, false);
		else if (ship.device.usesEnergy && ship.weapon)
			FireWeapon(client);
	}

	/**
	 * @brief Looks after all cloaking devices, a few times per second.
	 * @return Always 0, which lets the server go on.
	 */
	int UpdateAll()
	{
		constexpr mstime INTERVAL = 200;

		const auto now = Hk::Time::GetUnixMiliseconds();
		if (now < global->nextUpdate)
			return 0;
		global->nextUpdate = now + INTERVAL;

		for (uint client = 1; client <= MAX_CLIENT_ID; client++)
		{
			auto& ship = global->ships[client];
			if (!ship.id)
				continue;

			auto* object = FindShip(ship.id);
			if (!object || Players[client].shipId != ship.id)
				ship = {}; // they have docked or died
			else if (ship.state != State::Visible)
				Update(client, *object);
		}
		return 0;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Hooks
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Begins to look after the ship of a player. It is visible at first, although the game starts with all cloaking devices on.
	 * @param client The player.
	 */
	static void AddShip(ClientId client)
	{
		auto& ship = global->ships[client] = {};
		const auto* device = FindDevice(client);
		const auto* cloak = device ? FindMounted(client, CreateID(device->device.c_str())) : nullptr;
		if (!cloak || !Players[client].shipId)
			return;

		ship.id = Players[client].shipId;
		ship.device = *device;
		ship.cloak = cloak->sId;
		SwitchEquipment(client, ship.cloak, false);

		constexpr uint WEAPONS = CEquip::Gun | CEquip::Mine | CEquip::CM;
		auto* object = FindShip(ship.id);
		const auto* item = object && !device->item.empty() ? FindMounted(client, CreateID(device->item.c_str())) : nullptr;
		if (const auto* equipment = item ? GetEquipment(*object).FindByID(item->sId) : nullptr; equipment && equipment->GetType() & WEAPONS)
		{
			ship.weapon = item->sId;
			ship.weaponHardpoint = item->szHardPoint.value;
		}
	}

	/**
	 * @brief Lets the ship of a player have a cloaking device before it undocks. Others don't get to know about anything that is mounted later.
	 * @param base The base.
	 * @param client The player.
	 */
	void BaseExit([[maybe_unused]] BaseId& base, ClientId& client)
	{
		RemoveCloaks(client); // the player can have another ship now
		const auto* device = FindDevice(client);
		if (!device || FindMounted(client, CreateID(device->device.c_str())))
			return;
		if (Hk::Player::AddEquip(client, CreateID(device->device.c_str()), device->hardpoint).has_error())
			Console::ConWarn(std::format("Cloak: {} can't be mounted at {}.", device->device, device->hardpoint));
	}

	/**
	 * @brief Called after a player has undocked.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void AfterPlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		AddShip(client);
	}

	/**
	 * @brief Called after a player came to a base, or has logged in on one. The cloaking device is only on the ship in space.
	 * @param base The base.
	 * @param client The player.
	 */
	void AfterBaseEnter([[maybe_unused]] BaseId& base, ClientId& client)
	{
		global->ships[client] = {};
		RemoveCloaks(client);
	}

	/**
	 * @brief Called when a ship came to another system.
	 * @param system The system.
	 * @param ship The ship.
	 */
	void JumpInComplete([[maybe_unused]] uint& system, uint& ship)
	{
		if (const auto client = Hk::Client::GetClientIdByShip(ship); client.has_value())
			AddShip(client.value());
	}

	/**
	 * @brief Called when the game of a player tells the server where the ship is. So it knows the ship now, and can be told that it is visible. The weapon can
	 * still be in all weapon groups if the last ship was destroyed while it was cloaked.
	 * @param update The position.
	 * @param client The player.
	 */
	void SPObjUpdate([[maybe_unused]] const SSPObjUpdateInfo& update, ClientId& client)
	{
		auto& ship = global->ships[client];
		if (!ship.id || std::exchange(ship.isPlayerInformed, true))
			return;
		XActivateEquip change {ship.id, ship.cloak, false};
		GetClientInterface()->Send_FLPACKET_COMMON_ACTIVATEEQUIP(client, change);
		if (!ship.shouldBeCloaked)
			SwitchWeapon(client, false);
	}

	/**
	 * @brief Tells a player that the cloaking device of something is off, when it comes into view. The game believes that all of them are on.
	 * @param client The player.
	 * @param spaceId The ship or solar.
	 */
	static void SendCloak(ClientId client, uint spaceId)
	{
		auto* object = FindObject(spaceId);
		const auto* cloak = object ? GetEquipment(*object).FindFirst(CEquip::CloakingDevice) : nullptr;
		if (!cloak || cloak->IsActive())
			return;

		XActivateEquip change {spaceId, cloak->GetID(), false};
		GetClientInterface()->Send_FLPACKET_COMMON_ACTIVATEEQUIP(client, change);
	}

	/**
	 * @brief Called after a player gets to know about a ship.
	 * @param client The player.
	 * @param ship The ship.
	 */
	void AfterCreateShip(ClientId& client, FLPACKET_CREATESHIP& ship)
	{
		SendCloak(client, ship.iSpaceId);
	}

	/**
	 * @brief Called after a player gets to know about a solar.
	 * @param client The player.
	 * @param solar The solar.
	 */
	void AfterCreateSolar(ClientId& client, FLPACKET_CREATESOLAR& solar)
	{
		SendCloak(client, solar.iSpaceId);
	}

	/**
	 * @brief Called when a player switches a piece of equipment on or off, for example in the list of weapons.
	 * @param client The player.
	 * @param equipment The piece of equipment.
	 */
	void ActivateEquip(ClientId& client, const XActivateEquip& equipment)
	{
		const auto& ship = global->ships[client];
		if (!ship.weapon || equipment.sId != ship.weapon || equipment.iSpaceId != ship.id)
			return;
		if (equipment.bActivate)
			Cloak(client);
		else
			Uncloak(client, L"Your ship becomes visible.");
	}

	/**
	 * @brief Called when a ship gets an answer because it wants to dock.
	 * @param shipId The ship.
	 * @param target Where it wants to dock.
	 * @param dockPortIndex The place, or -1 if it does not want to dock any more.
	 * @param response The answer.
	 */
	void DockCall(const uint& shipId, const uint& target, const int& dockPortIndex, const DOCK_HOST_RESPONSE& response)
	{
		if (const auto client = Hk::Client::GetClientIdByShip(shipId); client.has_value())
			global->ships[client.value()].isDocking = target && dockPortIndex != -1 && response != ACCESS_DENIED && response != DOCK_DENIED;
	}

	/**
	 * @brief Called when a player leaves a trade lane. They had to dock at it before.
	 * @param client The player.
	 * @param ship The ship.
	 * @param from The last ring where the ship was.
	 * @param to The next ring.
	 */
	void StopTradelane(ClientId& client, [[maybe_unused]] const uint& ship, [[maybe_unused]] const uint& from, [[maybe_unused]] const uint& to)
	{
		global->ships[client].isDocking = false;
	}

	/**
	 * @brief Called when a missile hits something.
	 * @param inspect What was hit.
	 * @param missile The missile.
	 * @param damageList The damage.
	 * @return Always 0, which lets the server go on.
	 */
	int GuidedHit(char*& inspect, [[maybe_unused]] char*& missile, DamageList*& damageList)
	{
		const auto cause = damageList->get_cause();
		if (!global->config.disruptorsStopCloaks || (cause != DamageCause::CruiseDisrupter && cause != DamageCause::UnkDisrupter))
			return 0;

		// The game has the client ID of the ship here. It is 0 for NPCs.
		const char* target = nullptr;
		uint client = 0;
		memcpy(&target, inspect + 0x10, 4);
		memcpy(&client, target + 0xB4, 4);
		if (client && client <= MAX_CLIENT_ID)
			Uncloak(client, L"Your cloaking device was disrupted.");
		return 0;
	}

	/** @brief What the server knows about a missile that it is about to create. */
	struct Missile
	{
		std::array<char, 0x4C> unknown;
		uint target;
	};

	using CreateMissileFunction = void(__thiscall*)(void* system, Missile* missile);
	static CreateMissileFunction createMissile = nullptr;

	/**
	 * @brief Stands in for the function of the server that creates missiles. They must not find ships that nobody can see.
	 * @param system The system.
	 * @param unused Not used, because the server passes the system in a register.
	 * @param missile The missile.
	 */
	static void __fastcall CreateMissile(void* system, [[maybe_unused]] void* unused, Missile* missile)
	{
		constexpr float NEARLY_CLOAKED = 0.9f;
		if (const auto* target = FindObject(missile->target); target && target->get_cloak_percentage() > NEARLY_CLOAKED)
			missile->target = 0;
		createMissile(system, missile);
	}

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->ships[client] = {};
	}

	/** @brief Reads the settings. Cloaked ships become visible, because the settings can be different for them now. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		global->jumps.reset();
		global->places.clear();
		for (const auto& area : global->config.blockedAreas)
		{
			const uint object = area.object.empty() ? 0 : CreateID(area.object.c_str());
			global->places.push_back({object, CreateID(area.system.c_str()), area.position, area.radius});
		}

		patches.Undo();
		patches.ReplaceCall(SRV_ADDR(0xE1AE), CreateMissile, &createMissile);

		for (const uint client : Hk::Client::GetClients())
		{
			auto* object = FindShip(global->ships[client].id);
			if (object && global->ships[client].state != State::Visible)
			{
				Change(client, *object, false);
				SwitchEquipment(client, *object, CEquip::Shield, true);
			}
			if (!Hk::Client::IsInCharSelectMenu(client))
				AddShip(client);
		}
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Commands
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief The command /cloak: cloaks the ship, or makes it visible again.
	 * @param client The player.
	 */
	void UserCmdCloak(ClientId client)
	{
		if (Hk::Player::GetShip(client).has_error())
			PrintUserCmdText(client, L"You have to be in space to cloak.");
		else if (!global->ships[client].id)
			PrintUserCmdText(client, FindDevice(client) ? L"Your cloaking device works after you have undocked the next time." : L"Your ship can't cloak.");
		else if (global->ships[client].shouldBeCloaked)
			Uncloak(client, L"Your ship becomes visible.");
		else
			Cloak(client);
	}

	const std::vector commands = {
	    PlayerCommand(L"/cloak", L"", UserCmdCloak, L"Makes your ship invisible, or visible again. It needs a cloaking device for that."),
	};
} // namespace Plugins::Cloak

using namespace Plugins::Cloak;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Cloak");
	info->SetShortName("cloak");
	info->SetDescription("Players can make their ship invisible, if they have an item that you choose. They become visible near jump gates, when they dock or "
	                     "use a trade lane, and "
	                     "when a cruise disruptor hits them. The cloaking device can need fuel or energy.");
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetReturnCode(&global->returnCode);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(FLHook__ClearClientInfo, &ClearClientInfo, After);
	info->AddHook(IServerImpl__Update, &UpdateAll);
	info->AddHook(IServerImpl__BaseExit, &BaseExit);
	info->AddHook(IServerImpl__PlayerLaunch, &AfterPlayerLaunch, After);
	info->AddHook(IServerImpl__BaseEnter, &AfterBaseEnter, After);
	info->AddHook(IServerImpl__JumpInComplete, &JumpInComplete, After);
	info->AddHook(IServerImpl__SPObjUpdate, &SPObjUpdate, After);
	info->AddHook(IServerImpl__ActivateEquip, &ActivateEquip, After);
	info->AddHook(IClientImpl__Send_FLPACKET_SERVER_CREATESHIP, &AfterCreateShip, After);
	info->AddHook(IClientImpl__Send_FLPACKET_SERVER_CREATESOLAR, &AfterCreateSolar, After);
	info->AddHook(IServerImpl__StopTradelane, &StopTradelane, After);
	info->AddHook(IEngine__DockCall, &DockCall, After);
	info->AddHook(IEngine__GuidedHit, &GuidedHit);
}
