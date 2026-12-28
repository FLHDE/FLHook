#include "Global.hpp"

#include <queue>

namespace Hk::Solar
{
	/** @brief Checks whether something is in space. */
	bool Exists(uint spaceId)
	{
		return spaceId && pub::SpaceObj::ExistsAndAlive(spaceId) == 0;
	}

	/** @brief Finds the system of an object in space. */
	cpp::result<const SystemId, Error> GetSystemBySpaceId(uint spaceId)
	{
		uint system = 0;
		pub::SpaceObj::GetSystem(spaceId, system);
		if (!system)
			return cpp::fail(Error::InvalidSystem);

		return system;
	}

	/** @brief Finds where something is. */
	cpp::result<std::pair<Vector, Matrix>, Error> GetLocation(uint id, IdType type)
	{
		if (type != IdType::Client && type != IdType::Ship && type != IdType::Solar)
			return cpp::fail(Error::InvalidIdType);

		uint object = id;
		if (type == IdType::Client)
		{
			const auto ship = Hk::Player::GetShip(id);
			if (ship.has_error())
				return cpp::fail(ship.error());
			object = ship.value();
		}

		Vector position {};
		Matrix orientation {};
		if (pub::SpaceObj::GetLocation(object, position, orientation) != 0)
			return cpp::fail(Error::InvalidSpaceObjId);
		return std::make_pair(position, orientation);
	}

	/** @brief A jump gate or a jump hole. */
	struct Jump
	{
		uint object = 0;
		uint from = 0;
		uint to = 0;
	};

	/**
	 * @brief Finds the jump gates and jump holes of all systems.
	 * @return All of them.
	 */
	static std::vector<Jump> FindJumps()
	{
		std::vector<Jump> jumps;
		for (const auto* object = CObject::FindFirst(CObject::CSOLAR_OBJECT); object; object = CObject::FindNext())
		{
			const auto* solar = static_cast<const CSolar*>(object);
			const auto type = GetType(solar->get_id());
			if (type.has_value() && type.value() & (OBJ_JUMP_GATE | OBJ_JUMP_HOLE))
				jumps.push_back({solar->get_id(), GetSystemBySpaceId(solar->get_id()).value_or(0), solar->get_dest_system()});
		}
		return jumps;
	}

	/** @brief Finds the next jump gate or jump hole on the shortest way to another system. */
	uint FindNextJump(SystemId from, SystemId to)
	{
		static const std::vector<Jump> jumps = FindJumps();

		// This goes back from the other system. So the first jump that begins in this one is on the shortest way.
		std::set<uint> known = {to};
		std::queue<uint> systems;
		systems.push(to);
		while (!systems.empty())
		{
			for (const auto& jump : jumps)
			{
				if (jump.to != systems.front() || known.contains(jump.from))
					continue;
				if (jump.from == from)
					return jump.object;
				known.insert(jump.from);
				systems.push(jump.from);
			}
			systems.pop();
		}
		return 0;
	}

	/**
	 * @brief Tells the players about a solar. The packet has to be a new one, because the one of the game does not have the loadout.
	 * @param spaceId The solar.
	 * @param info The description of the solar.
	 */
	static void SendToPlayers(uint spaceId, pub::SpaceObj::SolarInfo& info)
	{
		uint unknown = 0;
		if (IObjInspectImpl* inspect = nullptr; GetShipInspect(spaceId, inspect, unknown))
		{
			auto const* solar = reinterpret_cast<CSolar const*>(inspect->cobject());

			solar->launch_pos(info.vPos, info.mOrientation, 1);

			// The game creates and fills the packet
			std::array<std::byte, 0x100> packet {};
			CallMember<void*>(SRV_ADDR(0x163F0), packet.data());
			using FillPacket = void(__cdecl*)(void*, const CSolar*);
			reinterpret_cast<FillPacket>(SRV_ADDR(0x27950))(packet.data(), solar);

			for (const ClientId client : Hk::Client::GetClientsInSystem(info.systemId))
				GetClientInterface()->Send_FLPACKET_SERVER_CREATESOLAR(client, reinterpret_cast<FLPACKET_CREATESOLAR&>(packet));
		}
	}

