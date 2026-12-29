#pragma once

#include <FLHook/Diagnostics/Logging.hpp>
#include <FLHook/Export.hpp>
#include <FLHook/Helpers/Error.hpp>
#include <FLHook/Helpers/MessageStyle.hpp>
#include <FLHook/Helpers/Text.hpp>
#include <FLHook/Serialization/Setting.hpp>
#include <FLHook/Serialization/SettingInfo.hpp>
#include <FLHook/Windows.hpp>

#include <magic_enum/magic_enum.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <format>
#include <fstream>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <vector>

/**
 * @brief Something that Serializer can read from a file and write to one. Each member that is in the file needs a SETTING below it, see Setting.hpp. A class
 * can not contain itself.
 */
struct DLL Reflectable
{
	virtual ~Reflectable() = default;

	/**
	 * @brief Finds the file that the object belongs in.
	 * @return The path, starting in the folder EXE, or an empty text if the object is only a part of another one.
	 */
	virtual std::string File() { return {}; }
};

template<typename T>
constexpr auto IsWString = std::is_same_v<T, std::wstring>;
template<typename T>
constexpr auto IsReflectable = std::is_base_of_v<Reflectable, T> || HasSettings<T>;
template<typename T>
constexpr auto IsNumberOrText = std::is_arithmetic_v<T> || std::is_enum_v<T> || std::is_same_v<T, std::string>;

template<typename>
constexpr auto IsVector = false;
template<typename T, typename A>
constexpr auto IsVector<std::vector<T, A>> = true;

template<typename>
constexpr auto IsMap = false;
template<typename Key, typename T, typename Compare, typename A>
constexpr auto IsMap<std::map<Key, T, Compare, A>> = true;

/**
 * @brief Reads and writes the settings and the data of plugins. A field can be a number, a text, an enum, another Reflectable, or a vector or a map of any of
 * these, also of further vectors and maps. The keys of maps have to be text. Enums are stored as the names of their values, and colors as "#FF8000".
 */
class Serializer
{
	/** @brief Thrown if a text in the file is not one of those that are allowed. */
	struct InvalidText final : std::runtime_error
	{
		using std::runtime_error::runtime_error;
	};

	/**
	 * @brief Reads a color.
	 * @param json The value in the file. Throws InvalidText if it is not a color.
	 * @return The color.
	 */
	static MessageColor ReadColor(const nlohmann::json& json)
	{
		constexpr size_t LENGTH = 7; // of #FF8000

		const auto text = json.is_string() ? json.get<std::string>() : "";
		uint color = 0;
		if (text.size() != LENGTH || text.front() != '#' || std::from_chars(text.data() + 1, text.data() + LENGTH, color, 16).ptr != text.data() + LENGTH)
			throw InvalidText("a color looks like \"#FF8000\"");
		return static_cast<MessageColor>(color);
	}

	/**
	 * @brief Reads the name of one of the values of an enum, in upper or lower case.
	 * @param json The value in the file. Throws InvalidText if there is no such name.
	 * @return The value of the enum.
	 */
	template<typename T>
	static T ReadChoice(const nlohmann::json& json)
	{
		if (json.is_string())
		{
			if (const auto choice = magic_enum::enum_cast<T>(json.get<std::string>(), magic_enum::case_insensitive))
				return choice.value();
		}

		std::string problem = "it can be ";
		for (const auto& name : magic_enum::enum_names<T>())
			problem.append(name == magic_enum::enum_names<T>().front() ? "" : ", ").append(name);
		throw InvalidText(problem);
	}

