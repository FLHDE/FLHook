#include "Global.hpp"

namespace Hk::Solar
{
	cpp::result<const SystemId, Error> GetSystemBySpaceId(uint spaceId)
	{
		uint system = 0;
		pub::SpaceObj::GetSystem(spaceId, system);
		if (!system)
			return cpp::fail(Error::InvalidSystem);

		return system;
	}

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
