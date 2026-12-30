#include "Test.hpp"
#include "Commands/Commands.hpp"
#include "Features/PluginManager.hpp"

// Runs every command of FLHook and of all plugins, to find those that crash or fail. What a command does is tested elsewhere.

/**
 * @brief Finds something that fits an argument of a command.
 * @param argument The name of the argument, for example "amount".
 * @return The example.
 */
static std::wstring GetExample(const std::wstring& argument)
{
	static const std::vector<std::pair<std::wstring, std::wstring>> examples = {
	    {L"one/all", L"all"},
	    {L"player", L"Bob"},
	    {L"character", L"Bob"},
	    {L"name", L"Bob"},
	    {L"on/off", L"on"},
	    {L"base", L"Newark Station"},
	    {L"system", L"li01"},
	    {L"item", L"commodity_gold"},
	    {L"good", L"commodity_gold"},
	    {L"plugin", L"template"},
	    {L"rights", L"msg"},
	};
	for (const auto& [part, example] : examples)
	{
		if (argument.find(part) != std::wstring::npos)
			return example;
	}
	return L"1";
}

/**
 * @brief Types a command with an example for each argument.
 * @param syntax The command. The optional arguments are in [ ].
 * @param withOptionalArguments Whether they are typed as well.
 * @return What a player would type.
 */
static std::wstring GetText(const std::wstring& syntax, bool withOptionalArguments)
{
	std::wstring text;
	for (size_t i = 0; i < syntax.size(); i++)
	{
		if (syntax[i] != L'<' && syntax[i] != L'[')
		{
			text += syntax[i];
			continue;
		}

		const auto end = syntax.find(syntax[i] == L'<' ? L'>' : L']', i);
		if (syntax[i] == L'<' || withOptionalArguments)
			text += GetExample(syntax.substr(i + 1, end - i - 1));
		i = end;
	}
	return text;
}

/**
 * @brief Checks that FLHook has not written about an error.
 * @param command The command, which is shown if it has.
 */
static void CheckConsole(const std::wstring& command)
{
	for (const auto& line : TakeConsole())
		CHECK_MESSAGE(line.find("ERR") == std::string::npos, command, ": ", line);
}

/**
 * @brief Runs all commands, with and without the optional arguments.
 * @param player The player who types them.
 */
static void RunAll(const Player& player)
{
	for (const auto* command : GetPlayerCommands())
	{
		for (const bool withOptionalArguments : {false, true})
		{
			const auto text = GetText(command->Syntax(), withOptionalArguments);
			INFO("command: ", text);
			CHECK_FALSE(player.Say(text).empty());
			CheckConsole(text);
		}
	}

	for (const auto* command : GetAdminCommands())
	{
		if (command->names.front() == L"shutdown") // needs the window of FLServer.exe
			continue;

		for (const bool withOptionalArguments : {false, true})
		{
			const auto text = GetText(command->Syntax(), withOptionalArguments);
			INFO("admin command: ", text);
			(void)RunAsAdmin(text);
			CheckConsole(text);
		}
	}
}

TEST_CASE("Every command works")
{
	(void)TakeConsole(); // of the tests before this one
	std::vector<std::unique_ptr<LoadedPlugin>> plugins;
	for (const auto& file : std::filesystem::directory_iterator("plugins"))
	{
		if (file.path().extension() == ".dll")
			plugins.push_back(std::make_unique<LoadedPlugin>(file.path().stem().string()));
	}
	CheckConsole(L"loading the plugins");
	for (const auto& plugin : *PluginManager::Get())
		CHECK_MESSAGE(!plugin->description.empty(), plugin->name, " has no description");

	const Player anna(L"Anna");
	const Player bob(L"Bob");
	SUBCASE("on a base")
	{
		RunAll(anna);
	}
	SUBCASE("in space")
	{
		anna.Launch();
		bob.Launch();
		RunAll(anna);
	}
}
