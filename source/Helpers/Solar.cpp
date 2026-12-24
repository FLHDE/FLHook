#include "Global.hpp"

namespace Hk::Solar
{
	cpp::result<const SystemId, Error> GetSystemBySpaceId(uint spaceObjId)
	{
		uint system = 0;
		pub::SpaceObj::GetSystem(spaceObjId, system);
		if (!system)
			return cpp::fail(Error::InvalidSystem);

		return system;
	}

	cpp::result<std::pair<Vector, Matrix>, Error> GetLocation(uint id, IdType type)
	{
		switch (type)
		{
			case IdType::Client: {
				uint ship = 0;
				pub::Player::GetShip(id, ship);
				if (!ship)
					return cpp::fail(Error::PlayerNotInSpace);
				id = ship;
			}
			[[fallthrough]];
			case IdType::Solar: {
				Vector pos {};
				Matrix rot {};
				pub::SpaceObj::GetLocation(id, pos, rot);
				return std::make_pair(pos, rot);
				break;
			}
			default:
				return cpp::fail(Error::InvalidIdType);
		}
	}

	cpp::result<float, Error> GetMass(uint spaceObjId)
	{
		uint system = 0;
		pub::SpaceObj::GetSystem(spaceObjId, system);
		if (!system)
		{
			return cpp::fail(Error::InvalidSpaceObjId);
		}
		float mass = 0;
		pub::SpaceObj::GetMass(spaceObjId, mass);

		return mass;
	}

	cpp::result<std::pair<Vector, Vector>, Error> GetMotion(uint spaceObjId)
	{
		uint system = 0;
		pub::SpaceObj::GetSystem(spaceObjId, system);
		if (!system)
		{
			return cpp::fail(Error::InvalidSpaceObjId);
		}
		Vector v1 {};
		Vector v2 {};
		pub::SpaceObj::GetMotion(spaceObjId, v1, v2);
		return std::make_pair(v1, v2);
	}

	cpp::result<uint, Error> GetType(uint spaceObjId)
	{
		uint system = 0;
		pub::SpaceObj::GetSystem(spaceObjId, system);
		if (!system)
		{
			return cpp::fail(Error::InvalidSpaceObjId);
		}
		uint type = 0;
		pub::SpaceObj::GetType(spaceObjId, type);
		return type;
	}

	/** Finds a base by its nickname, or by its name or a part of it. */
	cpp::result<Universe::IBase*, Error> GetBaseByWildcard(const std::wstring& targetBaseName)
	{
		const std::wstring wanted = ToLower(targetBaseName);
		Universe::IBase* best = nullptr;
		int bestScore = 0;
		for (auto* base = Universe::GetFirstBase(); base; base = Universe::GetNextBase())
		{
			char nickname[1024] = "";
			pub::GetBaseNickname(nickname, sizeof(nickname), base->baseId);
			if (ToLower(stows(nickname)) == wanted)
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

	cpp::result<uint, Error> GetAffiliation(BaseId solarId)
	{
		int solarRep = 0;
		pub::SpaceObj::GetSolarRep(solarId, solarRep);
		if (solarRep == -1)
		{
			return cpp::fail(Error::InvalidBase);
		}

		uint baseAff = 0;
		pub::Reputation::GetAffiliation(solarRep, baseAff);
		if (baseAff == UINT_MAX)
		{
			return cpp::fail(Error::InvalidRepGroup);
		}
	    return baseAff;
	}

	cpp::result<float, Error> GetCommodityPrice(BaseId baseId, GoodId goodId)
	{
		float nomPrice = 0;
		pub::Market::GetNominalPrice(goodId, nomPrice);
		if (nomPrice == 0.0f)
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
