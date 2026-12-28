#include "Test.hpp"

TEST_CASE("Mark: players can mark something")
{
	const LoadedPlugin plugin("mark");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/mark") == Lines {L"You have to be in space."});
	anna.Launch();
	CHECK(anna.Say(L"/mark") == Lines {L"You have not targeted anything."});
	anna.Target(CreateID("li01_01"));
	CHECK(anna.Say(L"/mark") == Lines {L"Marked."});
	CHECK(anna.Say(L"/mark") == Lines {L"It is already marked."});
	CHECK(anna.Say(L"/unmark") == Lines {L"No longer marked."});
	CHECK(anna.Say(L"/unmark") == Lines {L"It is not marked."});

	anna.Say(L"/mark");
	CHECK(anna.Say(L"/unmark all") == Lines {L"Nothing is marked now."});
	CHECK(anna.Say(L"/unmark") == Lines {L"It is not marked."});
}

TEST_CASE("Mark: players can mark something for their group")
{
	const LoadedPlugin plugin("mark");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const Player cleo(L"Cleo");
	for (const auto* player : {&anna, &bob, &cleo})
	{
		player->Launch();
		player->Target(CreateID("li01_01"));
	}
	bob.JoinGroup(anna);
	CHECK(anna.Say(L"/mark group") == Lines {L"Marked for your group."});
	CHECK(bob.Say(L"/mark") == Lines {L"It is already marked."});
	CHECK(cleo.Say(L"/unmark") == Lines {L"It is not marked."});

	CHECK(bob.Say(L"/unmark group") == Lines {L"No longer marked for your group."});
	CHECK(anna.Say(L"/unmark") == Lines {L"It is not marked."});

	CHECK(bob.Say(L"/set groupmarks off") == Lines {L"You no longer get the marks of your group."});
	anna.Say(L"/mark group");
	CHECK(bob.Say(L"/unmark") == Lines {L"It is not marked."});
}

/**
 * @brief Finds out how the mark of an object has changed for a player since the last time.
 * @param player The player.
 * @param object The object in space.
 * @return 1 for each time when it was marked, and 0 for each time when the mark was removed.
 */
static std::vector<int> TakeMarks(const Player& player, uint object)
{
	constexpr ushort MARK_OBJECT = 0x246;

	std::vector<int> marks;
	const std::string wanted(reinterpret_cast<const char*>(&object), sizeof(object));
	for (const auto& packet : FakeNetwork::TakePackets(player.client))
	{
		const std::string_view data(reinterpret_cast<const char*>(packet.data()), packet.size());
		if (const auto at = data.find(wanted); *reinterpret_cast<const ushort*>(packet.data()) == MARK_OBJECT && at != std::string_view::npos)
			marks.push_back(data[at + sizeof(object)]);
	}
	return marks;
}

/**
 * @brief Switches the cloaking device of a player on or off.
 * @param player The player.
 * @param isOn Whether it should be on.
 */
static void SwitchCloak(const Player& player, bool isOn)
{
	for (const auto& item : Players[player.client].equipDescList.equip)
	{
		if (item.iArchId == CreateID("cloak_fighter"))
			Server.ActivateEquip(player.client, {GetShip(player), item.sId, isOn});
	}
}

TEST_CASE("Mark: ships that are invisible have no mark")
{
	const LoadedPlugin plugin("mark");
	const Player bob(L"Bob");
	REQUIRE(Hk::Player::AddEquip(bob.client, CreateID("cloak_fighter"), "HpCloak01").has_value());
	bob.Launch();
	const uint ship = GetShip(bob);
	const Player anna(L"Anna");
	anna.Launch();
	SwitchCloak(bob, false); // the game starts with cloaking devices on
	Wait(6);
	anna.Target(ship);
	CHECK(anna.Say(L"/mark") == Lines {L"Marked."});

	SwitchCloak(bob, true);
	Wait(6);
	CHECK(TakeMarks(anna, ship) == std::vector {0});
	SwitchCloak(bob, false);
	Wait(6);
	CHECK(TakeMarks(anna, ship) == std::vector {1});
}

TEST_CASE("Mark: the plugin can't be unloaded, and admins are told about it")
{
	const LoadedPlugin plugin("mark");
	const Lines error {L"This plugin can't be unloaded while the server is running."};
	CHECK(RunAsAdmin(L"unloadplugin mark") == error);
	CHECK(RunAsAdmin(L"reloadplugin mark") == error); // it has no settings
}
