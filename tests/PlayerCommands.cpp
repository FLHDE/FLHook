#include "Test.hpp"

TEST_CASE("Players can read what others write")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");

	CHECK(anna.Say(L"Hello") == Lines {L"Anna: Hello"});
	CHECK(bob.Read() == Lines {L"Anna: Hello"});
}

TEST_CASE("Help only lists commands that a player can type")
{
	const LoadedPlugin plugin("template");
	const Player anna(L"Anna");

	const Lines help = anna.Say(L"/help");
	CHECK(help.size() > 5);
	for (const auto& line : help)
		CHECK(line.find(L"/<") == std::wstring::npos);
}

TEST_CASE("A page of /help fits into the chat, which shows 24 small lines")
{
	const Player anna(L"Anna");
	const Lines help = anna.Say(L"/help");
	CHECK(help.size() + 1 == 23); // with the command itself, which Say() leaves out
	CHECK(help.front().starts_with(L"Commands (page 1 of "));
	CHECK(help.back() == L"Use /help 2 for the next page, or /help <command> for details.");
}

TEST_CASE("Commands can be switched off")
{
	const LoadedPlugin plugin("template");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/help template") == Lines {L"/template <number>", L"Outputs a user provided non-zero number."});

	auto& disabled = FLHookConfig::Get()->general.disabledCommands;
	disabled = {L"Template", L"/set"};
	const auto isUnknown = [&anna](const std::wstring& text) {
		return anna.Say(text).front().starts_with(L"There is no command /");
	};
	CHECK(isUnknown(L"/template 5"));
	CHECK(isUnknown(L"/set diemsg all"));
	CHECK(isUnknown(L"/help template"));
	CHECK_FALSE(anna.Say(L"/id").empty());
	disabled.clear();
}

TEST_CASE("Players can see the version of FLHook and the plugins")
{
	const LoadedPlugin plugin("template");
	const Player anna(L"Anna");

	const Lines info = anna.Say(L"/flhookinfo");
	REQUIRE(info.size() > 2);
	CHECK(info[0].starts_with(L"This server is running FLHook: HD Edition 20"));
	CHECK(info[1] == L"Running plugins:");
	CHECK(std::ranges::count(info, L"- Template") == 1);
}

TEST_CASE("Mistyped commands are not shown to the others")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");

	CHECK(anna.Say(L"/hlep me") == Lines {L"There is no command /hlep. Do you mean /help [page/command]?"});
	CHECK(anna.Say(L"/something") == Lines {L"There is no command /something. Type /help to see all commands."});
	CHECK(anna.Say(L".kick Bob") == Lines {L"There is no command .kick. Type /help to see all commands."}); // she is no admin
	CHECK(bob.Read().empty());

	CHECK(anna.Say(L"...") == Lines {L"Anna: ..."});
	CHECK(bob.Read() == Lines {L"Anna: ..."});
}

TEST_CASE("A mistyped command is answered with the one that is similar, or with the whole group")
{
	const LoadedPlugin bank("bank");
	const LoadedPlugin ships("ship_customization");
	const Player anna(L"Anna");

	// The first word is a command of its own
	const Lines change = {L"There is no command /engine chance. Do you mean /engine change <number>?"};
	CHECK(anna.Say(L"/engine chance 7") == change);
	CHECK(anna.Say(L"/engine  chance") == change);
	const Lines engine = anna.Say(L"/engine 7");
	REQUIRE(engine.size() == 3);
	CHECK(engine[0] == L"There is no command /engine 7. These are the ones that exist:");
	CHECK(engine[1].starts_with(L"/engine - "));
	CHECK(engine[2].starts_with(L"/engine change <number> - "));
	CHECK(anna.Say(L"/engin change 7") == Lines {L"There is no command /engin change. Do you mean /engine change <number>?"});
	CHECK(anna.Say(L"/help engin") == Lines {L"There is no command /engin. Do you mean /engine?"});

	// The first word is none
	CHECK(anna.Say(L"/bank depositt 5") == Lines {L"There is no command /bank depositt. Do you mean /bank deposit <amount>?"});
	CHECK(anna.Say(L"/bank abc").front() == L"There is no command /bank abc. These are the ones that exist:");
	CHECK(anna.Say(L"/bank").front().starts_with(L"/bank balance - "));

	// Both have arguments, and one has three words
	CHECK(anna.Say(L"/mail raed 3") == Lines {L"There is no command /mail raed. Do you mean /mail read <number>?"});
	CHECK(anna.Say(L"/mail delete al") == Lines {L"There is no command /mail delete al. Do you mean /mail delete all?"});

	// The name is right, and something else is wrong
	CHECK(anna.Say(L"/mail abc").front().ends_with(L" Usage: /mail [page]"));
	CHECK(anna.Say(L"/mail delete all 5") == Lines {L"That is too much. Usage: /mail delete all"});
	CHECK(anna.Say(L"/bank deposit").front().starts_with(L"Something is missing."));
	CHECK(anna.Say(L"/flhookinfo 5") == Lines {L"That is too much. Usage: /flhookinfo"});
}

