#include "Window/SettingValues.hpp"
#include "Admin/AdminConsole.hpp"

namespace Window
{
	using Kind = SettingInfo::Kind;
	using nlohmann::json;

	constexpr auto LINE_END = L"\r\n";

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
		    {"npc", "NPC"}, {"npcs", "NPCs"}, {"iff", "IFF"}, {"id", "ID"}, {"ids", "IDs"}, {"msg", "message"}, {"cmd", "command"}};
		std::string result;
		for (const auto& word : words)
		{
			const auto replacement = replacements.find(word);
			result += (result.empty() ? "" : " ") + (replacement == replacements.end() ? word : replacement->second);
		}
		if (!result.empty())
			result.front() = static_cast<char>(std::toupper(result.front()));
		return stows(result);
	}

	static bool IsSingle(const SettingInfo& info)
	{
		return info.kind != Kind::Group && info.kind != Kind::List && info.kind != Kind::Map;
	}

	bool IsSimple(const SettingInfo& info)
	{
		return IsSingle(info) || (info.kind == Kind::List && IsSingle(info.parts.front()));
	}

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
					field.choices.push_back(stows(choice.first));
				break;
			case Kind::Color:
				field.kind = FieldInfo::Kind::Color;
				break;
			case Kind::List:
				field.kind = FieldInfo::Kind::Lines;
				break;
			default:
				field.kind = FieldInfo::Kind::Text;
		}
		return field;
	}

	std::wstring ToText(const SettingInfo& info, const json& value)
	{
		switch (info.kind)
		{
			case Kind::Switch:
				return value.get<bool>() ? L"on" : L"off";
			case Kind::Number:
				return std::to_wstring(value.get<int64_t>());
			case Kind::Decimal:
				return std::format(L"{}", value.get<float>()); // as a double, 0.1 would be 0.10000000149011612
			case Kind::Choice: {
				const auto choice = std::ranges::find(info.choices, value.get<int>(), &std::pair<std::string, int>::second);
				return choice == info.choices.end() ? L"" : stows(choice->first);
			}
			case Kind::Color:
				return std::format(L"#{:06X}", value.get<uint>());
			case Kind::Text:
				return Utf8ToWString(value.get<std::string>());
			case Kind::List: {
				std::wstring lines;
				for (const auto& item : value)
					lines += ToText(info.parts.front(), item) + LINE_END;
				return lines.substr(0, lines.empty() ? 0 : lines.size() - wcslen(LINE_END));
			}
			default:
				return L"";
		}
	}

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
				const auto choice = std::ranges::find(info.choices, wstos(text), &std::pair<std::string, int>::first);
				if (choice == info.choices.end())
					return cpp::fail(L"has to be one from the list.");
				return json(choice->second);
			}
			case Kind::Color: {
				wchar_t* end = nullptr;
				const auto color = text.starts_with(L'#') ? wcstoul(text.c_str() + 1, &end, 16) : 0;
				if (!end || *end || text.size() != 7)
					return cpp::fail(L"has to be a color such as #FF8000.");
				return json(color);
			}
			case Kind::List:
				return ToList(info, text);
			default:
				return json(WStringToUtf8(text));
		}
	}

	std::wstring GetSummary(const SettingInfo& info, const json& value)
	{
		constexpr size_t MAX_VALUES = 4;

		std::wstring summary;
		const auto add = [&summary](const std::wstring& text) {
			if (!text.empty())
				summary += (summary.empty() ? L"" : L", ") + text;
		};

		if (info.kind == Kind::List)
		{
			for (const auto& item : value)
				add(GetSummary(info.parts.front(), item));
		}
		else if (info.kind == Kind::Group)
		{
			size_t count = 0;
			for (const auto& part : info.parts)
			{
				if (IsSingle(part) && part.kind != Kind::Switch && count++ < MAX_VALUES)
					add(ToText(part, value.at(part.name)));
			}
		}
		else
			add(ToText(info, value));
		return summary;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// The files
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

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
			case Kind::Color:
				return value.is_number_integer();
			case Kind::Text:
				return value.is_string();
			case Kind::List:
				return value.is_array();
			default:
				return value.is_object();
		}
	}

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

	json ReadSettings(const SettingsView& view)
	{
		json settings;
		if (std::ifstream file(view.file); file)
			settings = json::parse(file);
		AddMissing(view.info, settings);
		return settings;
	}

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
			AdminConsole::admin.Print(std::format("ERR The settings could not be saved to {}: {}", view.file, ex.what()));
			return;
		}

		AdminConsole::admin.Print(std::format("The settings of {} were saved to {}", view.owner, view.file));
		if (view.plugin.empty())
			LoadSettings();
		else if (view.mayUnload)
			AdminConsole::admin.ExecuteCommandString(L"reloadplugin " + stows(view.plugin));
		else
			AdminConsole::admin.Print("They will be used when the server starts again");
	}
} // namespace Window
