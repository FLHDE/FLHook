#include "Global.hpp"

// The traffic of a system is a list of Content.dll with the ships that it has created. Freelancer: Sirius Revival has found out how to add others to it.

namespace Hk::Npcs
{
	struct TrafficReputation;

	/** @brief The virtual functions of a TrafficReputation. */
	struct TrafficReputationFunctions final
	{
		const void* addUser;
		const void* removeUser; // calls the next one if it was the last user
		void(__fastcall* destroy)(TrafficReputation* reputation, void* unused, uint flags);
	};

	/** @brief The reputation of a ship in the traffic. */
	struct TrafficReputation final
	{
		const TrafficReputationFunctions* functions;
		int users;
		int reputation;
	};

	/** @brief A list like the ones that the game has been compiled with. */
	struct TrafficList final
	{
		/** @brief An entry. The first one has no value. */
		struct Entry final
		{
			Entry* next;
			Entry* previous;
			void* value;
		};

		uint allocator;
		Entry* first;
		uint count;
	};

	/** @brief An array like the ones that the game has been compiled with. */
	struct TrafficArray final
	{
		uint allocator;
		uint* begin;
		uint* end;
		uint* endOfMemory;
	};

	/** @brief A ship in the traffic. Everything that is not mentioned here can be 0. */
	struct TrafficShip final
	{
		const void* functions;
		uint ship;
		TrafficReputation* reputation;
		std::array<uint, 67> unknown1;
		const void* moreFunctions;
		std::array<uint, 3> unknown2;
		TrafficArray properties; // where it can dock, for example "can_use_berths"
		uint archetype;
		std::array<uint, 6> unknown3;
		int wing;
		TrafficList unknownList1;
		std::array<uint, 4> unknown4;
		const void* evenMoreFunctions;
		uint unknown5;
		TrafficList unknownList2;
		std::array<uint, 8> unknown6;
		double unknownTime;
		std::array<uint, 2> unknown7;
		uint unknown8;
		float lifeTime; // -1 means that the game does not remove it, however far away the players are
		uint unknown9;
		uint loadout;
		float restOfLifeTime;
		uint unknown10;
		pub::AI::Personality personality;
		std::array<uint, 2> unknown11;
	};
	static_assert(offsetof(TrafficShip, moreFunctions) == 0x118);
	static_assert(offsetof(TrafficShip, archetype) == 0x138);
	static_assert(offsetof(TrafficShip, wing) == 0x154);
	static_assert(offsetof(TrafficShip, evenMoreFunctions) == 0x174);
	static_assert(offsetof(TrafficShip, unknownTime) == 0x1A8);
	static_assert(offsetof(TrafficShip, lifeTime) == 0x1BC);
	static_assert(offsetof(TrafficShip, personality) == 0x1D0);
	static_assert(sizeof(TrafficShip) == 0x5B0);

	constexpr int NO_WING = -1; // The game counts its own wings up from 0, so all others are negative numbers too

	/**
	 * @brief Allocates something that the game deletes.
	 * @return The memory. Everything in it is 0.
	 */
	template<typename T>
	static T* Allocate()
	{
		using New = void*(__cdecl*)(uint size);
		void* memory = reinterpret_cast<New>(CONTENT_ADDR(0x10912A))(sizeof(T));
		memset(memory, 0, sizeof(T));
		return static_cast<T*>(memory);
	}

	/**
	 * @brief Deletes a reputation that nobody uses any more. The function of the game also gives the name back to the names of the faction, which ours do not
	 * come from. If the game knows no names for the faction, or if there is none, it crashes there.
	 * @param reputation The reputation.
	 */
	static void __fastcall DestroyReputation(TrafficReputation* reputation, void*, uint)
	{
		pub::Reputation::Free(reputation->reputation);
		using Delete = void(__cdecl*)(void* memory);
		reinterpret_cast<Delete>(CONTENT_ADDR(0x108FE0))(reputation);
	}

	/**
	 * @brief Creates an empty list.
	 * @return The list.
	 */
	static TrafficList CreateList()
	{
		auto* entry = Allocate<TrafficList::Entry>();
		entry->next = entry;
		entry->previous = entry;
		return {.allocator = 0, .first = entry, .count = 0};
	}

	/**
	 * @brief Finds the traffic of a system.
	 * @param system The system.
	 * @return The traffic, or nullptr if the game has none there.
	 */
	static void* FindTraffic(uint system)
	{
		using Find = void*(__cdecl*)(const uint& system);
		return reinterpret_cast<Find>(CONTENT_ADDR(0xD5F30))(system);
	}

	/**
	 * @brief Finds a ship in the traffic of a system.
	 * @param traffic The traffic.
	 * @param ship The ship.
	 * @return What the game knows about it, or nullptr if it does not belong to the traffic.
	 */
	static TrafficShip* FindInTraffic(void* traffic, uint ship)
	{
		return traffic ? CallMember<TrafficShip*>(CONTENT_ADDR(0xD3930), traffic, ship) : nullptr;
	}

	cpp::result<void, Error> AddToTraffic(uint ship)
	{
		constexpr int NEW_SHIP = 0x1010;
		const auto* object = FindShip(ship);
		if (!object || !Hk::Solar::Exists(ship))
			return cpp::fail(Error::InvalidShip);

		const uint system = object->iSystem;
		const uint archetype = object->get_archetype()->iArchId;
		int reputation = 0;
		pub::SpaceObj::GetRep(ship, reputation);
		void* traffic = FindTraffic(system);
		if (!traffic)
			return cpp::fail(Error::InvalidSystem);
		if (FindInTraffic(traffic, ship))
			return {};

		auto* entry = Allocate<TrafficShip>();
		entry->functions = CONTENT_ADDR(0x1195A0);
		entry->moreFunctions = CONTENT_ADDR(0x11959C);
		entry->evenMoreFunctions = CONTENT_ADDR(0x119574);
		entry->ship = ship;
		entry->archetype = archetype;
		entry->reputation = Allocate<TrafficReputation>();
		static const TrafficReputationFunctions functions {CONTENT_ADDR(0xCD40), CONTENT_ADDR(0xCD50), DestroyReputation};
		*entry->reputation = {.functions = &functions, .users = 1, .reputation = reputation};
		entry->wing = NO_WING;
		entry->unknownList1 = CreateList();
		entry->unknownList2 = CreateList();
		entry->unknownTime = -1;
		entry->unknown8 = 5;
		entry->lifeTime = -1;
		pub::AI::get_personality(ship, entry->personality);

		using ReadProperties = bool(__cdecl*)(uint archetype, TrafficArray & properties);
		reinterpret_cast<ReadProperties>(CONTENT_ADDR(0xB87D0))(archetype, entry->properties);

		CallMember<void>(CONTENT_ADDR(0xD4380), traffic, entry);
		pub::Controller::_SendMessage(0, NEW_SHIP, &entry);
		return {};
	}

	void SetWing(uint ship, uint leader)
	{
		uint system = 0;
		pub::SpaceObj::GetSystem(ship, system);
		if (auto* entry = FindInTraffic(FindTraffic(system), ship))
			entry->wing = NO_WING - static_cast<int>(leader);
	}
} // namespace Hk::Npcs