/** @brief Somebody in New York and somebody in another system. */
struct TwoSystems
{
	const Player anna {L"Anna"};
	const Player bob {L"Bob"};

	TwoSystems()
	{
		Players[bob.client].systemId = CreateID("li03");
		FLHookConfig::Get()->messages.defaultChat = FLHookConfig::ChatRange::System;
		(void)bob.Read();
	}
	~TwoSystems()
	{
		// The game still has the player in the list of this system. It crashes later if it can't remove them from there when they leave.
		Players[bob.client].systemId = Players[anna.client].systemId;
		FLHookConfig::Get()->messages.defaultChat = FLHookConfig::ChatRange::Universe;
		FLHookConfig::Get()->general.disabledCommands.clear();
		FLHookConfig::Get()->messages.suppressInvalidCommands = true;
	}
	TwoSystems(const TwoSystems&) = delete;
	TwoSystems& operator=(const TwoSystems&) = delete;
};

TEST_CASE("Players can write to everyone")
{
	const TwoSystems players;
	const auto& [anna, bob] = players;

	CHECK(anna.Say(L"/u Hello") == Lines {L"Anna: Hello"});
	CHECK(bob.Read() == Lines {L"Anna: Hello"});
	CHECK(anna.Say(L"/Universe Hello & <b>") == Lines {L"Anna: Hello & <b>"});
	CHECK(bob.Read() == Lines {L"Anna: Hello & <b>"});
	CHECK(anna.Say(L"/u") == Lines {L"Something is missing. Usage: /universe <message>"});

	bob.Say(L"/ignore Anna");
	bob.Say(L"/ignore tag console"); // nobody can ignore the admins
	anna.Say(L"/u Hello");
	CHECK(bob.Read().empty());
	RunAsAdmin(L"msg Bob Hello");
	RunAsAdmin(L"msgu Hello");
	CHECK(bob.Read().size() == 2);
}

TEST_CASE("Normal chat can go to everyone")
{
	const TwoSystems players;
	const auto& [anna, bob] = players;

	anna.Say(L"Hello");
	CHECK(bob.Read().empty());

	FLHookConfig::Get()->messages.defaultChat = FLHookConfig::ChatRange::Universe;
	CHECK(anna.Say(L"Hello") == Lines {L"Anna: Hello"});
	CHECK(bob.Read() == Lines {L"Anna: Hello"});
	CHECK(anna.Say(L"/s Hello") == Lines {L"Anna: Hello"});
	CHECK(anna.Say(L"/system Hello") == Lines {L"Anna: Hello"});
	CHECK(bob.Read().empty());

	// Who doesn't want to read the other systems doesn't write to them either, but still reads the own one
	CHECK(bob.Say(L"/set universechat off") == Lines {L"You only read messages from your own system now."});
	anna.Say(L"Hello");
	CHECK(bob.Read().empty());
	CHECK(bob.Say(L"Hello") == Lines {L"Bob: Hello"});
	CHECK(anna.Read().empty());
	CHECK(bob.Say(L"/u Hello") == Lines {L"Bob: Hello"});
	CHECK(anna.Read() == Lines {L"Bob: Hello"});
	Hk::Message::MsgU(L"From an admin");
	CHECK(bob.Read().size() == 1);
	const Player carl(L"Carl");
	Players[bob.client].systemId = Players[carl.client].systemId;
	carl.Say(L"Hello");
	CHECK(bob.Read() == Lines {L"Carl: Hello"});
}

/**
 * @brief Checks whether /help lists a command.
 * @param player The player who types it.
 * @param command The command.
 * @return True if it is on one of the pages.
 */
static bool IsInHelp(const Player& player, const std::wstring& command)
{
	for (int page = 1;; page++)
	{
		const Lines lines = player.Say(std::format(L"/help {}", page));
		if (std::ranges::any_of(lines, [&command](const std::wstring& line) { return line.starts_with(command); }))
			return true;
		if (lines.size() < 2 || lines.back() == L"Use /help <command> for details.")
			return false;
	}
}

