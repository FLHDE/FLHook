#include "Missions.hpp"

/** @brief What NPCs can be told to do. */
namespace Plugins::Missions
{
	/**
	 * @brief Gives an order to a ship instead of the last one.
	 * @param mission The mission.
	 * @param ship The ship.
	 * @param order The order.
	 */
	static void Submit(Mission& mission, uint ship, pub::AI::BaseOp& order)
	{
		const auto* object = FindCreatedObject(mission, ship);
		order.iFireWeapons = !object || !object->second.isObedient;
		Hk::Npcs::GiveOrder(ship, order);
	}

	/**
	 * @brief Reads the Delay order.
	 * @param values The values.
	 * @return The order.
	 */
	static Order ReadDelay(Values& values)
	{
		const float seconds = values.ReadNumber();
		return [seconds](Mission& mission, uint ship) -> IsDone {
			pub::AI::DirectiveDelayOp delay;
			delay.fDelayTime = seconds;
			Submit(mission, ship, delay);
			return [end = GetNow() + static_cast<mstime>(1000 * seconds)](const Mission&, uint) {
				return GetNow() >= end;
			};
		};
	}

	/**
	 * @brief Reads the Dock order.
	 * @param values The values.
	 * @return The order.
	 */
	static Order ReadDock(Values& values)
	{
		const uint name = values.ReadName("the name of the station");
		return [name](Mission& mission, uint ship) -> IsDone {
			const uint station = FindObject(mission, name);
			if (!station)
				return nullptr;
			pub::AI::DirectiveDockOp dock;
			dock.iDockSpaceObj = station;
			dock.x18 = -1; // any dock
			dock.x20 = 200;
			dock.x24 = 500;
			Submit(mission, ship, dock);
			return nullptr;
		};
	}

	/**
	 * @brief Reads the Follow order.
	 * @param values The values.
	 * @return The order.
	 */
	static Order ReadFollow(Values& values)
	{
		const uint name = values.ReadName("the name or the label of the target");
		const Vector offset = values.ReadVector();
		const float distance = std::max(1.0f, values.ReadNumber(100));
		return [=](Mission& mission, uint ship) -> IsDone {
			const uint target = FindObject(mission, name);
			if (!target)
				return nullptr;
			pub::AI::DirectiveFollowOp follow;
			follow.iFollowSpaceObj = target;
			follow.fMaxDistance = distance;
			follow.vOffset = offset;
			follow.fDunno2 = 400;
			Submit(mission, ship, follow);
			return nullptr;
		};
	}

	/** @brief What the three orders to fly somewhere have in common. */
	struct Flight final
	{
		bool isCruise = true;
		float range = 100;
		float thrust = -1;
		uint companion = 0; // for whom the ship waits
		float startOfWaiting = 200;
		float endOfWaiting = 500;
	};

	/**
	 * @brief Reads whether a ship uses its cruise engine.
	 * @param values The values.
	 * @return True if that is the case.
	 */
	static bool ReadCruise(Values& values)
	{
		return values.ReadOneOf<bool>({{"goto_cruise", true}, {"goto_no_cruise", false}}, true);
	}

	/**
	 * @brief Reads the values after the target.
	 * @param values The values.
	 * @param isCruise Whether the ship uses its cruise engine.
	 * @return The values.
	 */
	static Flight ReadFlight(Values& values, bool isCruise)
	{
		Flight flight;
		flight.isCruise = isCruise;
		flight.range = std::max(1.0f, values.ReadNumber(flight.range));
		flight.thrust = values.ReadNumber(flight.thrust);
		flight.companion = values.ReadOptionalName();
		flight.startOfWaiting = std::max(1.0f, values.ReadNumber(flight.startOfWaiting));
		flight.endOfWaiting = std::max(1.0f, values.ReadNumber(flight.endOfWaiting));
		return flight;
	}

	/**
	 * @brief Lets a ship fly somewhere.
	 * @param mission The mission.
	 * @param ship The ship.
	 * @param flight How it flies.
	 * @param fly The order, which has the target already.
	 */
	static void Fly(Mission& mission, uint ship, const Flight& flight, pub::AI::DirectiveGotoOp& fly)
	{
		fly.fRange = flight.range;
		fly.fThrust = flight.thrust;
		fly.ship_moves1 = true;
		fly.ship_moves2 = true;
		fly.goto_cruise = flight.isCruise;
		fly.goto_no_cruise = !flight.isCruise;
		fly.x5C = static_cast<int>(FindObject(mission, flight.companion)); // for which it waits
		fly.x60 = flight.startOfWaiting;
		fly.x64 = flight.endOfWaiting;
		Submit(mission, ship, fly);
	}

