#include "Test.hpp"

// Programs that use the admin socket read these answers, so they have to stay the same.

/**
 * @brief Removes the host name of this computer, because it can be anything.
 * @param lines An answer of FLHook.
 * @return The answer without it.
 */
static Lines WithoutHostNames(Lines lines)
{
	using Text = std::wstring_view;
	for (auto& line : lines)
	{
		for (const auto& [before, after] : {std::pair<Text, Text> {L"host=", L" ping"}, std::pair<Text, Text> {L"Host: ", L", Ping"}})
		{
			if (const auto start = line.find(before); start != std::wstring::npos)
				line.erase(start + before.size(), line.find(after, start) - start - before.size());
		}
	}
	return lines;
}

TEST_CASE("Programs can list the players")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.Launch();
	const std::wstring annasInfo = std::format(L"charname=Anna clientid={} ip=127.0.0.1 host= ping=50 base=li01_01_base system=li01", anna.client);
	const std::wstring bobsInfo = std::format(L"charname=Bob clientid={} ip=127.0.0.1 host= ping=50 base= system=li01", bob.client);

	CHECK(WithoutHostNames(RunAsProgram(L"getplayers")) == Lines {annasInfo, bobsInfo, L"OK"});
	CHECK(WithoutHostNames(RunAsProgram(L"getplayerinfo Anna")) == Lines {annasInfo});
	CHECK(WithoutHostNames(RunAsProgram(std::format(L"getplayerinfo$ {}", bob.client))) == Lines {bobsInfo});
	CHECK(WithoutHostNames(RunAsProgram(L"xgetplayerinfo Anna")) ==
	    Lines {std::format(L"Name: Anna, Id: {}, IP: 127.0.0.1, Host: , Ping: 50, Base: li01_01_base, System: li01\n", anna.client)});
	CHECK(RunAsProgram(L"getplayerids") == Lines {std::format(L"Anna = {} | ", anna.client), std::format(L"Bob = {} | ", bob.client), L"OK"});
	CHECK(RunAsProgram(L"getclientid Bob") == Lines {std::format(L"clientid={}\nOK\n", bob.client)});
	CHECK(RunAsProgram(L"isonserver Bob") == Lines {L"onserver=yes\nOK\n"});
}

TEST_CASE("Programs can change the credits of a character")
{
	const Player anna(L"Anna");
	CHECK(RunAsProgram(L"setcash Anna 5000") == Lines {L"cash=5000\nOK\n"});
	CHECK(RunAsProgram(L"addcash Anna 1000") == Lines {L"cash=6000\nOK\n"});
	CHECK(Hk::Player::GetCash(anna.client).value() == 6000);

	anna.Leave();
	CHECK(RunAsProgram(L"addcash Anna 1") == Lines {L"cash=6001\nOK\n"});
	CHECK(RunAsProgram(L"getcash Anna") == Lines {L"cash=6001\nOK\n"});
}

/**
 * @brief Checks that a player is on a base, and that the server knows the right system.
 * @param player The player.
 * @param base The nickname of the base.
 */
static void CheckPlace(const Player& player, const std::string& base)
{
	const auto& data = Players[player.client];
	CHECK(data.baseId == CreateID(base.c_str()));
	CHECK(data.systemId == Universe::get_base(data.baseId)->systemId);
}

TEST_CASE("A player who is being beamed to a base can't be beamed to another one")
{
	const Player anna(L"Anna");
	anna.Launch();
	CHECK(RunAsProgram(L"beam Anna li03_01_base").back().starts_with(L"Moved to "));
	CHECK(RunAsProgram(L"beam Anna Newark") == Lines {L"ERR: The player is not in space."}); // before the ship is gone
	anna.Land("li03_01_base");
	CheckPlace(anna, "li03_01_base");
	anna.Launch();

	CHECK(RunAsProgram(L"beam Anna li03_01_base").back().starts_with(L"Moved to "));
	IServerImplHook::Update(); // no time passes, so the ship is still there
	CHECK(GetShip(anna) != 0);
	CHECK(RunAsProgram(L"beam Anna Newark") == Lines {L"ERR: The player is not in space."});
	anna.Land("li03_01_base");
	CheckPlace(anna, "li03_01_base");
	anna.Launch();
	CHECK(RunAsProgram(L"beam Anna Newark") == Lines {L"Moved to Newark Station\nOK"});
}

