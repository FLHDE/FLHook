#include "Test.hpp"

// Programs that use the admin socket read these answers, so they have to stay the same.

//! The host name of this computer can be anything
static Lines WithoutHostNames(Lines lines)
{
	for (auto& line : lines)
	{
		for (const auto& [before, after] : {std::pair {L"host=", L" ping"}, std::pair {L"Host: ", L", Ping"}})
		{
			if (const auto start = line.find(before); start != std::wstring::npos)
				line.erase(start + wcslen(before), line.find(after, start) - start - wcslen(before));
		}
	}
	return lines;
}

TEST_CASE("Admins can list the players")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.Launch();
	const std::wstring annasInfo = std::format(L"charname=Anna clientid={} ip=127.0.0.1 host= ping=50 base=li01_01_base system=li01", anna.client);
	const std::wstring bobsInfo = std::format(L"charname=Bob clientid={} ip=127.0.0.1 host= ping=50 base= system=li01", bob.client);

	CHECK(WithoutHostNames(RunAsAdmin(L"getplayers")) == Lines {annasInfo, bobsInfo, L"OK"});
	CHECK(WithoutHostNames(RunAsAdmin(L"getplayerinfo Anna")) == Lines {annasInfo});
	CHECK(WithoutHostNames(RunAsAdmin(std::format(L"getplayerinfo$ {}", bob.client))) == Lines {bobsInfo});
	CHECK(RunAsAdmin(L"getclientid Bob") == Lines {std::format(L"clientid={}\nOK\n", bob.client)});
	CHECK(RunAsAdmin(L"isonserver Bob") == Lines {L"onserver=yesOK\n"});
}

TEST_CASE("Admins can change the credits of a character")
{
	const Player anna(L"Anna");
	CHECK(RunAsAdmin(L"setcash Anna 5000") == Lines {L"cash=5000\nOK\n"});
	CHECK(RunAsAdmin(L"addcash Anna 1000") == Lines {L"cash=6000\nOK\n"});
	CHECK(Hk::Player::GetCash(anna.client).value() == 6000);

	anna.Leave();
	CHECK(RunAsAdmin(L"addcash Anna 1") == Lines {L"cash=6001\nOK\n"});
	CHECK(RunAsAdmin(L"getcash Anna") == Lines {L"cash=6001\nOK\n"});
}

TEST_CASE("Admins can beam a player to a base by its name")
{
	const Player anna(L"Anna");
	CHECK(RunAsAdmin(L"beam Anna Newark") == Lines {L"ERR: Player not in space"});

	anna.Launch();
	CHECK(RunAsAdmin(L"beam Anna Nowhere") == Lines {L"ERR: Invalid base provided"});
	CHECK(RunAsAdmin(L"beam Anna Newark") == Lines {L"Moved to Newark Station\nOK"});

	// There is another Planet Manhattan, which is not in space
	CHECK(RunAsAdmin(L"beam Anna Manhattan") == Lines {L"Moved to Planet Manhattan\nOK"});
}

TEST_CASE("Admins can change the cargo of a player")
{
	const Player anna(L"Anna");
	CHECK(RunAsAdmin(L"enumcargo Anna") == Lines {L"remainingholdsize=50", L"OK"});
	CHECK(RunAsAdmin(L"addcargo Anna commodity_gold 3") == Lines {L"OK"});

	const auto cargo = RunAsAdmin(L"enumcargo Anna");
	REQUIRE(cargo.size() == 3);
	CHECK(cargo[0] == L"remainingholdsize=47");
	uint id = 0;
	uint item = 0;
	int count = 0;
	REQUIRE(swscanf_s(cargo[1].c_str(), L"id=%u archid=%u count=%d", &id, &item, &count) == 3);
	CHECK(item == CreateID("commodity_gold"));
	CHECK(count == 3);

	CHECK(RunAsAdmin(std::format(L"removecargo Anna {} 1", id)) == Lines {L"OK"});
	CHECK(RunAsAdmin(L"enumcargo Anna").front() == L"remainingholdsize=48");
}

TEST_CASE("Admins can change a reputation")
{
	const Player anna(L"Anna");
	CHECK(RunAsAdmin(L"setrep Anna li_n_grp 0.5") == Lines {L"OK"});
	CHECK(RunAsAdmin(L"getrep Anna li_n_grp") == Lines {L"feelings=0.5", L"OK"});
}

TEST_CASE("Admins can rename and delete characters")
{
	const Player anna(L"Anna");
	RunAsAdmin(L"setcash Anna 1234");
	CHECK(RunAsAdmin(L"rename Anna Cleo") == Lines {L"OK"});
	CHECK(RunAsAdmin(L"getcash Anna").front().starts_with(L"ERR"));
	CHECK(RunAsAdmin(L"getcash Cleo") == Lines {L"cash=1234\nOK\n"});

	CHECK(RunAsAdmin(L"deletechar Cleo") == Lines {L"OK"});
	CHECK(RunAsAdmin(L"getcash Cleo").front().starts_with(L"ERR"));
}