	/**
	 * @brief Creates the check for a ship that flies to a place.
	 * @param position The place.
	 * @param range How near it has to be.
	 * @return The check.
	 */
	static IsDone WhenNear(const Vector& position, float range)
	{
		return [position, range](const Mission&, uint ship) {
			const auto* object = FindShip(ship);
			return object && Hk::Math::Distance3D(object->get_position(), position) < range;
		};
	}

	/**
	 * @brief Reads the GotoVec order.
	 * @param values The values.
	 * @return The order.
	 */
	static Order ReadGotoVec(Values& values)
	{
		const bool isCruise = ReadCruise(values);
		const Vector position = values.ReadVector();
		const Flight flight = ReadFlight(values, isCruise);
		return [position, flight](Mission& mission, uint ship) {
			pub::AI::DirectiveGotoOp fly;
			fly.iGotoType = 1;
			fly.vPos = position;
			Fly(mission, ship, flight, fly);
			return WhenNear(position, flight.range);
		};
	}

	/**
	 * @brief Reads the GotoSpline order.
	 * @param values The values.
	 * @return The order.
	 */
	static Order ReadGotoSpline(Values& values)
	{
		const bool isCruise = ReadCruise(values);
		std::array<Vector, 4> points {};
		for (auto& point : points)
			point = values.ReadVector();
		const Flight flight = ReadFlight(values, isCruise);
		return [points, flight](Mission& mission, uint ship) {
			pub::AI::DirectiveGotoOp fly;
			fly.iGotoType = 2;
			std::ranges::copy(points, fly.vSpline);
			Fly(mission, ship, flight, fly);
			return WhenNear(points.back(), flight.range);
		};
	}

	/**
	 * @brief Reads the GotoObj order.
	 * @param values The values.
	 * @return The order.
	 */
	static Order ReadGotoObj(Values& values)
	{
		const bool isCruise = ReadCruise(values);
		const uint name = values.ReadName("the name or the label of the target");
		const Flight flight = ReadFlight(values, isCruise);
		return [name, flight](Mission& mission, uint ship) -> IsDone {
			const uint target = FindObject(mission, name);
			if (!target)
				return nullptr;
			pub::AI::DirectiveGotoOp fly;
			fly.iGotoType = 0;
			fly.iTargetId = target;
			Fly(mission, ship, flight, fly);
			return [target, range = flight.range](const Mission& running, uint me) {
				Vector position {};
				Matrix rotation {};
				return !Exists(target) || pub::SpaceObj::GetLocation(target, position, rotation) != 0 || WhenNear(position, range)(running, me);
			};
		};
	}

	/**
	 * @brief Reads the StayInRange order.
	 * @param values The values.
	 * @return The order.
	 */
	static Order ReadStayInRange(Values& values)
	{
		const uint name = values.IsNumberNext() ? 0 : values.ReadName("the name of the target or its position");
		const Vector position = name ? Vector {} : values.ReadVector();
		const float range = std::max(1.0f, values.ReadNumber(100));
		const bool isActive = values.ReadFlag(true);
		return [=](Mission& mission, uint ship) -> IsDone {
			constexpr uint POSITION = 0;
			constexpr uint OBJECT = 2;
			constexpr uint CREATE = 0;
			constexpr uint REMOVE = 2;
			const uint target = FindObject(mission, name);
			pub::AI::SetZoneBehaviorParams zone;
			zone.iZoneType = name ? OBJECT : POSITION;
			zone.iDunno_0x10 = isActive && (target || !name) ? CREATE : REMOVE;
			zone.vPosition = position;
			zone.iSpaceObj = target;
			zone.fRadius = range;
			pub::AI::SubmitState(ship, &zone);
			return nullptr;
		};
	}