TEST_CASE("Programs can beam a player to a base by its name")
{
	const Player anna(L"Anna");
	CHECK(RunAsProgram(L"beam Anna Newark") == Lines {L"ERR: The player is not in space."});

	anna.Launch();
	CHECK(RunAsProgram(L"beam Anna Nowhere") == Lines {L"ERR: There is no such base."});
	CHECK(RunAsProgram(L"beam Anna Newark") == Lines {L"Moved to Newark Station\nOK"});
	anna.Land("li01_02_base");
	anna.Launch();

	// There is another Planet Manhattan, which is not in space
	CHECK(RunAsProgram(L"beam Anna Manhattan") == Lines {L"Moved to Planet Manhattan\nOK"});
}

TEST_CASE("The server does not crash if a player has gone before they have landed")
{
	const Player bob(L"Bob");
	bob.Launch();
	{
		const Player anna(L"Anna");
		anna.Launch();
		RunAsProgram(L"beam Anna Newark");
		SUBCASE("because they have left")
		{
			// Nothing happens before
		}
		SUBCASE("because they have died")
		{
			RunAsProgram(L"kill Anna");
			Wait(1);
		}
	}
	Wait(1);
	CHECK(GetShip(bob) != 0);
}

TEST_CASE("Programs can change the cargo of a player")
{
	const Player anna(L"Anna");
	CHECK(RunAsProgram(L"enumcargo Anna") == Lines {L"remainingholdsize=50", L"OK"});
	CHECK(RunAsProgram(L"addcargo Anna commodity_gold 3") == Lines {L"OK"});

	const auto cargo = RunAsProgram(L"enumcargo Anna");
	REQUIRE(cargo.size() == 3);
	CHECK(cargo[0] == L"remainingholdsize=47");
	uint id = 0;
	uint item = 0;
	int count = 0;
	REQUIRE(swscanf_s(cargo[1].c_str(), L"id=%u archid=%u count=%d", &id, &item, &count) == 3);
	CHECK(item == CreateID("commodity_gold"));
	CHECK(count == 3);

	CHECK(RunAsProgram(std::format(L"removecargo Anna {} 1", id)) == Lines {L"OK"});
	CHECK(RunAsProgram(L"enumcargo Anna").front() == L"remainingholdsize=48");
}

TEST_CASE("Programs can change a reputation")
{
	const Player anna(L"Anna");
	CHECK(RunAsProgram(L"setrep Anna li_n_grp 0.5") == Lines {L"OK"});
	CHECK(RunAsProgram(L"getrep Anna li_n_grp") == Lines {L"feelings=0.5", L"OK"});
}

TEST_CASE("Programs can rename and delete characters")
{
	const Player anna(L"Anna");
	RunAsProgram(L"setcash Anna 1234");
	CHECK(RunAsProgram(L"rename Anna Cleo") == Lines {L"OK"});
	CHECK(RunAsProgram(L"getcash Anna").front().starts_with(L"ERR"));
	CHECK(RunAsProgram(L"getcash Cleo") == Lines {L"cash=1234\nOK\n"});

	CHECK(RunAsProgram(L"deletechar Cleo") == Lines {L"OK"});
	CHECK(RunAsProgram(L"getcash Cleo").front().starts_with(L"ERR"));
}

TEST_CASE("Programs only get the player that they mean")
{
	const Player anna(L"Anna");
	const Player bob(L"Bobby");

	CHECK(RunAsProgram(L"getcash Bob").front().starts_with(L"ERR"));
	CHECK(RunAsProgram(std::format(L"getcash {}", bob.client)).front().starts_with(L"ERR"));
	CHECK(RunAsProgram(std::format(L"getcash$ {}", bob.client)) == Lines {L"cash=1000\nOK\n"});
	CHECK(RunAsProgram(L"getcash& Bob") == Lines {L"cash=1000\nOK\n"});
	CHECK(RunAsProgram(L"getcash$ Bobby").front().starts_with(L"ERR"));
}

