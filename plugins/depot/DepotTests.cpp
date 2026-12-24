#include "Test.hpp"

TEST_CASE("Depot: players can store cargo and get it back")
{
	const LoadedPlugin plugin("depot");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/depot store") == Lines {L"You have nothing that you could store."});

	RunAsAdmin(L"addcargo Anna commodity_gold 3");
	CHECK(anna.Say(L"/depot store") == Lines {L"1 = 3 x Gold", L"Type /depot store and a number to store something."});
	CHECK(anna.Say(L"/depot store 1 4") == Lines {L"You only have 3 of this."});
	CHECK(anna.Say(L"/depot store 1 2") == Lines {L"Stored 2. The depot now has 2 of this."});
	CHECK(anna.Say(L"/depot") == Lines {L"1 = 2 x Gold", L"Type /depot withdraw and a number to get something."});
	CHECK(anna.Say(L"/depot all") == Lines {L"Planet Manhattan: 1 kind of item"});

	CHECK(anna.Say(L"/depot withdraw 2") == Lines {L"There is no number 2 in the list. Type /depot to see it."});
	CHECK(anna.Say(L"/depot withdraw 1 5") == Lines {L"Withdrew 2 x Gold."});
	CHECK(anna.Say(L"/depot store").front() == L"1 = 3 x Gold");
	CHECK(anna.Say(L"/depot all") == Lines {L"You have nothing in the depots."});
}