	/**
	 * @brief Reads a value. Throws an exception of nlohmann::json if the file has something else than what is expected, or InvalidText.
	 * @param json The value in the file.
	 * @param value Receives the value. In a group, the settings that are not in the file keep what they had.
	 * @param mistakes Receives what is wrong with values that are not allowed. These are not used.
	 */
	template<typename T>
	static void ReadValue(const nlohmann::json& json, T& value, std::vector<std::string>& mistakes)
	{
		static_assert(IsWString<T> || IsReflectable<T> || IsVector<T> || IsMap<T> || IsNumberOrText<T>, "This type can't be stored in a file.");

		if constexpr (IsWString<T>)
		{
			value = Utf8ToWString(json.get<std::string>());
		}
		else if constexpr (std::is_same_v<T, MessageColor>)
		{
			value = ReadColor(json);
		}
		else if constexpr (std::is_enum_v<T>)
		{
			value = ReadChoice<T>(json);
		}
		else if constexpr (IsReflectable<T>)
		{
			ReadObject(json.get<nlohmann::json::object_t>(), value, mistakes);
		}
		else if constexpr (IsVector<T>)
		{
			value.clear();
			for (const auto& itemInFile : json.get<nlohmann::json::array_t>())
			{
				typename T::value_type item {};
				ReadValue(itemInFile, item, mistakes);
				value.push_back(std::move(item));
			}
		}
		else if constexpr (IsMap<T>)
		{
			value.clear();
			for (const auto& [keyInFile, itemInFile] : json.get<nlohmann::json::object_t>())
			{
				typename T::key_type key;
				ReadValue(keyInFile, key, mistakes);
				ReadValue(itemInFile, value[key], mistakes);
			}
		}
		else
		{
			value = json.get<T>();
		}
	}

	/**
	 * @brief Finds what is wrong with a value.
	 * @param attribute One of the attributes of the setting.
	 * @param value The value.
	 * @return The problem, or an empty text.
	 */
	template<typename Attribute, typename T>
	static std::string GetProblem(const Attribute& attribute, const T& value)
	{
		if constexpr (requires { attribute.Validate(value); })
		{
			if (const auto valid = attribute.Validate(value); valid.has_error())
				return valid.error();
		}
		return "";
	}

	/**
	 * @brief Reads all fields of a class. Those that are not in the file keep their value.
	 * @param json The values in the file.
	 * @param object The object.
	 * @param mistakes Receives what is wrong with values that are not allowed. These are not used.
	 */
	template<typename T>
	static void ReadObject(const nlohmann::json::object_t& json, T& object, std::vector<std::string>& mistakes)
	{
		ForEachSetting(object, [&](const auto& setting) {
			const auto field = json.find(setting.name);
			if (field == json.end())
				return;

			auto& member = object.*setting.member;
			std::string problem;
			try
			{
				auto value = member;
				ReadValue(field->second, value, mistakes);
				std::apply([&](const auto&... attributes) { (problem.append(GetProblem(attributes, value)), ...); }, setting.attributes);
				if (problem.empty())
					member = std::move(value);
			}
			catch (const InvalidText& ex)
			{
				problem = ex.what();
			}
			if (!problem.empty())
				mistakes.push_back(std::format("{} can't be {} ({}), so it is {}", setting.name, field->second.dump(), problem, WriteValue(member).dump()));
		});
	}

	/**
	 * @brief Converts a value for a file.
	 * @param value The value.
	 * @return The value for the file.
	 */
	template<typename T>
	static nlohmann::json WriteValue(const T& value)
	{
		static_assert(IsWString<T> || IsReflectable<T> || IsVector<T> || IsMap<T> || IsNumberOrText<T>, "This type can't be stored in a file.");

		if constexpr (IsWString<T>)
		{
			return WStringToUtf8(value);
		}
		else if constexpr (std::is_same_v<T, MessageColor>)
		{
			return std::format("#{:06X}", static_cast<uint>(value));
		}
		else if constexpr (std::is_enum_v<T>)
		{
			return magic_enum::enum_name(value);
		}
		else if constexpr (IsReflectable<T>)
		{
			auto json = nlohmann::json::object();
			ForEachSetting(value, [&](const auto& setting) { json[setting.name] = WriteValue(value.*setting.member); });
			return json;
		}
		else if constexpr (IsVector<T>)
		{
			auto json = nlohmann::json::array();
			for (const typename T::value_type& item : value)
				json.push_back(WriteValue(item));
			return json;
		}
		else if constexpr (IsMap<T>)
		{
			auto json = nlohmann::json::object();
			for (const auto& [key, item] : value)
				json[WriteValue(key).template get<std::string>()] = WriteValue(item);
			return json;
		}
		else
		{
			return value;
		}
	}

	/**
	 * @brief Adds what an attribute says about a setting to its description.
	 * @param attribute The attribute.
	 * @param info The description of the setting.
	 */
	template<typename Attribute>
	static void AddAttribute(const Attribute& attribute, SettingInfo& info)
	{
		if constexpr (requires { attribute.Describe(info); })
			attribute.Describe(info);
	}