TEST_CASE("Admins can type a part of a name or an ID, and see whom it is about")
{
	const Player anna(L"Anna");
	const Player bob(L"Bobby");

	const Lines cashOfBob = {L"Player: Bobby", L"Bobby has 1,000 credits."};
	CHECK(RunAsAdmin(L"getcash bob") == cashOfBob);
	CHECK(RunAsAdmin(std::format(L"getcash {}", bob.client)) == cashOfBob);
	CHECK(RunAsAdmin(L"getcash Bobby") == Lines {cashOfBob.back()});

	// What can't be undone needs the whole name
	CHECK(RunAsAdmin(L"deletechar bob").front().find(L"Do you mean Bobby") != std::wstring::npos);
	CHECK(RunAsAdmin(L"getcash Bobby") == Lines {cashOfBob.back()});

	// A character who is offline is found first
	bob.Leave();
	const Player other(L"Bobby2");
	CHECK(RunAsAdmin(L"getcash Bobby") == Lines {cashOfBob.back()});
}

TEST_CASE("Admins can list the players")
{
	CHECK(RunAsAdmin(L"players") == Lines {L"Nobody is online."});
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.Launch();
	const auto annasInfo = std::format(L"{} = Anna (Planet Manhattan, New York), 50 ms, 127.0.0.1", anna.client);
	const auto bobsInfo = std::format(L"{} = Bob (New York), 50 ms, 127.0.0.1", bob.client);
	CHECK(RunAsAdmin(L"players") == Lines {annasInfo, bobsInfo});
	CHECK(RunAsAdmin(L"players Bob") == Lines {bobsInfo});
}

TEST_CASE("Admins get plain answers")
{
	const Player anna(L"Anna");
	CHECK(RunAsAdmin(L"savechar Anna") == Lines {L"Saved Anna."});
	CHECK(RunAsProgram(L"savechar Anna") == Lines {L"OK"});
	CHECK(RunAsAdmin(L"beam Anna Newark") == Lines {L"The player is not in space."});
	CHECK(RunAsAdmin(L"isonserver Anna") == Lines {L"Anna is online."});
	CHECK(RunAsAdmin(L"addcargo Anna commodity_gold 3") == Lines {L"Added 3 x Gold to the cargo of Anna."});
	CHECK(RunAsAdmin(L"enumcargo Anna").front() == L"There is room for 47 more.");
	CHECK(RunAsAdmin(L".isonserver Anna") == Lines {L"Anna is online."}); // with the dot, like in the game
	CHECK(RunAsAdmin(L"xyz") == Lines {L"There is no command xyz. help lists all commands."});
	CHECK(RunAsAdmin(L"isonservr Anna") == Lines {L"There is no command isonservr. Do you mean isonserver <player>?"});
	CHECK(RunAsProgram(L"xyz").front().starts_with(L"ERR "));
}

TEST_CASE("Admins can move ships in their system")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.Launch();
	(void)RunAsAdmin(L"setadmin Anna superadmin");
	for (const auto* command : {L".move 1000 2000 3000", L".chase Bob", L".pull Bob"})
		CHECK(anna.Say(command) == Lines {L"You have to be in space."});

	anna.Launch();
	const auto getPlace = [](const Player& player) {
		return Hk::Solar::GetLocation(GetShip(player), IdType::Ship).value().first;
	};
	CHECK(anna.Say(L".move 1000 2000 3000") == Lines {L"Moved you to 1000 2000 3000."});
	CHECK(Hk::Math::Distance3D(getPlace(anna), {1000, 2000, 3000}) < 1);
	CHECK(anna.Say(L".move 4000000000 0 0") == Lines {L"This position is outside of the system."});
	CHECK(anna.Say(L".move 0 nan 0") != Lines {L"Moved you to 0 nan 0."});
	CHECK(Hk::Math::Distance3D(getPlace(anna), {1000, 2000, 3000}) < 1);

	CHECK(anna.Say(L".pull Bob") == Lines {L"Moved Bob to you."});
	CHECK(Hk::Math::Distance3D(getPlace(bob), {1000, 2400, 3000}) < 1);
	CHECK(anna.Say(L".chase Bob") == Lines {L"Moved you to Bob."});
	CHECK(Hk::Math::Distance3D(getPlace(anna), {1000, 2500, 3000}) < 1);
}

