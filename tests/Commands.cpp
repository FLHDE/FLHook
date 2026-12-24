#include "Test.hpp"
#include "Commands/Commands.hpp"

static std::wstring called;

/**
 * @brief The function of the command in these tests. Writes down what it was called with.
 * @param client Who has typed the command.
 * @param player The first argument.
 * @param amount The second argument.
 * @param quietly The third argument, which is optional.
 */
static void Give(ClientId client, const OnlinePlayer& player, Credits amount, std::optional<bool> quietly)
{
	called = std::format(
	    L"{} gives {} {}{}", Hk::Client::GetCharacterNameByID(client).value(), player.name, amount.value, quietly.value_or(false) ? L" quietly" : L"");
}

static const Command give = PlayerCommand(L"/give", L"<player> <amount> [on/off]", Give, L"");

/**
 * @brief Runs the command.
 * @param player Who types it.
 * @param arguments What is typed after its name.
 * @return What the function was called with, or what is wrong with the arguments.
 */
static std::wstring Run(const Player& player, const std::wstring& arguments)
{
	called.clear();
	const auto mistake = RunCommand(give, arguments, player.client, nullptr);
	return mistake.empty() ? called : mistake;
}

TEST_CASE("Commands read their arguments")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");

	CHECK(Run(anna, L" Bob 500") == L"Anna gives Bob 500");
	CHECK(Run(anna, L"  Bob   1,500,000  on ") == L"Anna gives Bob 1500000 quietly");
	CHECK(Run(anna, L" Bob 1.1m") == L"Anna gives Bob 1100000");
	CHECK(Run(anna, L" Bob 5k off") == L"Anna gives Bob 5000");
}

TEST_CASE("Commands explain mistakes")
{
	const Player anna(L"Anna");

	const std::wstring usage = L" Usage: /give <player> <amount> [on/off]";
	CHECK(Run(anna, L"") == L"Something is missing." + usage);
	CHECK(Run(anna, L" Anna 1 on 2") == L"That is too much." + usage);
	CHECK(Run(anna, L" Cleo 1") == L"Cleo is not online." + usage);
	CHECK(Run(anna, L" Anna 1.5") == L"'1.5' is not an amount of credits." + usage);
	CHECK(Run(anna, L" Anna 1,5") == L"'1,5' is not an amount of credits." + usage);
	CHECK(Run(anna, L" Anna 5g") == L"'5g' is not an amount of credits." + usage);
	CHECK(Run(anna, L" Anna 5000000000") == L"'5000000000' is not an amount of credits." + usage);
	CHECK(Run(anna, L" Anna 5 maybe") == L"'maybe' is not on or off." + usage);
}

TEST_CASE("A player can be named by a part of the name, or by the ID")
{
	const Player anna(L"Anna");
	const Player bob(L"Bobby");
	const Player cleo(L"Cleo[LN]");
	const Player dora(L"Dora[LN]");

	CHECK(Run(anna, L" bob 5") == L"Anna gives Bobby 5");
	CHECK(Run(anna, std::format(L" {} 5", bob.client)) == L"Anna gives Bobby 5");
	CHECK(Run(anna, L" me 5") == L"Anna gives Anna 5");
	CHECK(Run(anna, L" target 5").starts_with(L"You have not targeted a player."));
	CHECK(Run(anna, L" 200 5").starts_with(L"There is no player with the ID 200."));
	CHECK(Run(anna, L" [ln] 5").starts_with(std::format(L"Several players have [ln] in their name: Cleo[LN] ({}), Dora[LN] ({}).", cleo.client, dora.client)));

	// What can't be undone is not done for somebody who only has a similar name
	called.clear();
	const auto mistake = RunCommand(CannotBeUndone(give), L" bob 5", anna.client, nullptr);
	CHECK(mistake.starts_with(std::format(L"bob is not online. Do you mean Bobby ({})?", bob.client)));
	CHECK(called.empty());
}

TEST_CASE("A number that is a name and also an ID is never taken for the wrong player")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const auto idOfBob = std::to_wstring(bob.client);
	{
		const Player number(idOfBob);
		CHECK(Run(anna, std::format(L" {} 5", idOfBob))
		        .starts_with(
		            std::format(L"{} is the name of one player and the ID of another. Type Bob for the one with the ID, or {} for the one with the name.",
		                idOfBob,
		                number.client)));
		CHECK(Run(anna, std::format(L" {} 5", number.client)) == std::format(L"Anna gives {} 5", idOfBob));
		CHECK(Run(anna, L" Bob 5") == L"Anna gives Bob 5");
	}
	CHECK(Run(anna, L" 255 5").starts_with(L"There is no player with the ID 255."));
	const Player other(L"255");
	CHECK(Run(anna, L" 255 5") == L"Anna gives 255 5");
}

TEST_CASE("The longest name of a command counts")
{
	const std::vector commands = {
	    PlayerCommand(
	        L"/mail delete", L"", +[](ClientId) {}, L""),
	    PlayerCommand(
	        L"/mail delete all", L"", +[](ClientId) {}, L""),
	    PlayerCommand(
	        L"/s<0-9>", L"", +[](ClientId, uint) {}, L""),
	};
	const auto find = [&commands](const std::wstring& text) -> std::wstring {
		const auto found = FindCommand({&commands[0], &commands[1], &commands[2]}, text);
		return found.command ? found.command->names.front() : L"";
	};

	CHECK(find(L"/mail delete 5") == L"/mail delete");
	CHECK(find(L"/Mail Delete All") == L"/mail delete all");
	CHECK(find(L"/mail deleted") == L"");
	CHECK(find(L"/s5") == L"/s<0-9>");
	CHECK(find(L"/s") == L"");
}
