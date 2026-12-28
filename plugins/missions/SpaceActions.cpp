#include "Actions.hpp"

/** @brief What triggers can do with ships, solars and docks. */
namespace Plugins::Missions
{
	/**
	 * @brief Reads an action that creates NPCs.
	 * @param part What kind of name the first value is.
	 * @param spawn Creates them, and returns the ship that gets the orders.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadSpawn(Part part, uint (*spawn)(Mission&, uint, const std::optional<Vector>&, const std::optional<Vector>&), Values& values)
	{
		const uint name = values.ReadPart(part);
		const uint orders = values.ReadOrders();
		const auto position = values.ReadOptionalVector();
		const auto rotation = values.ReadOptionalVector();
		return [=](Mission& mission, const Member&) {
			if (const uint ship = spawn(mission, name, position, rotation); ship && orders)
				GiveOrders(mission, ship, orders);
		};
	}

	/**
	 * @brief Reads Act_SpawnSolar.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadSpawnSolar(Values& values)
	{
		const uint name = values.ReadPart(Part::Solar);
		const auto position = values.ReadOptionalVector();
		const auto rotation = values.ReadOptionalVector();
		return [=](Mission& mission, const Member&) {
			SpawnSolar(mission, name, position, rotation);
		};
	}

	/**
	 * @brief Reads Act_GiveObjList.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadGiveObjList(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const uint orders = values.ReadOrders();
		return ForObjects(name, false, [orders](Mission& mission, uint object) { GiveOrders(mission, object, orders); });
	}

	/**
	 * @brief Reads Act_Destroy.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadDestroy(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const bool isExplosion = values.ReadOneOf<bool>({{"explode", true}, {"silent", false}}, false);
		return [=](Mission& mission, const Member& activator) {
			for (const auto& member : FindMembers(mission, name, activator))
			{
				const uint object = GetSpaceId(member);
				if (!object)
					continue;
				// The ship of a player can't just disappear, because the player would be nowhere then
				const bool explodes = isExplosion || member.isPlayer;
				if (explodes)
					global->attacks[object] = {{}, true};
				pub::SpaceObj::Destroy(object, explodes ? DestroyType::FUSE : DestroyType::VANISH);
			}
		};
	}

	/**
	 * @brief Reads Act_Invulnerable.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadInvulnerable(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const bool byOthers = values.ReadFlag();
		const bool byPlayers = values.ReadFlag();
		const float loss = values.ReadNumber();
		if (loss < 0 || loss >= 1)
			values.AddMistake("the part of the hit points that can be lost has to be at least 0 and less than 1.");
		return ForObjects(name, false, [=](const Mission&, uint object) { pub::SpaceObj::SetInvincible2(object, byOthers, byPlayers, loss); });
	}

	/**
	 * @brief Reads Act_SetLifeTime.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadSetLifeTime(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const float seconds = values.ReadNumber(1);
		return ForObjects(name, false, [seconds](const Mission&, uint object) { SetLifeTime(object, seconds); });
	}

	/**
	 * @brief Finds the reputation of a player or of something in space.
	 * @param member The player or the object.
	 * @return The reputation, or 0 if there is none.
	 */
	static int GetReputation(const Member& member)
	{
		int reputation = 0;
		if (member.isPlayer)
			pub::Player::GetRep(member.id, reputation);
		else if (Exists(member.id))
			pub::SpaceObj::GetRep(member.id, reputation);
		return reputation;
	}

