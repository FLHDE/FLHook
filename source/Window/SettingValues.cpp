#include "Window/SettingValues.hpp"
#include "Admin/AdminConsole.hpp"

namespace Window
{
	using Kind = SettingInfo::Kind;
	using nlohmann::json;

	constexpr std::wstring_view LINE_END = L"\r\n";

	/** @brief Makes the name of a setting readable. */
	std::wstring GetReadableName(const std::string& name)
	{
		const auto isUpper = [&name](size_t i) {
			return i < name.size() && std::isupper(static_cast<unsigned char>(name[i]));
		};
		const auto isLower = [&name](size_t i) {
			return i < name.size() && std::islower(static_cast<unsigned char>(name[i]));
		};

		// Several capital letters are an abbreviation, as in "disableNPCSpawns" and "banWildcardsAndIPs"
		const auto isStart = [&](size_t i) {
			const bool isPlural = isLower(i + 1) && name[i + 1] == 's' && !isLower(i + 2);
			return isUpper(i) && (!isUpper(i - 1) || (isLower(i + 1) && !isPlural));
		};

		std::vector<std::string> words(1);
		for (size_t i = 0; i < name.size(); i++)
		{
			if (name[i] == '_' || (i > 0 && isStart(i)))
				words.emplace_back();
			if (name[i] != '_')
				words.back() += i > 0 && isStart(i) && isLower(i + 1) ? static_cast<char>(std::tolower(name[i])) : name[i];
		}

		static const std::map<std::string, std::string> replacements = {
		    {"npc", "NPC"}, {"npcs", "NPCs"}, {"iff", "IFF"}, {"id", "ID"}, {"ids", "IDs"}, {"ips", "IPs"}, {"msg", "message"}, {"cmd", "command"}};
		std::string result;
		for (const auto& word : words)
		{
			const auto replacement = replacements.find(word);
			result += (result.empty() ? "" : " ") + (replacement == replacements.end() ? word : replacement->second);
		}
		if (!result.empty())
			result.front() = static_cast<char>(std::toupper(result.front()));
		return ToWide(result);
	}

	/**
	 * @brief Checks whether a setting has a single value.
	 * @param info The description of the setting.
	 * @return True if that is the case.
	 */
	static bool IsSingle(const SettingInfo& info)
	{
		return info.kind != Kind::Group && info.kind != Kind::List && info.kind != Kind::Map;
	}

	/** @brief Finds the name of a setting for the window. */
	std::wstring GetName(const SettingInfo& info)
	{
		return info.title.empty() ? GetReadableName(info.name) : ToWide(info.title);
	}

	/** @brief Checks whether a setting fits into a form: a value, a list of values, or a small group of values. */
	bool IsSimple(const SettingInfo& info)
	{
		constexpr size_t SMALL_GROUP = 5;
		constexpr size_t SHORT_HELP = 400; // longer explanations have to be next to the setting that they are about

		if (info.kind == Kind::Group)
		{
			size_t helpLength = 0;
			for (const auto& part : info.parts)
				helpLength += part.help.size();
			return info.parts.size() <= SMALL_GROUP && helpLength <= SHORT_HELP && std::ranges::all_of(info.parts, IsSingle);
		}
		return IsSingle(info) || (info.kind == Kind::List && IsSingle(info.parts.front()));
	}

	/** @brief Finds which field is needed for a setting. */
	FieldInfo ToField(const SettingInfo& info, const std::wstring& name)
	{
		FieldInfo field {name};
		field.list = info.kind == Kind::List ? info.parts.front().list : info.list;
		switch (info.kind)
		{
			case Kind::Switch:
				field.kind = FieldInfo::Kind::Switch;
				break;
			case Kind::Number:
			case Kind::Decimal:
				field.kind = FieldInfo::Kind::Number;
				break;
			case Kind::Choice:
				field.kind = FieldInfo::Kind::Choice;
				for (const auto& choice : info.choices)
					field.choices.push_back(GetReadableName(choice));
				break;
			case Kind::Color:
				field.kind = FieldInfo::Kind::Color;
				break;
			case Kind::List:
				field.kind = FieldInfo::Kind::Lines;
				break;
			default:
				field.kind = info.isFile ? FieldInfo::Kind::File : FieldInfo::Kind::Text;
				for (const auto& option : info.options)
					field.choices.push_back(Utf8ToWString(option));
		}
		return field;
	}

