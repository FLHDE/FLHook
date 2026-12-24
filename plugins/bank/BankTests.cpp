#include "Test.hpp"

TEST_CASE("Bank: credits stay in the bank if the character can't have that many")
{
	const LoadedPlugin plugin("bank");
	const Player anna(L"Anna");
	RunAsAdmin(L"setcash Anna 999999999");
	CHECK(anna.Say(L"/bank deposit 1000") == Lines {L"Deposited 1,000 credits. Your bank now has 1,000."});
	RunAsAdmin(L"addcash Anna 500");
	CHECK(anna.Say(L"/bank withdraw 1000") == Lines {L"That is more than a character can have."});
	CHECK(anna.Say(L"/bank withdraw 500") == Lines {L"Withdrew 500 credits. Your bank now has 500."});
}
