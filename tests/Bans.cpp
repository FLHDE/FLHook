#include "Test.hpp"

/**
 * @brief Checks whether a player is on the server.
 * @param player The player.
 * @return True if that is the case.
 */
static bool IsOnline(const Player& player)
{
	return Hk::Client::IsValidClientID(player.client);
}

TEST_CASE("Banned players can't join until the ban is lifted")
{
	Player anna(L"Anna");
	RunAsAdmin(L"ban Anna");
	RunAsAdmin(L"kick Anna");
	CHECK_FALSE(IsOnline(anna));
	anna.ComeBack();
	CHECK_FALSE(IsOnline(anna));
	anna.Leave();

	RunAsAdmin(L"unban Anna");
	anna.ComeBack();
	CHECK(IsOnline(anna));
}

TEST_CASE("A file in the folder of the account bans only this player")
{
	Player anna(L"Anna");
	const uint slot = anna.client;
	std::ofstream(Hk::Client::GetAccountFolder(Players.FindAccountFromClientID(slot)) + "banned") << "";
	anna.Leave();

	const Player bob(L"Bob");
	CHECK(bob.client == slot); // the server gives the ID to the next one
	CHECK(IsOnline(bob));

	anna.ComeBack();
	CHECK_FALSE(IsOnline(anna));
}
