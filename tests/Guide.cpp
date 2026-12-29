#include "Test.hpp"
#include "Commands/Commands.hpp"
#include "Features/PluginManager.hpp"
#include "Window/SettingValues.hpp"

#include <regex>
#include <set>

// The guide for admins in the folder docs. Its tables of settings, commands and plugins are made from the code. They are between two comments that
// GitHub does not show, for example "<!-- settings of bank -->" and "<!-- end -->". These tests fail if they are out of date. "Updating the Guide" in
// docs/CONTRIBUTING.md tells how to update them.

using nlohmann::json;
using Kind = SettingInfo::Kind;

namespace
{
	const std::filesystem::path docs = DOCS_FOLDER;
	const std::string END = "<!-- end -->";

	/** @brief All plugins with their default settings. */
	struct AllPlugins
	{
		std::vector<std::unique_ptr<LoadedPlugin>> plugins;

		/** @brief Loads all plugins. */
		AllPlugins()
		{
			for (const auto& file : std::filesystem::directory_iterator("plugins"))
			{
				if (file.path().extension() == ".dll" && file.path().stem() != "template")
					plugins.push_back(std::make_unique<LoadedPlugin>(file.path().stem().string()));
			}
		}
	};

	/**
	 * @brief Reads a file.
	 * @param path The path of the file.
	 * @return The text.
	 */
	std::string Read(const std::filesystem::path& path)
	{
		std::ifstream file(path, std::ios::binary);
		return {std::istreambuf_iterator<char>(file), {}};
	}

	/**
	 * @brief Finds the pages of the guide.
	 * @return The files.
	 */
	std::vector<std::filesystem::path> GetPages()
	{
		std::vector<std::filesystem::path> pages;
		for (const auto& file : std::filesystem::recursive_directory_iterator(docs))
		{
			if (file.path().extension() == ".md")
				pages.push_back(file.path());
		}
		return pages;
	}

