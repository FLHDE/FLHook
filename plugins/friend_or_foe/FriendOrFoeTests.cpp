#include "FakeNetwork.hpp"
#include "Test.hpp"

/** @brief How long it takes at most until somebody is kicked for a new name, in seconds. */
constexpr uint LONG_ENOUGH = 20;

/**
 * @brief Finds the ID under which the game stores the reputations of a player.
 * @param player The player.
 * @return The ID.
 */
static int GetReputation(const Player& player)
{
	int reputation = 0;
	pub::Player::GetRep(player.client, reputation);
	return reputation;
}

/**
 * @brief Finds out how the game shows a player to another one.
 * @param player Who sees the other one.
 * @param other The other player.
 * @return 1 for a friend, and -1 for an enemy.
 */
static float GetAttitude(const Player& player, const Player& other)
{
	float attitude = 0;
	pub::Reputation::GetAttitude(GetReputation(other), GetReputation(player), attitude);
	return attitude;
}

#pragma pack(push, 1)

/** @brief What the server sends to show how another player sees somebody. */
struct AttitudePacket
{
	ushort type;
	bool isPlayer;
	int reputation; // of the other player
	uint unused;
	float attitude;
};
#pragma pack(pop)

/**
 * @brief Finds out what the server has told a player about another one since the last time.
 * @param player The player.
 * @param other The other player.
 * @return 1 for a friend, -1 for an enemy, or nothing if the server has said nothing.
 */
static std::optional<float> TakeAttitude(const Player& player, const Player& other)
{
	constexpr ushort ATTITUDE = 0x229;
	std::optional<float> attitude;
	for (const auto& packet : FakeNetwork::TakePackets(player.client))
	{
		const auto* data = reinterpret_cast<const AttitudePacket*>(packet.data());
		if (data->type == ATTITUDE && data->isPlayer && data->reputation == GetReputation(other))
			attitude = data->attitude;
	}
	return attitude;
}

TEST_CASE("Friend or Foe: one player is enough to be enemies, but two are needed to be friends")
{
	const LoadedPlugin plugin("friend_or_foe");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();

	CHECK(anna.Say(L"/friend") == Lines {L"Target another player, or type a name."});
	CHECK(anna.Say(L"/friend Anna") == Lines {L"Target another player, or type a name."});
	(void)FakeNetwork::TakePackets(bob.client);
	CHECK(anna.Say(L"/friend Bob") == Lines {L"You have asked Bob to be your friend."});
	CHECK(bob.Read() == Lines {L"Anna wants to be your friend. Type /friend Anna to accept."});
	CHECK(anna.Say(L"/friend Bob") == Lines {L"You have already asked Bob to be your friend."});
	CHECK(GetAttitude(anna, bob) == 0);

	bob.Target(anna);
	CHECK(bob.Say(L"/friend") == Lines {L"You and Anna are friends now."});
	CHECK(GetAttitude(anna, bob) == 1);
	CHECK(GetAttitude(bob, anna) == 1);
	CHECK(TakeAttitude(anna, bob) == 1.0f);
	CHECK(anna.Say(L"/friend Bob") == Lines {L"You are already friendly to Bob."});

	CHECK(anna.Say(L"/hostile Bob") == Lines {L"You are hostile to Bob now."});
	CHECK(bob.Read() == Lines {L"Anna is hostile to you now."});
	CHECK(GetAttitude(anna, bob) == -1);
	CHECK(GetAttitude(bob, anna) == -1);
	CHECK(bob.Say(L"/attitude Anna") == Lines {L"You are friendly to Anna. They are hostile to you."});

	CHECK(bob.Say(L"/neutral Anna") == Lines {L"You are neutral to Anna now. They are still hostile to you."});
	CHECK(GetAttitude(anna, bob) == -1);
	CHECK(anna.Say(L"/neutral Bob") == Lines {L"You are neutral to Bob now."});
	CHECK(GetAttitude(anna, bob) == 0);
}

TEST_CASE("Friend or Foe: characters remember their friends and enemies")
{
	const LoadedPlugin plugin("friend_or_foe");
	const LoadedPlugin rename("rename");
	const Player anna(L"Anna");
	Player bob(L"Bob");
	anna.Say(L"/hostile Bob");

	bob.Say(L"/rename Bobby");
	Wait(LONG_ENOUGH);
	bob.ComeBack();
	bob.Select(L"Bobby");
	CHECK(bob.Say(L"/attitude Anna") == Lines {L"You are neutral to Anna. They are hostile to you."});

	// The game shows it as soon as they meet
	bob.Launch();
	anna.Launch();
	Wait(1);
	CHECK(GetAttitude(anna, bob) == -1);
	CHECK(TakeAttitude(anna, bob) == -1.0f);

	bob.Land("li01_01_base");
	bob.CreateCharacter(L"Bob"); // a new one with the old name
	bob.Select(L"Bob");
	CHECK(bob.Say(L"/attitude Anna") == Lines {L"You are neutral to Anna. They are neutral to you."});
	bob.Launch();
	Wait(1);
	CHECK(GetAttitude(anna, bob) == 0);
}

TEST_CASE("Friend or Foe: whoever attacks a player becomes an enemy of their group")
{
	const LoadedPlugin plugin("friend_or_foe");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const Player berta(L"Berta");
	const Player emil(L"Emil");
	for (const auto* player : {&anna, &bob, &berta, &emil})
		player->Launch();
	berta.JoinGroup(anna);
	emil.JoinGroup(anna);
	emil.Say(L"/friend Bob");
	bob.Say(L"/friend Emil");
	for (const auto* player : {&anna, &berta, &emil})
		(void)player->Read();

	(void)berta.Shoot(GetShip(anna), 1); // in the same group
	CHECK(anna.Read().empty());

	(void)bob.Shoot(GetShip(emil), 1); // they are friends
	CHECK(emil.Read().empty());

	(void)bob.Shoot(GetShip(anna), 1);
	CHECK(anna.Read() == Lines {L"Bob has attacked you. You are hostile to them now."});
	CHECK(berta.Read() == Lines {L"Bob has attacked your group. You are hostile to them now."});
	CHECK(emil.Read().empty());
	CHECK(bob.Read() == Lines {L"Anna is hostile to you now.", L"Berta is hostile to you now."});
	CHECK(GetAttitude(berta, bob) == -1);
	CHECK(GetAttitude(emil, bob) == 1);

	(void)bob.Shoot(GetShip(anna), 1);
	CHECK(anna.Read().empty());

	plugin.ChangeSettings(R"({"hostileWhenAttacked": false})");
	(void)anna.Say(L"/neutral Bob");
	(void)bob.Shoot(GetShip(anna), 1);
	CHECK(anna.Read().empty());
}
