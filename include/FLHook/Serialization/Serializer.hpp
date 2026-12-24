#pragma once

#include <FLHook/Diagnostics/Logging.hpp>
#include <FLHook/Export.hpp>
#include <FLHook/Helpers/Error.hpp>
#include <FLHook/Helpers/MessageStyle.hpp>
#include <FLHook/Helpers/Text.hpp>
#include <FLHook/Serialization/SettingInfo.hpp>
#include <FLHook/Windows.hpp>

#include <magic_enum/magic_enum.hpp>
#include <nlohmann/json.hpp>
#include <refl.hpp>

#include <algorithm>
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

// A base class/struct used for denoting that a class can be scanned.
// Reflectable values are numbers, bool, enums, std::string, std::wstring, Reflectable, and std::vector and std::map of these.
// Reflectables are interepreted as headers of the provided name.
// Circular references are not handled and will crash.
// Marking a field as reflectable without properly initalizing it will crash upon attempted deserialization.
// Ensure that the default CTOR initalizes all fields.
struct DLL Reflectable
{
	virtual ~Reflectable() = default;
	virtual std::string File() { return {}; }
};

template<typename T>
constexpr auto IsWString = std::is_same_v<T, std::wstring>;
template<typename T>
constexpr auto IsReflectable = std::is_base_of_v<Reflectable, T> || (std::is_aggregate_v<T> && refl::is_reflectable<T>());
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

/// Reads and writes the settings and the data of plugins. A field can be a number, a text, an enum, another Reflectable,
/// or a vector or a map of any of these, also of further vectors and maps. The keys of maps have to be text.
class Serializer
{
	/// Throws an exception of nlohmann::json if the file has something else than what is expected. Values that are outside of their limits are not used, and
	/// described in mistakes.
	template<typename T>
	static T ReadValue(const nlohmann::json& json, std::vector<std::string>& mistakes)
	{
		static_assert(IsWString<T> || IsReflectable<T> || IsVector<T> || IsMap<T> || IsNumberOrText<T>, "This type can't be stored in a file.");

		if constexpr (IsWString<T>)
		{
			return Utf8ToWString(json.get<std::string>());
		}
		else if constexpr (IsReflectable<T>)
		{
			T object {};
			ReadObject(json.get<nlohmann::json::object_t>(), object, mistakes);
			return object;
		}
		else if constexpr (IsVector<T>)
		{
			T list;
			for (const auto& item : json.get<nlohmann::json::array_t>())
				list.emplace_back(ReadValue<typename T::value_type>(item, mistakes));
			return list;
		}
		else if constexpr (IsMap<T>)
		{
			T map;
			for (const auto& [key, item] : json.get<nlohmann::json::object_t>())
				map[ReadValue<typename T::key_type>(key, mistakes)] = ReadValue<typename T::mapped_type>(item, mistakes);
			return map;
		}
		else
		{
			return json.get<T>();
		}
	}

	/// Returns what is wrong with the value, or an empty text.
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

	/// Fields that are not in the file keep their value.
	template<typename T>
	static void ReadObject(const nlohmann::json::object_t& json, T& object, std::vector<std::string>& mistakes)
	{
		refl::util::for_each(refl::reflect<T>().members, [&](auto member) {
			if constexpr (!member.is_static && member.is_writable)
			{
				const auto field = json.find(member.name.c_str());
				if (field == json.end())
					return;

				auto value = ReadValue<std::remove_cvref_t<decltype(member(object))>>(field->second, mistakes);
				std::string problem;
				std::apply([&](const auto&... attributes) { (problem.append(GetProblem(attributes, value)), ...); }, refl::descriptor::get_attributes(member));
				if (problem.empty())
					member(object) = std::move(value);
				else
					mistakes.push_back(
					    std::format("{} can't be {} ({}), so it is {}", member.name.c_str(), field->second.dump(), problem, WriteValue(member(object)).dump()));
			}
		});
	}