	/**
	 * @brief Reads Act_SetVibe.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadSetVibe(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const uint target = values.ReadName("the name or the label of the other one");
		const float attitude = std::clamp(values.ReadNumber(), -1.0f, 1.0f);
		return [=](const Mission& mission, const Member& activator) {
			for (const auto& member : FindMembers(mission, name, activator))
			{
				for (const auto& other : FindMembers(mission, target, activator))
				{
					const int from = GetReputation(member);
					const int to = GetReputation(other);
					if (from && to && from != to)
						pub::Reputation::SetAttitude(from, to, attitude);
				}
			}
		};
	}

	/**
	 * @brief Reads Act_LightFuse.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadLightFuse(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const uint fuse = ReadId(values, "fuse", [](uint id) { return Hk::Admin::GetFuseFromID(id); });
		const float start = std::clamp(values.ReadNumber(), 0.0f, 1.0f);
		const float lifetime = values.ReadNumber(-1);
		return ForObjects(name, true, [=](const Mission&, uint object) {
			IObjInspectImpl* inspect = nullptr;
			uint unknown = 0;
			if (GetShipInspect(object, inspect, unknown))
				Hk::Admin::LightFuse(reinterpret_cast<IObjRW*>(inspect), fuse, start, lifetime);
		});
	}

	/**
	 * @brief Reads Act_UnlightFuse.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadUnlightFuse(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const uint fuse = ReadId(values, "fuse", [](uint id) { return Hk::Admin::GetFuseFromID(id); });
		return ForObjects(name, true, [fuse](const Mission&, uint object) {
			IObjInspectImpl* inspect = nullptr;
			uint unknown = 0;
			if (GetShipInspect(object, inspect, unknown))
				Hk::Admin::UnLightFuse(reinterpret_cast<IObjRW*>(inspect), fuse);
		});
	}

	/**
	 * @brief Reads Act_Cloak.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadCloak(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const bool isCloaked = values.ReadFlag();
		return ForObjects(name, false, [isCloaked](const Mission&, uint id) {
			auto* object = ::FindObject(id);
			auto* cloak = object ? GetEquipment(*object).FindFirst(CEquip::CloakingDevice) : nullptr;
			if (!cloak)
				return;

			// Shields would give it away, because players see them when they are hit
			const auto change = [&](CEquip* equipment, bool isOn) {
				if (!equipment || equipment->IsActive() == isOn)
					return;
				equipment->Activate(isOn);
				XActivateEquip packet {id, equipment->GetID(), isOn};
				for (uint client = 1; client <= MAX_CLIENT_ID; client++)
				{
					uint system = 0;
					if (IsPlaying(client) && pub::Player::GetSystem(client, system) == 0 && system == object->iSystem)
						hookClient->Send_FLPACKET_COMMON_ACTIVATEEQUIP(client, packet);
				}
			};
			change(cloak, isCloaked);
			change(GetEquipment(*object).FindFirst(CEquip::Shield), !isCloaked);
		});
	}

	/**
	 * @brief Reads Act_Relocate.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadRelocate(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const uint system = values.ReadSystem(true);
		const Vector position = values.ReadVector();
		const auto rotation = values.ReadOptionalVector();
		return [=](const Mission& mission, const Member& activator) {
			for (const auto& member : FindMembers(mission, name, activator))
			{
				const uint object = GetSpaceId(member);
				if (!FindShip(object)) // Solars can't move
					continue;
				Vector place;
				Matrix orientation;
				pub::SpaceObj::GetLocation(object, place, orientation);
				if (rotation)
					orientation = EulerMatrix(*rotation);
				if (!member.isPlayer)
					pub::SpaceObj::Relocate(object, system, position, orientation);
				else if (FindShip(object)->iSystem == system)
					Hk::Player::RelocateClient(member.id, position, orientation);
			}
		};
	}

	/**
	 * @brief Finds a dock of a solar or a ship by the name of its hardpoint.
	 * @param object The solar or the ship.
	 * @param hardpoint The hardpoint, in lower case.
	 * @return The number of the dock, or nothing if there is none.
	 */
	static std::optional<int> FindDock(uint object, const std::string& hardpoint)
	{
		const auto* station = ::FindObject(object);
		if (!station)
			return std::nullopt;
		const auto& docks = static_cast<const Archetype::EqObj*>(station->get_archetype())->dockInfo;
		for (size_t i = 0; i < docks.size(); i++)
		{
			if (docks[i].hardpoint && ToLower(std::string(docks[i].hardpoint)) == hardpoint)
				return static_cast<int>(i);
		}
		return std::nullopt;
	}

	/**
	 * @brief Reads Act_LockDock.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadLockDock(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint name = values.ReadName("the name of the station");
		const bool isLocked = values.ReadOneOf<bool>({{"lock", true}, {"unlock", false}}, false);
		return ForPlayers(label, [name, isLocked](Mission& mission, ClientId client) {
			const auto player = mission.players.find(client);
			const uint station = FindObject(mission, name);
			if (player == mission.players.end() || !station)
				return;
			if (isLocked)
				player->second.lockedDocks.insert(station);
			else
				player->second.lockedDocks.erase(station);
		});
	}

	/**
	 * @brief Reads Act_DockInstant.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadDockInstant(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint name = values.ReadName("the name of the station");
		const std::string hardpoint = ToLower(values.ReadText());
		return ForPlayers(label, [name, hardpoint](const Mission& mission, ClientId client) {
			const uint station = FindObject(mission, name);
			const uint ship = GetSpaceId({true, client});
			const auto dock = FindDock(station, hardpoint);
			if (ship && dock)
				pub::SpaceObj::InstantDock(ship, station, *dock);
		});
	}

	/**
	 * @brief Reads Act_SetDockState.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadSetDockState(Values& values)
	{
		const uint name = values.ReadName("the name or the label");
		const std::string hardpoint = ToLower(values.ReadText());
		const bool isOpen = values.ReadOneOf<bool>({{"opened", true}, {"closed", false}}, false);
		return ForObjects(name, false, [hardpoint, isOpen](const Mission&, uint object) {
			if (const auto dock = FindDock(object, hardpoint))
				pub::SpaceObj::Activate(object, isOpen, *dock);
		});
	}

	const ActionReaders& GetSpaceActions()
	{
		static const ActionReaders readers = {
		    {"spawnsolar", ReadSpawnSolar},
		    {"spawnship", std::bind_front(ReadSpawn, Part::Npc, SpawnShip)},
		    {"spawnformation", std::bind_front(ReadSpawn, Part::Formation, SpawnFormation)},
		    {"giveobjlist", ReadGiveObjList},
		    {"destroy", ReadDestroy},
		    {"invulnerable", ReadInvulnerable},
		    {"setlifetime", ReadSetLifeTime},
		    {"setvibe", ReadSetVibe},
		    {"lightfuse", ReadLightFuse},
		    {"unlightfuse", ReadUnlightFuse},
		    {"cloak", ReadCloak},
		    {"relocate", ReadRelocate},
		    {"lockdock", ReadLockDock},
		    {"dockinstant", ReadDockInstant},
		    {"setdockstate", ReadSetDockState},
		};
		return readers;
	}
} // namespace Plugins::Missions