	/** @brief Converts a value for a field. */
	std::wstring ToText(const SettingInfo& info, const json& value)
	{
		switch (info.kind)
		{
			case Kind::Switch:
				return value.get<bool>() ? L"on" : L"off";
			case Kind::Number:
				return std::to_wstring(value.get<int64_t>());
			case Kind::Decimal: {
				// As a double, 0.1 would be 0.10000000149011612
				std::array<char, 64> digits {};
				const auto end = std::to_chars(digits.data(), digits.data() + digits.size(), value.get<float>(), std::chars_format::fixed).ptr;
				return ToWide(std::string(digits.data(), end));
			}
			case Kind::Choice:
				return GetReadableName(value.get<std::string>());
			case Kind::Color:
			case Kind::Text:
				return Utf8ToWString(value.get<std::string>());
			case Kind::List: {
				std::wstring lines;
				for (const auto& item : value)
					lines.append(ToText(info.parts.front(), item)).append(LINE_END);
				return lines.substr(0, lines.empty() ? 0 : lines.size() - LINE_END.size());
			}
			default:
				return L"";
		}
	}

	/**
	 * @brief Reads a number.
	 * @param info The description of the setting.
	 * @param text The text.
	 * @return The number for the file, or what is wrong with it, or an error.
	 */
	static cpp::result<json, std::wstring> ToNumber(const SettingInfo& info, const std::wstring& text)
	{
		wchar_t* end = nullptr;
		const double number = wcstod(text.c_str(), &end);
		if (text.empty() || *end || !std::isfinite(number))
			return cpp::fail(L"has to be a number.");
		if (number < info.minimum)
			return cpp::fail(std::format(L"can't be less than {}.", info.minimum));
		if (number > info.maximum)
			return cpp::fail(std::format(L"can't be more than {}.", info.maximum));
		if (info.kind == Kind::Decimal)
			return json(number);
		if (number != std::floor(number))
			return cpp::fail(L"has to be a whole number.");
		return json(static_cast<int64_t>(number));
	}

	/**
	 * @brief Reads a list with one value in each line.
	 * @param info The description of the setting.
	 * @param text The text.
	 * @return The list for the file, or what is wrong with it, or an error.
	 */
	static cpp::result<json, std::wstring> ToList(const SettingInfo& info, const std::wstring& text)
	{
		auto list = json::array();
		size_t start = 0;
		while (start < text.size())
		{
			const auto end = std::min(text.find(LINE_END, start), text.size());
			const auto line = text.substr(start, end - start);
			start = end + 2;

			// An empty line can only be meant in a text, such as a banner
			const auto& item = info.parts.front();
			if (line.empty() && (item.kind != Kind::Text || item.list != GameList::None))
				continue;
			auto value = FromText(item, line);
			if (value.has_error())
				return cpp::fail(std::format(L"has a mistake: \"{}\" {}", line, value.error()));
			list.push_back(std::move(value).value());
		}
		return list;
	}

	/** @brief Converts what was entered for the file. */
	cpp::result<json, std::wstring> FromText(const SettingInfo& info, const std::wstring& text)
	{
		switch (info.kind)
		{
			case Kind::Switch:
				return json(text == L"on");
			case Kind::Number:
			case Kind::Decimal:
				return ToNumber(info, text);
			case Kind::Choice: {
				const auto choice = std::ranges::find_if(info.choices, [&text](const auto& name) { return GetReadableName(name) == text; });
				if (choice == info.choices.end())
					return cpp::fail(L"has to be one from the list.");
				return json(*choice);
			}
			case Kind::Color: {
				wchar_t* end = nullptr;
				const auto color = text.starts_with(L'#') ? wcstoul(text.c_str() + 1, &end, 16) : 0;
				if (!end || *end || text.size() != 7)
					return cpp::fail(L"has to be a color such as #FF8000.");
				return json(std::format("#{:06X}", color));
			}
			case Kind::List:
				return ToList(info, text);
			default:
				return json(WStringToUtf8(text));
		}
	}