	/**
	 * @brief Finds a plugin. Throws an exception if it does not exist.
	 * @param shortName The name of its page in the guide.
	 * @return The plugin.
	 */
	std::shared_ptr<PluginData> FindPlugin(const std::string& shortName)
	{
		const auto plugin = std::ranges::find(*PluginManager::Get(), shortName, &PluginData::shortName);
		if (plugin == PluginManager::Get()->end())
			throw std::runtime_error("The guide has something about a plugin that does not exist: " + shortName);
		return *plugin;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Markdown
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Changes a text for the cell of a table.
	 * @param text The text.
	 * @return The new text.
	 */
	std::string Escape(const std::string& text)
	{
		std::string escaped;
		for (const char c : text)
		{
			if (c == '\n')
				escaped += "<br>";
			else if (c == '<')
				escaped += "&lt;";
			else if (c == '>')
				escaped += "&gt;";
			else
				escaped += std::string("|*_`\\").find(c) == std::string::npos ? std::string(1, c) : std::string("\\") + c;
		}
		return escaped;
	}

	/**
	 * @brief Shows a text as code.
	 * @param text The text.
	 * @return The new text.
	 */
	std::string Code(const std::string& text)
	{
		return "`" + ReplaceStr(text, std::string("|"), std::string("\\|")) + "`";
	}

	/**
	 * @brief Puts several texts together.
	 * @param texts The texts.
	 * @param separator What is between them.
	 * @param limit How many of them are shown. For the rest there is only their number.
	 * @return The new text.
	 */
	std::string Join(const std::vector<std::string>& texts, const std::string& separator, size_t limit = SIZE_MAX)
	{
		std::string result;
		for (size_t i = 0; i < std::min(texts.size(), limit); i++)
			result += (i ? separator : "") + texts[i];
		return texts.size() > limit ? std::format("{} and {} more", result, texts.size() - limit) : result;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Settings
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Checks whether a setting fits into one line of a table. All others get a table of their own.
	 * @param info The description of the setting.
	 * @return True if that is the case.
	 */
	bool FitsIntoLine(const SettingInfo& info)
	{
		return Window::IsSimple(info) || (info.kind == Kind::Map && info.parts.front().kind != Kind::Group && Window::IsSimple(info.parts.front()));
	}

	/**
	 * @brief Finds the name of a setting in the window.
	 * @param info The description of the setting.
	 * @return The name.
	 */
	std::string GetName(const SettingInfo& info)
	{
		return WStringToUtf8(Window::GetName(info));
	}

	/**
	 * @brief Describes the default value of a setting.
	 * @param info The description of the setting.
	 * @param value The value.
	 * @return The text for the guide.
	 */
	std::string DescribeValue(const SettingInfo& info, const json& value)
	{
		constexpr size_t MANY = 6;

		std::vector<std::string> texts;
		switch (info.kind)
		{
			case Kind::Switch:
				return value.get<bool>() ? "`true`" : "`false`";
			case Kind::List:
				for (const auto& item : value)
					texts.push_back(DescribeValue(info.parts.front(), item));
				return texts.empty() ? "nothing" : Join(texts, ", ", MANY);
			case Kind::Map:
				for (const auto& [key, item] : value.items())
					texts.push_back(Code(key) + ": " + DescribeValue(info.parts.front(), item));
				return texts.empty() ? "nothing" : Join(texts, "<br>", MANY);
			case Kind::Group:
				for (const auto& part : info.parts)
					texts.push_back(GetName(part) + ": " + DescribeValue(part, value.at(part.name)));
				return Join(texts, "<br>");
			default:
				const auto text = WStringToUtf8(Window::ToText(info, value));
				return text.empty() ? "nothing" : Code(text);
		}
	}

	/**
	 * @brief Describes what the help of a setting does not say, because the window shows it in another way.
	 * @param info The description of the setting.
	 * @return The text for the guide.
	 */
	std::string DescribeLimits(const SettingInfo& info)
	{
		constexpr double NO_LIMIT = 2147483647; // larger limits are only those of the type
		if (info.kind == Kind::Choice)
		{
			std::vector<std::string> names;
			names.reserve(info.choices.size());
			for (const auto& choice : info.choices)
				names.push_back(WStringToUtf8(Window::GetReadableName(choice)));
			return "It can be " + Join(names, ", ") + ".";
		}
		if (info.kind != Kind::Number && info.kind != Kind::Decimal)
			return "";
		if (info.maximum < NO_LIMIT)
			return std::format("From {} to {:.10g}.", info.minimum, info.maximum);
		return info.minimum > 0 ? std::format("At least {}.", info.minimum) : "";
	}

	/**
	 * @brief Describes a setting.
	 * @param info The description of the setting.
	 * @return The text for the guide.
	 */
	std::string DescribeSetting(const SettingInfo& info)
	{
		std::vector<std::string> texts;
		const auto add = [&texts](const std::string& text) {
			if (!text.empty())
				texts.push_back(Escape(text));
		};
		add(info.help);
		if (const auto limits = DescribeLimits(info); info.help.find(limits) == std::string::npos)
			add(limits);
		if (info.kind == Kind::Map && FitsIntoLine(info) && !info.keyName.empty() && !info.parts.front().name.empty())
			add(std::format("It has a list with these two columns: {}, {}.", info.keyName, info.parts.front().name));
		if (info.kind == Kind::Group && FitsIntoLine(info))
		{
			for (const auto& part : info.parts)
			{
				if (!part.help.empty())
					add(GetName(part) + ": " + part.help);
			}
		}
		return Join(texts, " ");
	}

	/** @brief Where in the page something is. */
	struct Place
	{
		std::string heading; // for example ##
		std::string path;    // the settings that it is part of, for example "Messages > Styles"
	};

	// This and AddSection call each other, so it is explained below
	void AddSettings(
	    const SettingInfo& group, const json& values, const std::string& valueTitle, const Place& place, std::string& text, const std::string& firstRow = "");

	/**
	 * @brief Adds a setting that has its own table.
	 * @param info The description of the setting.
	 * @param value The default value.
	 * @param parent Where the setting belongs.
	 * @param text The page.
	 */
	void AddSection(const SettingInfo& info, const json& value, const Place& parent, std::string& text)
	{
		const Place place = {parent.heading, parent.path.empty() ? GetName(info) : parent.path + " > " + GetName(info)};
		text += std::format("\n{} {}\n\n", place.heading, place.path);
		text += std::format("`{}`: {}", info.name, DescribeSetting(info));
		if (info.kind == Kind::Group)
			return AddSettings(info, value, "Default", place, text);

		// The settings of the first entry are the example
		const bool isMap = info.kind == Kind::Map;
		const bool hasLists = isMap && info.parts.front().kind == Kind::List;
		const auto& item = hasLists ? info.parts.front().parts.front() : info.parts.front();
		if (item.kind != Kind::Group)
		{
			text += std::format(" By default: {}\n", DescribeValue(info, value));
			return;
		}
		const auto entries = hasLists && !value.empty() ? *value.begin() : value;
		std::string nameRow;
		if (isMap)
		{
			const auto name = info.keyName.empty() ? Window::GetListName(info.list) : info.keyName;
			nameRow = std::format("| **{}** | The name of the entry in the file. | {} |\n", name, value.empty() ? "" : Code(value.begin().key()));
		}
		text += hasLists ? " Each entry has a name, and a list with these settings:" : " Each entry has these settings:";
		AddSettings(item, entries.empty() ? item.initial : *entries.begin(), entries.empty() ? "Default" : "Example", place, text, nameRow);
	}

	/**
	 * @brief Adds a table with settings, and after it those that have a table of their own.
	 * @param group The group with the settings.
	 * @param values The values that the table shows.
	 * @param valueTitle The title of the column with the values.
	 * @param place Where the table belongs.
	 * @param text The page.
	 * @param firstRow A row above the settings.
	 */
	void AddSettings(
	    const SettingInfo& group, const json& values, const std::string& valueTitle, const Place& place, std::string& text, const std::string& firstRow)
	{
		text += std::format("\n\n| Setting | What it does | {} |\n| --- | --- | --- |\n{}", valueTitle, firstRow);
		for (const auto& part : group.parts)
		{
			const auto value = FitsIntoLine(part) ? DescribeValue(part, values.at(part.name)) : "see below";
			text += std::format("| **{}**<br>`{}` | {} | {} |\n", Escape(GetName(part)), part.name, DescribeSetting(part), value);
		}
		for (const auto& part : group.parts)
		{
			if (!FitsIntoLine(part))
				AddSection(part, values.at(part.name), place, text);
		}
	}

	/**
	 * @brief Describes all settings of a file.
	 * @param info The description of the setting.
	 * @param file The path of the file.
	 * @param owner FLHook or the name of the plugin.
	 * @param heading The start of a title in the guide, for example "##".
	 * @return The text for the guide.
	 */
	std::string CreateSettings(const SettingInfo& info, const std::string& file, const std::string& owner, const std::string& heading)
	{
		std::string text = std::format("These are in the file `{}`, and in the window under *Settings* > *{}*.", file, owner);
		AddSettings(info, info.initial, "Default", {heading, ""}, text);
		text += std::format("\n<details>\n<summary>The whole file with the defaults</summary>\n\n```json\n{}\n```\n\n</details>\n", info.initial.dump(4));
		return text;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Commands
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Only to find out which right belongs to a name. */
	struct NobodySpecial final : CCmds
	{
		void DoPrint(const std::string& /*text*/) override {}
	};

	/**
	 * @brief Finds the name of a right.
	 * @param right The right.
	 * @return The name.
	 */
	std::string GetRightName(uint right)
	{
		if (right == RIGHT_NOTHING)
			return "none";
		if (right == RIGHT_SUPERADMIN)
			return "superadmin";
		for (const auto name : {"msg",
		         "kickban",
		         "eventmode",
		         "cash",
		         "beamkill",
		         "reputation",
		         "cargo",
		         "characters",
		         "settings",
		         "plugins",
		         "other",
		         "special1",
		         "special2",
		         "special3"})
		{
			NobodySpecial admin;
			admin.SetRightsByString(name);
			if (admin.rights == right)
				return name;
		}
		return "";
	}

	/**
	 * @brief Describes a command.
	 * @param command The command.
	 * @return The text for the guide.
	 */
	std::string DescribeCommand(const Command& command)
	{
		std::string text = Escape(WStringToUtf8(command.description));
		std::vector<std::string> shortcuts;
		for (size_t i = 1; i < command.names.size(); i++)
			shortcuts.push_back(Code(WStringToUtf8(command.names[i])));
		if (!shortcuts.empty())
			text += std::format(" Shortcut: {}.", Join(shortcuts, ", "));
		if (command.isOnlyInGame)
			text += " Only works in the game.";
		if (command.isOnlyForPrograms)
			text += " Only for programs on the admin socket.";
		return text;
	}

	/**
	 * @brief Lists commands for players.
	 * @param commands The commands.
	 * @return The table for the guide.
	 */
	std::string CreatePlayerCommands(const std::vector<Command>& commands)
	{
		std::string text = "| Command | What it does |\n| --- | --- |\n";
		for (const auto& command : commands)
			text += std::format("| {} | {} |\n", Code(WStringToUtf8(command.Syntax())), DescribeCommand(command));
		return text;
	}

	/**
	 * @brief Lists admin commands.
	 * @param commands The commands.
	 * @return The table for the guide.
	 */
	std::string CreateAdminCommands(const std::vector<Command>& commands)
	{
		std::string text = "| Command | What it does | Right |\n| --- | --- | --- |\n";
		for (const auto& command : commands)
			text += std::format("| {} | {} | {} |\n", Code("." + WStringToUtf8(command.Syntax())), DescribeCommand(command), GetRightName(command.right));
		return text;
	}

	/**
	 * @brief Lists the commands of a plugin.
	 * @param plugin The plugin.
	 * @return The tables for the guide.
	 */
	std::string CreateCommands(const PluginData& plugin)
	{
		std::string text;
		if (plugin.commands && !plugin.commands->empty())
			text += "### For players\n\n" + CreatePlayerCommands(*plugin.commands);
		if (plugin.adminCommands && !plugin.adminCommands->empty())
			text += (text.empty() ? "" : "\n") + ("### For admins\n\n" + CreateAdminCommands(*plugin.adminCommands));
		return text;
	}

	/**
	 * @brief Lists the commands of FLHook and those of the plugins.
	 * @param ofFLHook The commands of FLHook.
	 * @param ofPlugin Where a plugin has its commands.
	 * @param create The function that creates a table.
	 * @return The tables for the guide.
	 */
	std::string CreateAllCommands(
	    const std::vector<Command>& ofFLHook, const std::vector<Command>* PluginData::* ofPlugin, std::string (*create)(const std::vector<Command>&))
	{
		std::string text = "## FLHook\n\n" + create(ofFLHook);
		std::map<std::string, std::shared_ptr<PluginData>> plugins;
		for (const auto& plugin : *PluginManager::Get())
			plugins[plugin->name] = plugin;
		for (const auto& [name, plugin] : plugins)
		{
			if (const auto* commands = (*plugin).*ofPlugin; commands && !commands->empty())
				text += std::format("\n## [{}](../plugins/{}.md)\n\n", name, plugin->shortName) + create(*commands);
		}
		return text;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Pages
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Lists plugins with their descriptions.
	 * @param shortNames The names of their pages, with a space between them.
	 * @return The table for the guide.
	 */
	std::string CreatePluginList(const std::string& shortNames)
	{
		std::string text = "| Plugin | What it does |\n| --- | --- |\n";
		std::istringstream stream(shortNames);
		for (std::string shortName; stream >> shortName;)
		{
			const auto plugin = FindPlugin(shortName);
			text += std::format("| [{}]({}.md) | {} |\n", plugin->name, shortName, Escape(plugin->info->description_));
		}
		return text;
	}

	/**
	 * @brief Shows a file of the guide, for example an example.
	 * @param name Its path in the folder docs.
	 * @return The text for the guide.
	 */
	std::string ShowFile(const std::string& name)
	{
		const auto path = docs / name;
		const auto text = Read(path);
		if (text.empty())
			throw std::runtime_error("The guide has nothing in the file " + name);
		return std::format("```{}\n{}```\n", path.extension().string().substr(1), text);
	}

	/**
	 * @brief Creates a part of the guide.
	 * @param name What is in it, for example "settings of bank".
	 * @return The text for the guide.
	 */
	std::string CreatePart(const std::string& name)
	{
		const auto isAbout = [&name](const std::string& what) {
			return name.starts_with(what);
		};
		const auto getPlugin = [&name] {
			return FindPlugin(name.substr(name.rfind(' ') + 1));
		};
		if (name == "settings of FLHook")
			return CreateSettings(DescribeSettings(), "FLHook.json", "FLHook", "##");
		if (name == "all player commands")
			return CreateAllCommands(GetCorePlayerCommands(), &PluginData::commands, CreatePlayerCommands);
		if (name == "all admin commands")
			return CreateAllCommands(GetCoreAdminCommands(), &PluginData::adminCommands, CreateAdminCommands);
		if (isAbout("settings of "))
			return CreateSettings(getPlugin()->info->settings_, getPlugin()->info->settingsFile_, getPlugin()->name, "###");
		if (isAbout("commands of "))
			return CreateCommands(*getPlugin());
		if (isAbout("description of "))
			return getPlugin()->info->description_ + "\n";
		if (isAbout("plugins: "))
			return CreatePluginList(name.substr(std::string("plugins: ").size()));
		if (isAbout("file "))
			return ShowFile(name.substr(std::string("file ").size()));
		throw std::runtime_error("The guide has a comment that nobody understands: " + name);
	}

	/**
	 * @brief Creates everything again that is between two of the comments.
	 * @param page The page.
	 * @return The new page.
	 */
	std::string Update(const std::string& page)
	{
		static const std::regex start("<!-- ((settings of|commands of|description of|plugins:|file |all ).*?) -->\n");
		std::string text;
		auto rest = page;
		std::smatch match;
		while (std::regex_search(rest, match, start))
		{
			const auto end = rest.find(END, match.position() + match.length());
			if (end == std::string::npos)
				throw std::runtime_error("The guide has no end for " + match.str(1));
			text += rest.substr(0, match.position() + match.length()) + CreatePart(match.str(1));
			rest = rest.substr(end);
		}
		return text + rest;
	}
} // namespace

TEST_CASE("Guide: the tables fit the code")
{
	const AllPlugins plugins;
	const bool isUpdate = GetEnvironmentVariableA("UPDATE_DOCS", nullptr, 0) > 0;
	for (const auto& path : GetPages())
	{
		const auto page = Read(path);
		const auto updated = Update(page);
		if (isUpdate && page != updated)
			std::ofstream(path, std::ios::binary) << updated;
		CHECK_MESSAGE((isUpdate || page == updated), path.string(), " is out of date. docs/CONTRIBUTING.md tells how to update it.");
	}
}

TEST_CASE("Guide: every plugin has a page")
{
	const AllPlugins plugins;
	const auto overview = Read(docs / "plugins" / "README.md");
	for (const auto& plugin : *PluginManager::Get())
	{
		const auto& name = plugin->shortName;
		if (name == "template")
			continue;

		INFO("plugin: ", name);
		const auto page = Read(docs / "plugins" / (name + ".md"));
		const auto has = [&page, &name](const std::string& part) {
			return page.find(std::format("<!-- {} of {} -->", part, name)) != std::string::npos;
		};
		CHECK(has("description"));
		CHECK(has("settings") == !plugin->info->settingsFile_.empty());
		CHECK(has("commands") == !CreateCommands(*plugin).empty());
		CHECK_MESSAGE(overview.find("](" + name + ".md)") != std::string::npos, "It is not in plugins/README.md");
	}
}

TEST_CASE("Guide: the commands in the text exist")
{
	const AllPlugins plugins;
	std::set<std::string> commands = {
	    "/p",
	    "/conn", // an argument of FLServer, and an example for a setting
	    ".invalid",
	    ".old",
	    ".ini", // the endings of files
	    "/group",
	    "/local",
	    "/system", // commands of the game
	    "/online", // a command on Discord
	};
	const auto add = [&commands](const std::vector<Command>& more, const std::string& sign) {
		for (const auto& command : more)
		{
			for (const auto& name : command.names)
				commands.insert(sign + ToNarrow(name.substr(0, name.find_first_of(L" <"))));
		}
	};
	add(GetCorePlayerCommands(), ""); // their names begin with the slash
	add(GetCoreAdminCommands(), ".");
	for (const auto& plugin : *PluginManager::Get())
	{
		if (plugin->commands)
			add(*plugin->commands, "");
		if (plugin->adminCommands)
			add(*plugin->adminCommands, ".");
	}

	static const std::regex command("`([/.][a-z]+)");
	for (const auto& path : GetPages())
	{
		if (path.filename() == "CONTRIBUTING.md" || path.filename() == "docker.md")
			continue; // these are not about commands, and have folders of Linux that look like some

		const auto page = Read(path);
		for (std::sregex_iterator match(page.begin(), page.end(), command); match != std::sregex_iterator(); ++match)
			CHECK_MESSAGE(commands.contains((*match).str(1)), path.string(), " has a command that does not exist: ", (*match).str(1));
	}
}

TEST_CASE("Guide: the links lead to something")
{
	static const std::regex link(R"(\]\(([^)#:\s]+)(#[^)\s]*)?\))");
	for (const auto& path : GetPages())
	{
		const auto page = Read(path);
		for (std::sregex_iterator match(page.begin(), page.end(), link); match != std::sregex_iterator(); ++match)
			CHECK_MESSAGE(std::filesystem::exists(path.parent_path() / (*match).str(1)), path.string(), " has a broken link: ", (*match).str(1));
	}
}