	/**
	 * @brief Describes a setting, or a group of them.
	 * @param value The default value.
	 * @return The description.
	 */
	template<typename T>
	static SettingInfo DescribeValue(const T& value)
	{
		SettingInfo info;
		info.initial = WriteValue(value);
		if constexpr (IsReflectable<T>)
		{
			info.kind = SettingInfo::Kind::Group;
			ForEachSetting(value, [&](const auto& setting) {
				auto part = DescribeValue(value.*setting.member);
				part.name = setting.name;
				part.help = setting.help;
				std::apply([&part](const auto&... attributes) { (AddAttribute(attributes, part), ...); }, setting.attributes);
				info.parts.push_back(std::move(part));
			});
		}
		else if constexpr (IsVector<T>)
		{
			info.kind = SettingInfo::Kind::List;
			info.parts.push_back(DescribeValue(typename T::value_type()));
		}
		else if constexpr (IsMap<T>)
		{
			info.kind = SettingInfo::Kind::Map;
			info.parts.push_back(DescribeValue(typename T::mapped_type()));
		}
		else if constexpr (std::is_same_v<T, bool>)
		{
			info.kind = SettingInfo::Kind::Switch;
		}
		else if constexpr (std::is_same_v<T, MessageColor>)
		{
			info.kind = SettingInfo::Kind::Color;
		}
		else if constexpr (std::is_enum_v<T>)
		{
			info.kind = SettingInfo::Kind::Choice;
			for (const auto& name : magic_enum::enum_names<T>())
				info.choices.emplace_back(name);
		}
		else if constexpr (std::is_arithmetic_v<T>)
		{
			info.kind = std::is_floating_point_v<T> ? SettingInfo::Kind::Decimal : SettingInfo::Kind::Number;
			info.minimum = static_cast<double>(std::numeric_limits<T>::lowest());
			info.maximum = static_cast<double>((std::numeric_limits<T>::max)()); // NOLINT(readability-redundant-parentheses): max is a macro of Windows
		}
		return info;
	}

	/**
	 * @brief Lists what is in a file but is not a setting, for example because of a typo.
	 * @param file The content of the file.
	 * @param known All settings.
	 * @param path Where in the file this is.
	 * @param unknown Receives the names, separated by commas.
	 */
	static void FindUnknown(const nlohmann::json& file, const nlohmann::json& known, const std::string& path, std::string& unknown)
	{
		if (file.is_array() && known.is_array())
		{
			for (size_t i = 0; i < (std::min)(file.size(), known.size()); i++)
				FindUnknown(file[i], known[i], path, unknown);
		}
		if (!file.is_object() || !known.is_object())
			return;
		for (const auto& [name, value] : file.items())
		{
			if (known.contains(name))
				FindUnknown(value, known[name], path + name + ".", unknown);
			else
				unknown.append(unknown.empty() ? "" : ", ").append(path).append(name);
		}
	}

	/**
	 * @brief Copies a file as it is now, before something in it could get lost.
	 * @param fileName The name of the file.
	 * @param ending What is added to the name for the copy. An earlier copy is replaced.
	 * @return A sentence that says where the copy is, or that there is none.
	 */
	static std::string KeepCopy(const std::string& fileName, const std::string& ending)
	{
		const std::string copy = fileName + ending;
		// Not std::filesystem::copy_file, which needs a function that older versions of Wine don't have
		const bool copied = CopyFileA(fileName.c_str(), copy.c_str(), FALSE);
		return copied ? std::format("The file has been copied to {}.", copy) : std::format("The file could not be copied to {}.", copy);
	}

	/**
	 * @brief Called when a file exists but its contents could not be used. The file itself is left alone, but some plugins save to it again later (e.g. when a
	 * player changes something), so a copy is kept as well.
	 * @param fileName The name of the file.
	 * @param problem What is wrong with it.
	 */
	static void KeepUnreadableFile(const std::string& fileName, const std::string& problem)
	{
		const std::string message =
		    std::format("Unable to load {}: {}. Some or all of its settings are at their defaults. {}", fileName, problem, KeepCopy(fileName, ".invalid"));
		Console::ConErr(message);
		AddLog(LogType::Normal, LogLevel::Err, message);
	}

  public:
	/**
	 * @brief Describes a class with settings, with their default values.
	 * @return The description.
	 */
	template<typename T>
	static SettingInfo Describe()
	{
		return DescribeValue(T());
	}