TEST_CASE("Help leaves out /universe for those who write to everyone anyway")
{
	const TwoSystems players;
	const auto& anna = players.anna;
	CHECK(IsInHelp(anna, L"/universe <message>")); // the normal chat goes to the system

	FLHookConfig::Get()->messages.defaultChat = FLHookConfig::ChatRange::Universe;
	CHECK_FALSE(IsInHelp(anna, L"/universe <message>"));
	CHECK(IsInHelp(anna, L"/set universechat"));
	CHECK(anna.Say(L"/help universe").front() == L"/universe <message>");
	CHECK(anna.Say(L"/u Hello") == Lines {L"Anna: Hello"});

	// Then the normal chat only goes to the own system
	anna.Say(L"/set universechat off");
	CHECK(IsInHelp(anna, L"/universe <message>"));
}

TEST_CASE("Writing to everyone can be switched off")
{
	const TwoSystems players;
	const auto& [anna, bob] = players;
	const Lines refusal = {L"You can't write to the whole universe on this server."};

	FLHookConfig::Get()->general.disabledCommands = {L"/universe"};
	FLHookConfig::Get()->messages.suppressInvalidCommands = false; // the game itself has these commands too
	CHECK(anna.Say(L"/u Hello") == refusal);
	CHECK(anna.Say(L"/Universe Hello") == refusal);
	CHECK(anna.Say(L"Hello", SpecialChatIds::UNIVERSE) == refusal); // a changed game could send this
	CHECK(bob.Read().empty());

	// The normal chat is another setting
	FLHookConfig::Get()->messages.defaultChat = FLHookConfig::ChatRange::Universe;
	anna.Say(L"Hello");
	CHECK(bob.Read() == Lines {L"Anna: Hello"});
	Hk::Message::MsgU(L"From an admin");
	CHECK(bob.Read().size() == 1);
}

TEST_CASE("Players can ignore others")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");

	CHECK(anna.Say(L"/ignore Bob") == Lines {L"You now ignore Bob."});
	CHECK(anna.Say(L"/ignore tag [LN] private") == Lines {L"You now ignore everyone with [LN] in their name (only private messages)."});
	const Lines list = {
	    L"You ignore:", L"1 = Bob", L"2 = everyone with [LN] in their name (only private messages)", L"Type /unignore and a number to read them again."};
	CHECK(anna.Say(L"/ignore") == list);
	bob.Say(L"Hello");
	CHECK(anna.Read().empty());

	CHECK(anna.Say(L"/unignore 1") == Lines {L"You no longer ignore Bob."});
	bob.Say(L"Hello");
	CHECK(anna.Read() == Lines {L"Bob: Hello"});
	CHECK(anna.Say(L"/unignore 2") == Lines {L"There is no number 2 in your list. Type /ignore to see it."});
}

TEST_CASE("Players can give credits to others")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	RunAsAdmin(L"setcash Anna 2000000");

	CHECK(anna.Say(L"/givecash Bob 1.5m") == Lines {L"You have given 1,500,000 credits to Bob."});
	CHECK(bob.Read() == Lines {L"Anna has given you 1,500,000 credits."});
	CHECK(Hk::Player::GetCash(anna.client).value() == 500000);
	CHECK(Hk::Player::GetCash(bob.client).value() == 1501000);

	anna.Say(L"/givecash Bob 500001");
	CHECK(Hk::Player::GetCash(anna.client).value() == 500000);

	RunAsAdmin(L"setcash Bob 999999999");
	CHECK(anna.Say(L"/givecash Bob 1") == Lines {L"That is more than a character can have. You still have your credits."});
	CHECK(Hk::Player::GetCash(anna.client).value() == 500000);
	CHECK(Hk::Player::GetCash(bob.client).value() == 999999999);
}

TEST_CASE("Players can get credits while their game still loads")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	(void)RunAsAdmin(L"setcash Bob 1000");
	anna.Launch();
	Wait(1);

	anna.GoToCharacterList();
	Wait(1);
	anna.Select(L"Anna"); // appears in space again when the game has loaded
	const uint cash = Hk::Player::GetCash(anna.client).value();
	(void)bob.Say(L"/givecash Anna 100");
	CHECK(Hk::Player::GetCash(anna.client).value() == cash + 100);

	// They are only in space, and not on their last base too
	anna.Launch();
	Wait(5);
	CHECK(FindShip(GetShip(anna)) != nullptr);
	CHECK(Hk::Player::GetCurrentBase(anna.client).has_error());
}