	/** @brief Creates a solar, and tells the players about it. */
	uint Create(pub::SpaceObj::SolarInfo& info)
	{
		// Make sure the system is loaded. FLHook loads every system that has a base when the server starts; a system with no base stays unloaded until a
		// ship enters it, and until then it has no physics. A solar created there gets no collision body, and one whose model has several parts throws in
		// server.dll while it is being created. This does nothing when the system is already loaded
		pub::System::LoadSystem(info.systemId);

		// Meanwhile, the server does not send the solar to the players. It would do so without the loadout.
		PatchList doNotSend;
		doNotSend.Write(SRV_ADDR(0x2A62A), {0xEB});

		uint spaceId = 0;
		if (pub::SpaceObj::CreateSolar(spaceId, info) != 0)
			return 0;
		SendToPlayers(spaceId, info);
		return spaceId;
	}

	/** @brief Creates the names and the faction that an NPC or a solar is created with. */
	int CreateReputation(const FmtStr& name, const FmtStr& pilot, const std::string& faction)
	{
		int reputation = 0;
		pub::Reputation::Alloc(reputation, name, pilot);
		if (const auto group = FindFaction(faction))
			pub::Reputation::SetAffiliation(reputation, *group);
		return reputation;
	}

	/** @brief Finds the mass of an object in space. */
	cpp::result<float, Error> GetMass(uint spaceId)
	{
		uint system = 0;
		pub::SpaceObj::GetSystem(spaceId, system);
		if (!system)
		{
			return cpp::fail(Error::InvalidSpaceObjId);
		}
		float mass = 0;
		pub::SpaceObj::GetMass(spaceId, mass);

		return mass;
	}

	/** @brief Finds how an object in space moves. */
	cpp::result<std::pair<Vector, Vector>, Error> GetMotion(uint spaceId)
	{
		uint system = 0;
		pub::SpaceObj::GetSystem(spaceId, system);
		if (!system)
		{
			return cpp::fail(Error::InvalidSpaceObjId);
		}
		Vector v1 {};
		Vector v2 {};
		pub::SpaceObj::GetMotion(spaceId, v1, v2);
		return std::make_pair(v1, v2);
	}

	/** @brief Finds the type of an object in space. */
	cpp::result<uint, Error> GetType(uint spaceId)
	{
		uint system = 0;
		pub::SpaceObj::GetSystem(spaceId, system);
		if (!system)
		{
			return cpp::fail(Error::InvalidSpaceObjId);
		}
		uint type = 0;
		pub::SpaceObj::GetType(spaceId, type);
		return type;
	}

	/** @brief Finds a base by its nickname, or by its name or a part of it. */
	cpp::result<Universe::IBase*, Error> GetBaseByWildcard(const std::wstring& targetBaseName)
	{
		const std::wstring wanted = ToLower(targetBaseName);
		Universe::IBase* best = nullptr;
		int bestScore = 0;
		for (auto* base = Universe::GetFirstBase(); base; base = Universe::GetNextBase())
		{
			char nickname[1024] = "";
			pub::GetBaseNickname(nickname, sizeof(nickname), base->baseId);
			if (ToLower(ToWide(nickname)) == wanted)
				return base;

			const std::wstring name = ToLower(Message::GetWStringFromIdS(base->baseIdS));
			if (name.find(wanted) == std::wstring::npos)
				continue;

			// Several bases can have the same name. The scenes of the intro are called Planet Manhattan as well, but they are not in space.
			const int score = (base->lSpaceObjId ? 2 : 0) + (name.starts_with(wanted) ? 2 : 1);
			if (score > bestScore)
			{
				best = base;
				bestScore = score;
			}
		}

		if (!best)
			return cpp::fail(Error::InvalidBase);
		return best;
	}

	/** @brief Finds the faction that a base belongs to. */
	cpp::result<uint, Error> GetAffiliation(BaseId solarId)
	{
		int solarReputation = 0;
		pub::SpaceObj::GetSolarRep(solarId, solarReputation);
		if (solarReputation == -1)
		{
			return cpp::fail(Error::InvalidBase);
		}

		uint factionId = 0;
		pub::Reputation::GetAffiliation(solarReputation, factionId);
		if (factionId == UINT_MAX)
		{
			return cpp::fail(Error::InvalidRepGroup);
		}
		return factionId;
	}

	/** @brief Finds what a good costs at a base. */
	cpp::result<float, Error> GetCommodityPrice(BaseId baseId, GoodId goodId)
	{
		float nominalPrice = 0;
		pub::Market::GetNominalPrice(goodId, nominalPrice);
		if (nominalPrice == 0.0f)
		{
			return cpp::fail(Error::InvalidGood);
		}

		float price = 0;
		pub::Market::GetPrice(baseId, goodId, price);
		if (price == -1)
		{
			return cpp::fail(Error::InvalidBase);
		}
		return price;
	}
} // namespace Hk::Solar
