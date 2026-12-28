#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	/** @brief Finds the ship of a player as an object in space. */
	cpp::result<const ShipId, Error> GetShip(const PlayerRef& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		uint ship = 0;
		pub::Player::GetShip(client, ship);
		if (!ship)
			return cpp::fail(Error::PlayerNotInSpace);

		return ship;
	}

	/** @brief Finds the type of the ship of a player. */
	cpp::result<const uint, Error> GetShipID(const PlayerRef& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		uint shipId = 0;
		pub::Player::GetShipID(client, shipId);
		if (!shipId)
			return cpp::fail(Error::PlayerNotInSpace);

		return shipId;
	}

	/** @brief Finds the ship for the hook ShipDestroyed. */
	CShip* CShipFromShipDestroyed(const DWORD** inspect)
	{
		return reinterpret_cast<CShip*>((*inspect)[4]); // NOLINT(performance-no-int-to-ptr)
	}

	/** @brief Finds who has destroyed a ship, for the hook ShipDestroyed. */
	uint GetKiller(const DamageList* damage, const CShip* ship)
	{
		// The last damage is only known for players
		const ClientId victim = ship->GetOwnerPlayer();
		const bool useLastDamage = victim && damage->get_cause() == DamageCause::Unknown;
		const ShipId killerShip = useLastDamage ? ClientInfo[victim].lastDamage.get_inflictor_id() : damage->get_inflictor_id();

		const ClientId killer = killerShip ? Hk::Client::GetClientIdByShip(killerShip).value_or(0) : 0;
		return killer == victim ? 0 : killer;
	}

	/** @brief Finds what a player has targeted. */
	cpp::result<const ShipId, Error> GetTarget(const PlayerRef& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		const auto ship = GetShip(client);
		if (ship.has_error())
			return cpp::fail(ship.error());

		uint target = 0;
		pub::SpaceObj::GetTarget(ship.value(), target);
		if (!target)
			return cpp::fail(Error::NoTargetSelected);

		return target;
	}

	/** @brief Finds which player a player has targeted. */
	cpp::result<ClientId, Error> GetTargetClientID(const PlayerRef& player)
	{
		const auto target = GetTarget(player);
		if (target.has_error())
			return cpp::fail(target.error());

		auto targetClientId = Hk::Client::GetClientIdByShip(target.value());
		if (targetClientId.has_error())
			return cpp::fail(Error::TargetIsNotPlayer);

		return targetClientId;
	}

	/** @brief Marks an object for a player, or removes the mark. */
	cpp::result<void, Error> MarkObj(const PlayerRef& player, uint objectId, int markStatus)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);
		pub::Player::MarkObj(client, objectId, markStatus);

		return {};
	}
} // namespace Hk::Player