	template<typename T>
	static nlohmann::json WriteValue(const T& value)
	{
		static_assert(IsWString<T> || IsReflectable<T> || IsVector<T> || IsMap<T> || IsNumberOrText<T>, "This type can't be stored in a file.");

		if constexpr (IsWString<T>)
		{
			return WStringToUtf8(value);
		}
		else if constexpr (IsReflectable<T>)
		{
			auto json = nlohmann::json::object();
			refl::util::for_each(refl::reflect<T>().members, [&json, &value](auto member) {
				if constexpr (!member.is_static && member.is_writable)
					json[member.name.c_str()] = WriteValue(member(value));
			});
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

	template<typename Attribute>
	static void AddAttribute(const Attribute& attribute, SettingInfo& info)
	{
		if constexpr (requires { attribute.Describe(info); })
			attribute.Describe(info);
	}

	template<typename T>
	static SettingInfo DescribeValue(const T& value)
	{
		SettingInfo info;
		info.initial = WriteValue(value);
		if constexpr (IsReflectable<T>)
		{
			info.kind = SettingInfo::Kind::Group;
			refl::util::for_each(refl::reflect<T>().members, [&info, &value](auto member) {
				if constexpr (!member.is_static && member.is_writable)
				{
					auto setting = DescribeValue(member(value));
					setting.name = member.name.c_str();
					std::apply([&setting](const auto&... attributes) { (AddAttribute(attributes, setting), ...); }, refl::descriptor::get_attributes(member));
					info.parts.push_back(std::move(setting));
				}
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
			for (const auto& [choice, name] : magic_enum::enum_entries<T>())
				info.choices.emplace_back(name, static_cast<int>(choice));
		}
		else if constexpr (std::is_arithmetic_v<T>)
		{
			info.kind = std::is_floating_point_v<T> ? SettingInfo::Kind::Decimal : SettingInfo::Kind::Number;
			info.minimum = static_cast<double>(std::numeric_limits<T>::lowest());
			info.maximum = static_cast<double>((std::numeric_limits<T>::max)()); // NOLINT(readability-redundant-parentheses): max is a macro of Windows
		}
		return info;
	}

	/// Lists what is in a file but is not a setting, for example because of a typo.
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

	/// Called when a file exists but its contents could not be used. The file itself is left alone, but some plugins save to it again later
	/// (e.g. when a player changes something), so a copy is kept as well.
	static void KeepUnreadableFile(const std::string& fileName, const std::string& problem)
	{
		const std::string copy = fileName + ".invalid";
		// Not std::filesystem::copy_file, which needs a function that older versions of Wine don't have
		const bool copied = CopyFileA(fileName.c_str(), copy.c_str(), FALSE);

		const std::string message = std::format("Unable to load {}: {}. Some or all of its settings are at their defaults. {}",
		    fileName,
		    problem,
		    copied ? std::format("The file has been copied to {}.", copy) : std::format("The file could not be copied to {}.", copy));
		Console::ConErr(message);
		AddLog(LogType::Normal, LogLevel::Err, message);
	}

  public:
	//! Describes a class with settings, with their default values.
	template<typename T>
	static SettingInfo Describe()
	{
		return DescribeValue(T());
	}

	/// <summary>
	/// Save an instance of a class/struct to a JSON file.
	/// Exceptions will be thrown for invalid file names.
	/// </summary>
	/// <typeparam name="T">The type you want to save as an JSON file.</typeparam>
	/// <param name="t">The instance of the class you would like to serialize.</param>
	/// <param name="fileToSave">Where you would like to save the file. Defaults to empty string. If empty, the class
	/// meta data will be used.</param>
	template<typename T>
	static void SaveToJson(T& t, std::string fileToSave = "")
	{
		// If no file is provided, we can search the class metadata.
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
			std::error_code ec;
			std::filesystem::create_directories(folderPath, ec);
			if (!std::filesystem::exists(folderPath))
			{
				Console::ConWarn(std::format("Unable to create directories for {} when serializing json ({}).", folderPath.string(), ec.message()));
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

	template<typename T>
	static T JsonToObject(std::string fileName = "", bool createIfNotExist = true)
	{
		// If we cannot load, we return a default
		T ret;

		// If no file is provided, we can search the class metadata.
		if (fileName.empty())
		{
			fileName = dynamic_cast<Reflectable&>(ret).File();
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
			return ret;
		}

		if (!exists)
		{
			// Default constructor
			SaveToJson(ret, fileName);
			return ret;
		}

		std::ifstream file(fileName);
		if (!file || !file.is_open() || !file.good())
		{
			Console::ConWarn(std::format("Unable to open JSON file {}", fileName));
			return ret;
		}

		std::string problem;
		try
		{
			// Load data from file.
			std::stringstream buffer;
			buffer << file.rdbuf();
			file.close();
			const auto json = nlohmann::json::parse(buffer.str());

			if (json.is_object())
			{
				std::vector<std::string> mistakes;
				ReadObject(json.get<nlohmann::json::object_t>(), ret, mistakes);
				for (const auto& mistake : mistakes)
					Console::ConErr(std::format("{}: {}", fileName, mistake));

				std::string unknown;
				FindUnknown(json, WriteValue(ret), "", unknown);
				if (!unknown.empty())
					Console::ConWarn(std::format("{} has settings that don't exist, so they are removed: {}", fileName, unknown));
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
			return ret;
		}

		// If we resave the file after processing, it will trim any unrelated data, and any missing fields
		SaveToJson(ret, fileName);

		return ret;
	}
};