TEST_CASE("Admins read what a command has done, and to whom")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.Launch();

	CHECK(RunAsAdmin(L"addcash Anna 500") == Lines {L"Gave 500 credits to Anna.", L"Anna has 1,500 credits."});
	CHECK(RunAsAdmin(L"setrep Anna li_n_grp 0.5") == Lines {L"Set the reputation of Anna with Liberty Navy to 0.5."});
	CHECK(RunAsAdmin(L"getrep Anna li_n_grp") == Lines {L"The reputation of Anna with Liberty Navy is 0.5."});
	CHECK(RunAsAdmin(L"msg Anna Hello there") == Lines {L"Sent to Anna: Hello there"});
	CHECK(RunAsAdmin(L"msgs li01 Hello") == Lines {L"Sent to everyone in New York: Hello"});
	CHECK(RunAsAdmin(L"msgs nowhere Hello").front() != L"Done.");
	CHECK(RunAsAdmin(L"msgu Hello") == Lines {L"Sent to everyone: Hello"});
	CHECK(RunAsAdmin(L"beam Bob Newark") == Lines {L"Moved Bob to Newark Station."});
	CHECK(RunAsAdmin(L"setadmin Anna kickban,msg") == Lines {L"Made Anna an admin with the rights kickban,msg."});
	CHECK(RunAsAdmin(L"setadmin Anna Cash, msg") == Lines {L"Made Anna an admin with the rights cash,msg."});
	CHECK(RunAsAdmin(L"setadmin Anna supradmin").front().starts_with(L"'supradmin' is not one of these: superadmin, kickban, "));
	CHECK(RunAsAdmin(L"getadmin Anna") == Lines {L"Anna has the rights cash,msg."});
	CHECK(RunAsAdmin(L"deladmin Anna") == Lines {L"Took all rights from Anna."});
	CHECK(RunAsAdmin(L"moneyfixlist") == Lines {L"The credits of all players are right."});

	RunAsAdmin(L"addcargo Anna commodity_gold 3");
	uint id = 0;
	REQUIRE(swscanf_s(RunAsAdmin(L"enumcargo Anna").back().c_str(), L"ID %u", &id) == 1);
	CHECK(RunAsAdmin(std::format(L"removecargo Anna {} 5", id)) == Lines {L"Removed 3 x Gold from the cargo of Anna."}); // there are no more
	CHECK(RunAsAdmin(std::format(L"removecargo Anna {} 5", id)).front().starts_with(L"Anna has no cargo with the ID"));

	CHECK(RunAsAdmin(L"kick Anna") == Lines {L"Kicked Anna."});
	CHECK(RunAsAdmin(L"rename Anna Cleo") == Lines {L"Renamed Anna to Cleo."});
	CHECK(RunAsAdmin(L"deletechar Cleo") == Lines {L"Deleted Cleo."});
}

TEST_CASE("Admins read whose ship they have destroyed")
{
	const Player bob(L"Bob");
	bob.Launch();
	CHECK(RunAsAdmin(L"kill Bob") == Lines {L"Destroyed the ship of Bob."});
}

TEST_CASE("Every error has a text")
{
	for (const auto error : magic_enum::enum_values<Error>())
		CHECK_MESSAGE(Hk::Err::ErrGetText(error) != Hk::Err::ErrGetText(Error::UnknownError), magic_enum::enum_name(error));
}

TEST_CASE("Only bases and systems that exist have a nickname")
{
	CHECK(Hk::Client::GetBaseNickByID(CreateID("li01_01_base")).value() == L"li01_01_base");
	CHECK(Hk::Client::GetBaseNickByID(CreateID("no_such_base")).has_error());
	CHECK(Hk::Client::GetSystemNickByID(CreateID("li01")).value() == L"li01");
	CHECK(Hk::Client::GetSystemNickByID(CreateID("no_such_system")).has_error());
}

TEST_CASE("A message to a system fails if there is no such system")
{
	const Player anna(L"Anna");
	CHECK(Hk::Message::MsgS(L"li01", L"Hello").has_value());
	CHECK(anna.Read() == Lines {L"CONSOLE: Hello"});
	CHECK(Hk::Message::MsgS(L"no_such_system", L"Hello").error() == Error::InvalidSystem);
	CHECK(Hk::Message::FMsgS(L"no_such_system", L"<TEXT>Hello</TEXT>").error() == Error::InvalidSystem);
	CHECK(anna.Read().empty());
}

TEST_CASE("Plugins read their settings again")
{
	const LoadedPlugin plugin("template");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/template 5") == Lines {L"You put in the following number: 5"});
	CHECK(plugin.ChangeSettings(R"({"overrideUserNumber": true})") == Lines {L"Template has read its settings again."});
	CHECK(anna.Say(L"/template 5").front().starts_with(L"The gods decided"));
	CHECK(RunAsAdmin(L"reloadplugin nothing") == Lines {L"There is no such plugin."});
}
