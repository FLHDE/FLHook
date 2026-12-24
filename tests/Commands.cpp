#include "Test.hpp"
#include "Features/Commands.hpp"

static std::wstring called;

static void Give(ClientId client, const OnlinePlayer& player, Credits amount, std::optional<bool> quietly)
{
	called = std::format(L"{} gives {} {}{}", client, player.name, amount.value, quietly.value_or(false) ? L" quietly" : L"");
}

static const Command give = PlayerCommand(L"/give", L"<player> <amount> [on/off]", Give, L"");

//! Returns what the function was called with, or else what the player is told.
static std::wstring Run(const std::wstring& arguments)
{
	called.clear();
	const auto mistake = RunCommand(give, arguments, 1, nullptr);
	return mistake.empty() ? called : mistake;
}

TEST_CASE("Commands read their arguments")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");

	CHECK(Run(L" Bob 500") == L"1 gives Bob 500");
	CHECK(Run(L"  Bob   1,500,000  on ") == L"1 gives Bob 1500000 quietly");
	CHECK(Run(L" Bob 1.1m") == L"1 gives Bob 1100000");
	CHECK(Run(L" Bob 5k off") == L"1 gives Bob 5000");
}

TEST_CASE("Commands explain mistakes")
{
	const Player anna(L"Anna");

	const std::wstring usage = L" Usage: /give <player> <amount> [on/off]";
	CHECK(Run(L"") == L"Something is missing." + usage);
	CHECK(Run(L" Anna 1 on 2") == L"That is too much." + usage);
	CHECK(Run(L" Cleo 1") == L"Cleo is not online." + usage);
	CHECK(Run(L" Anna 1.5") == L"'1.5' is not an amount of credits." + usage);
	CHECK(Run(L" Anna 1,5") == L"'1,5' is not an amount of credits." + usage);
	CHECK(Run(L" Anna 5g") == L"'5g' is not an amount of credits." + usage);
	CHECK(Run(L" Anna 5000000000") == L"'5000000000' is not an amount of credits." + usage);
	CHECK(Run(L" Anna 5 maybe") == L"'maybe' is not on or off." + usage);
}

TEST_CASE("The longest name of a command counts")
{
	const std::vector commands = {
	    PlayerCommand(
	        L"/maildel", L"", +[](ClientId) {}, L""),
	    PlayerCommand(
	        L"/maildel all", L"", +[](ClientId) {}, L""),
	    PlayerCommand(
	        L"/s<0-9>", L"", +[](ClientId, uint) {}, L""),
	};
	const auto find = [&commands](const std::wstring& text) -> std::wstring {
		const auto found = FindCommand({&commands}, text);
		return found.command ? found.command->names.front() : L"";
	};

	CHECK(find(L"/maildel 5") == L"/maildel");
	CHECK(find(L"/MailDel All") == L"/maildel all");
	CHECK(find(L"/maildelete") == L"");
	CHECK(find(L"/s5") == L"/s<0-9>");
	CHECK(find(L"/s") == L"");
}