	/**
	 * @brief Writes an object to a JSON file. Throws an exception if there is no name for the file.
	 * @param t The object.
	 * @param fileToSave The file. If it is empty, File() of the object decides.
	 */
	template<typename T>
	static void SaveToJson(T& t, std::string fileToSave = "")
	{
		if (fileToSave.empty())
		{
			fileToSave = dynamic_cast<Reflectable&>(t).File();
			if (fileToSave.empty())
			{
				Console::ConErr("While trying to serialize, a file, both the metadata of the class and fileName were empty.");
				throw std::invalid_argument("While trying to serialize, a file, both the metadata of the class and fileName were empty.");
			}
		}

		const auto json = WriteValue(t);

		// Characters that are not valid UTF-8 are replaced. By default dump would throw instead, and nothing could be saved.
		const std::string text = json.dump(4, ' ', false, nlohmann::json::error_handler_t::replace);

		// Relative paths such as "config/plugins/foo.json" have no root directory, so test the parent path
		// instead. The error_code overload is used so that an unwritable install directory warns rather
		// than throwing a filesystem_error at whoever happens to be saving settings.
		if (const auto folderPath = std::filesystem::path(fileToSave).parent_path(); !folderPath.empty())
		{
			std::error_code error;
			std::filesystem::create_directories(folderPath, error);
			if (!std::filesystem::exists(folderPath))
			{
				Console::ConWarn(std::format("Unable to create directories for {} when serializing json ({}).", folderPath.string(), error.message()));
				return;
			}
		}

		std::ofstream out(fileToSave);
		if (!out.good() || !out.is_open())
		{
			Console::ConWarn(std::format("Unable to open {} for writing. Check that the account running FLServer can write to this location.", fileToSave));
			return;
		}

		out << text;
		out.close();

		if (out.fail())
		{
			Console::ConWarn(std::format("Unable to write {}. The file may be incomplete.", fileToSave));
		}
	}

	/**
	 * @brief Reads an object from a JSON file. If this fails, that is written to the log.
	 * @param fileName The file. If it is empty, File() of the class decides.
	 * @param createIfNotExist Whether a missing file is created with the default values.
	 * @return The object, with the default values for everything that is not in the file.
	 */
	template<typename T>
	static T JsonToObject(std::string fileName = "", bool createIfNotExist = true)
	{
		// If the file can't be read, all settings have their defaults
		T result;

		if (fileName.empty())
		{
			fileName = dynamic_cast<Reflectable&>(result).File();
			if (fileName.empty())
			{
				std::string err = "While trying to deserialize, a file, both the metadata of the class and fileName were empty.";
				Console::ConErr(err);
				throw std::invalid_argument(err);
			}
		}

		std::error_code existsError;
		bool exists = std::filesystem::exists(fileName, existsError);
		if (!exists && !createIfNotExist)
		{
			Console::ConErr(std::format("Couldn't load JSON File ({})", fileName));
			return result;
		}

		if (!exists)
		{
			SaveToJson(result, fileName);
			return result;
		}

		std::ifstream file(fileName);
		if (!file || !file.is_open() || !file.good())
		{
			Console::ConWarn(std::format("Unable to open JSON file {}", fileName));
			return result;
		}

		std::string problem;
		try
		{
			std::stringstream buffer;
			buffer << file.rdbuf();
			file.close();
			const auto json = nlohmann::json::parse(buffer.str());

			if (json.is_object())
			{
				std::vector<std::string> mistakes;
				ReadObject(json.get<nlohmann::json::object_t>(), result, mistakes);
				for (const auto& mistake : mistakes)
					Console::ConErr(std::format("{}: {}", fileName, mistake));

				std::string unknown;
				FindUnknown(json, WriteValue(result), "", unknown);
				if (!unknown.empty())
					Console::ConWarn(std::format("{} has settings that don't exist, so they are removed: {}", fileName, unknown));

				// It is saved again below, for example without the settings that a new version of FLHook doesn't have anymore
				if (!unknown.empty() || !mistakes.empty())
					Console::ConWarn(KeepCopy(fileName, ".old"));
			}
			else
			{
				problem = "the settings must be inside { }";
			}
		}
		catch (const nlohmann::json::exception& ex)
		{
			problem = ex.what();
		}

		if (!problem.empty())
		{
			// Saving now would replace everything in the file with defaults because of a single typo.
			KeepUnreadableFile(fileName, problem);
			return result;
		}

		// Saving it again adds the settings that are missing, and removes those that don't exist
		SaveToJson(result, fileName);

		return result;
	}
};