	/**
	 * @brief Checks whether something chosen from a list exists.
	 * @param info The description of the setting.
	 * @param value The value.
	 * @param unknown Receives the text if it does not exist.
	 */
	static void AddUnknown(const SettingInfo& info, const json& value, std::wstring& unknown)
	{
		const auto text = ToText(info, value);
		const bool isNothing = text.empty() || (info.kind == Kind::Number && text == L"0");
		const bool isInList = info.list == GameList::None || IsKnown(info.list, text);
		const bool isInSettings = info.source.empty() || std::ranges::find(info.options, WStringToUtf8(text)) != info.options.end();
		if (!isNothing && !(isInList && isInSettings))
			unknown += (unknown.empty() ? L"" : L", ") + text;
	}

	/** @brief Explains a setting. */
	std::wstring GetHelp(const SettingInfo& info, const json& value)
	{
		auto help = ToWide(info.help);
		const auto addLine = [&help](const std::wstring& line) {
			help += (help.empty() ? L"" : L"\n") + line;
		};

		std::wstring unknown;
		if (info.kind == Kind::List && IsSingle(info.parts.front()))
		{
			for (const auto& item : value)
				AddUnknown(info.parts.front(), item, unknown);
		}
		else if (info.kind == Kind::Group && IsSimple(info))
		{
			for (const auto& part : info.parts)
			{
				if (!part.help.empty())
					addLine(GetName(part) + L": " + ToWide(part.help));
				AddUnknown(part, value.at(part.name), unknown);
			}
		}
		else if (IsSingle(info))
			AddUnknown(info, value, unknown);

		if (!unknown.empty())
			addLine(L"This does not exist: " + unknown);
		return help;
	}

	/** @brief Writes a value as a short text for a table, with the names that players see. */
	std::wstring GetSummary(const SettingInfo& info, const json& value)
	{
		std::wstring summary;
		const auto add = [&summary](const std::wstring& text, const wchar_t* separator) {
			if (!text.empty())
				summary += (summary.empty() ? L"" : separator) + text;
		};

		if (info.kind == Kind::List)
		{
			const auto& item = info.parts.front();
			for (const auto& entry : value)
				add(GetItemName(item, entry), L", ");
		}
		else if (info.kind == Kind::Map)
		{
			for (const auto& [key, entry] : value.items())
				add(std::format(L"{}: {}", AddName(info.list, Utf8ToWString(key)), GetSummary(info.parts.front(), entry)), L"; ");
		}
		else if (info.kind == Kind::Group)
		{
			for (const auto& part : info.parts)
				add(GetSummary(part, value.at(part.name)), L", ");
		}
		else
			add(AddName(info.list, ToText(info, value)), L"");
		return summary;
	}

	/** @brief Writes a short text that shows which of many items this is. */
	std::wstring GetItemName(const SettingInfo& info, const json& value)
	{
		constexpr size_t MAX_LENGTH = 60;

		if (info.kind != Kind::Group)
			return GetSummary(info, value).substr(0, MAX_LENGTH);
		for (const auto& part : info.parts)
		{
			if (const auto name = GetSummary(part, value.at(part.name)); part.kind == Kind::Text && !name.empty())
				return name.substr(0, MAX_LENGTH);
		}
		return GetSummary(info, value).substr(0, MAX_LENGTH);
	}

