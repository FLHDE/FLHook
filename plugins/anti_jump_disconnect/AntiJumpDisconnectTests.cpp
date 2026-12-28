#include "Test.hpp"

/**
 * @brief Begins to jump to another system. The server calls this when the ship is in the tunnel.
 * @param player The player.
 */
static void EnterTunnel(const Player& player)
{
	CallPluginsBefore(HookedCall::IServerImpl__SystemSwitchOutComplete, GetShip(player), player.client);
}

TEST_CASE("Anti Jump Disconnect: players who leave while they jump are killed")
{
	const LoadedPlugin plugin("anti_jump_disconnect");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	(void)bob.Read();

	SUBCASE("in the tunnel")
	{
		EnterTunnel(anna);
		anna.Leave();
		CHECK(bob.Read() == Lines {L"Death: Anna was killed by an admin"});
	}
	SUBCASE("after they have arrived")
	{
		EnterTunnel(anna);
		CallPluginsBefore(HookedCall::IServerImpl__JumpInComplete, Players[anna.client].systemId, GetShip(anna));
		anna.Leave();
		CHECK(bob.Read().empty());
	}
}

TEST_CASE("Anti Jump Disconnect: players who leave while they jump are banned for some minutes")
{
	const LoadedPlugin plugin("anti_jump_disconnect");
	Player anna(L"Anna");
	anna.Launch();
	EnterTunnel(anna);
	SUBCASE("in their ship")
	{
		// Nothing happens before
	}
	SUBCASE("after they have lost it")
	{
		DestroyShip(anna, DamageCause::Collision);
	}
	anna.Leave();

	anna.ComeBack();
	CHECK_FALSE(Hk::Client::IsValidClientID(anna.client));
}