	/**
	 * @brief Reads the MakeNewFormation order.
	 * @param values The values.
	 * @return The order.
	 */
	static Order ReadMakeNewFormation(Values& values)
	{
		const std::string formation = values.ReadText();
		const uint id = CreateID(formation.c_str());
		values.Check(!GetFormation(id).empty(), "formation", formation);
		std::vector<uint> others;
		while (values.HasMore())
			others.push_back(values.ReadPart(Part::Npc));
		return [id, others](Mission& mission, uint ship) -> IsDone {
			std::vector<uint> names;
			if (const auto* leader = FindCreatedObject(mission, ship))
				names.push_back(leader->first);
			names.insert(names.end(), others.begin(), others.end());
			FormUp(mission, id, names);
			return nullptr;
		};
	}

	/**
	 * @brief Reads the SetPriority order.
	 * @param values The values.
	 * @return The order.
	 */
	static Order ReadSetPriority(Values& values)
	{
		const bool isObedient = values.ReadOneOf<bool>({{"always_execute", true}, {"normal", false}}, false);
		return [isObedient](Mission& mission, uint ship) -> IsDone {
			if (auto* object = FindCreatedObject(mission, ship))
				object->second.isObedient = isObedient;
			return nullptr;
		};
	}

	/** @brief Reads an order for NPCs. */
	Order ReadOrder(const std::string& name, Values& values)
	{
		static const std::map<std::string, std::function<Order(Values&)>> readers = {
		    {"breakformation",
		        [](Values&) -> Order {
			        return [](Mission& mission, uint ship) -> IsDone {
				        BreakFormation(mission, ship);
				        return nullptr;
			        };
		        }},
		    {"delay", ReadDelay},
		    {"dock", ReadDock},
		    {"follow", ReadFollow},
		    {"gotoobj", ReadGotoObj},
		    {"gotospline", ReadGotoSpline},
		    {"gotovec", ReadGotoVec},
		    {"idle",
		        [](Values&) -> Order {
			        return [](Mission& mission, uint ship) -> IsDone {
				        pub::AI::DirectiveIdleOp idle;
				        Submit(mission, ship, idle);
				        return nullptr;
			        };
		        }},
		    {"makenewformation", ReadMakeNewFormation},
		    {"setlifetime",
		        [](Values& all) -> Order {
			        const float seconds = all.ReadNumber(1);
			        return [seconds](const Mission&, uint ship) -> IsDone {
				        SetLifeTime(ship, seconds);
				        return nullptr;
			        };
		        }},
		    {"setpriority", ReadSetPriority},
		    {"stayinrange", ReadStayInRange},
		};
		const auto reader = readers.find(name);
		if (reader == readers.end())
		{
			values.AddMistake(std::format("there is no order with the name '{}'.", name));
			return nullptr;
		}
		return reader->second(values);
	}

	/** @brief Gives a list of orders to an NPC. */
	void GiveOrders(Mission& mission, uint ship, uint orders)
	{
		auto* object = FindCreatedObject(mission, ship);
		if (!object || !object->second.isShip)
			return;
		auto& npc = object->second;
		const auto list = mission.definition->orders.find(orders);
		npc.orders = list != mission.definition->orders.end() ? &list->second : nullptr;
		npc.nextOrder = 0;
		npc.isDone = nullptr;
		npc.isObedient = false;
		if (!npc.orders)
			Hk::Npcs::CancelOrders(ship);
	}

	/**
	 * @brief Checks whether the NPCs of a system move. They only do while a player is in space there, even if the ship of this player is destroyed.
	 * @param system The system.
	 * @return True if that is the case.
	 */
	static bool IsMoving(uint system)
	{
		for (uint client = 1; client <= MAX_CLIENT_ID; client++)
		{
			const auto& player = global->players[client];
			if (player.isOnline && !player.base && player.system == system)
				return true;
		}
		return false;
	}

	/** @brief Gives the next orders to all NPCs that have done the last ones. */
	void ContinueOrders(Mission& mission)
	{
		std::map<uint, bool> systems;
		for (auto& object : std::views::values(mission.objects))
		{
			if (!object.orders || !Exists(object.id))
				continue;
			pub::SpaceObj::GetSystem(object.id, object.system);
			const auto system = systems.find(object.system);
			const bool isMoving = system != systems.end() ? system->second : systems.emplace(object.system, IsMoving(object.system)).first->second;
			if (!isMoving || (object.isDone && !object.isDone(mission, object.id)))
				continue;

			object.isDone = nullptr;
			while (!object.isDone && object.nextOrder < object.orders->size())
				object.isDone = (*object.orders)[object.nextOrder++](mission, object.id);
			if (!object.isDone)
				object.orders = nullptr;
		}
	}
} // namespace Plugins::Missions