	/** @brief Finds how wide a column of a table has to be for a setting. */
	int GetColumnWidth(const SettingInfo& info)
	{
		constexpr int NARROW = 60;
		constexpr int COLOR = 80;
		constexpr int WIDE = 220;

		if (info.kind == Kind::Color)
			return COLOR;
		if (info.kind == Kind::Switch)
			return NARROW;
		if ((info.kind == Kind::Number || info.kind == Kind::Decimal) && info.list == GameList::None)
			return NARROW;
		return info.kind == Kind::Choice || !info.options.empty() ? WIDE / 2 : WIDE;
	}

	/** @brief Finds what something from a list of the game is called. */
	std::string GetListName(GameList list)
	{
		switch (list)
		{
			case GameList::None:
				return "Name";
			case GameList::Bases:
				return "Base";
			case GameList::Systems:
				return "System";
			case GameList::Factions:
				return "Faction";
			case GameList::Ships:
				return "Ship";
			case GameList::Loadouts:
				return "Loadout";
			case GameList::Equipment:
				return "Equipment";
			case GameList::Goods:
				return "Item";
			case GameList::SolarArchetypes:
				return "Archetype";
			case GameList::Sounds:
				return "Sound";
			case GameList::Pilots:
				return "Pilot";
			case GameList::BodyParts:
				return "Body part";
			case GameList::AsteroidFields:
				return "Zone";
			case GameList::Jumps:
				return "Gate or hole";
			case GameList::Formations:
				return "Formation";
			case GameList::Texts:
				return "Text";
			case GameList::PlayerCommands:
				return "Command";
			default:
				return "Nickname";
		}
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// The files
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Checks whether a value in the file has the type that the setting needs.
	 * @param info The description of the setting.
	 * @param value The value.
	 * @return True if that is the case.
	 */
	static bool HasRightType(const SettingInfo& info, const json& value)
	{
		switch (info.kind)
		{
			case Kind::Switch:
				return value.is_boolean();
			case Kind::Number:
			case Kind::Decimal:
				return value.is_number();
			case Kind::Choice:
				return value.is_string() && std::ranges::find(info.choices, value.get<std::string>()) != info.choices.end();
			case Kind::Color:
			case Kind::Text:
				return value.is_string();
			case Kind::List:
				return value.is_array();
			default:
				return value.is_object();
		}
	}

	/**
	 * @brief Adds the default values for everything that is not in the file.
	 * @param info The description of the setting.
	 * @param value The value, which is changed.
	 */
	static void AddMissing(const SettingInfo& info, json& value)
	{
		if (!HasRightType(info, value))
		{
			value = info.initial;
			return;
		}

		if (info.kind == Kind::Group)
		{
			for (const auto& part : info.parts)
				AddMissing(part, value[part.name]);
		}
		else if (info.kind == Kind::List || info.kind == Kind::Map)
		{
			for (auto& item : value)
				AddMissing(info.parts.front(), item);
		}
	}

	/** @brief Reads a file with settings. */
	json ReadSettings(const SettingsView& view)
	{
		json settings;
		if (std::ifstream file(view.file); file)
			settings = json::parse(file);
		AddMissing(view.info, settings);
		return settings;
	}

	/** @brief Writes changes to a file with settings, and makes the server use them. */
	void ChangeSettings(const SettingsView& view, const json& changes)
	{
		try
		{
			// The file is read again, because something else in it can have changed since the window has read it
			const auto settings = ReadSettings(view).patch(changes);
			std::ofstream file(view.file);
			file << settings.dump(4, ' ', false, json::error_handler_t::replace);
			file.close();
			if (!file)
				throw std::runtime_error("the file can't be written");
		}
		catch (const std::exception& ex)
		{
			AdminConsole::admin.Fail(std::format("The settings could not be saved to {}: {}", view.file, ex.what()));
			return;
		}

		AdminConsole::admin.Print(std::format("Saved the settings of {} to {}.", view.owner, view.file));
		if (view.plugin.empty())
			LoadSettings();
		else
			AdminConsole::admin.ExecuteCommandString(L"reloadplugin " + ToWide(view.plugin));
	}
} // namespace Window
