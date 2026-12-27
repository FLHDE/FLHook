#pragma once

// Limits for the settings of plugins, which are checked when the file is loaded, and what the window of the server shows about them

#include <FLHook/Helpers/Concepts.hpp>
#include <FLHook/Helpers/Error.hpp>
#include <FLHook/Serialization/SettingInfo.hpp>
#include <FLHook/Types.hpp>

#include <refl.hpp>

#include <algorithm>
#include <format>
#include <sstream>
#include <string>

/** @brief The lowest value that a setting can have. */
template<typename T>
    requires IsNumeric<T>
struct AttrMin : refl::attr::usage::field
{
	const T val;
	explicit constexpr AttrMin(T v) noexcept : val(v) {}

	/**
	 * @brief Checks a value.
	 * @param comp The value.
	 * @return An error if it is too low.
	 */
	cpp::result<void, std::string> Validate(const T& comp) const
	{
		if (comp >= val)
		{
			return {};
		}
		return cpp::fail(std::string("it is too low"));
	}

	/**
	 * @brief Tells the window the lowest value.
	 * @param info The description of the setting.
	 */
	void Describe(SettingInfo& info) const { info.minimum = static_cast<double>(val); }
};

/** @brief The highest value that a setting can have. */
template<typename T>
    requires IsNumeric<T>
struct AttrMax : refl::attr::usage::field
{
	const T val;

	explicit constexpr AttrMax(T v) noexcept : val(v) {}

	/**
	 * @brief Checks a value.
	 * @param comp The value.
	 * @return An error if it is too high.
	 */
	cpp::result<void, std::string> Validate(const T& comp) const
	{
		if (comp <= val)
		{
			return {};
		}
		return cpp::fail(std::string("it is too high"));
	}

	/**
	 * @brief Tells the window the highest value.
	 * @param info The description of the setting.
	 */
	void Describe(SettingInfo& info) const { info.maximum = static_cast<double>(val); }
};

/** @brief The text can't be empty or only have spaces. */
template<typename T>
    requires StringRestriction<T>
struct AttrNotEmptyNotWhiteSpace : refl::attr::usage::field
{
	explicit constexpr AttrNotEmptyNotWhiteSpace() noexcept {}

	/**
	 * @brief Checks a value.
	 * @param comp The value.
	 * @return An error if there is nothing but spaces.
	 */
	cpp::result<void, std::string> Validate(const T& comp) const
	{
		if (comp.empty() || std::ranges::all_of(comp, [](const auto& c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; }))
		{
			return cpp::fail(std::string("it is empty"));
		}
		return {};
	}
};

/** @brief How many characters a text can have. */
template<typename T>
    requires StringRestriction<T>
struct AttrMaxLength : refl::attr::usage::field
{
	const uint val;
	explicit constexpr AttrMaxLength(uint v) noexcept : val(v) {}

	/**
	 * @brief Checks a value.
	 * @param comp The value.
	 * @return An error if it is too long.
	 */
	cpp::result<void, std::string> Validate(const T& comp) const
	{
		if (comp.length() > val)
		{
			return cpp::fail(std::format("it is longer than {} characters", val));
		}
		return {};
	}
};

/** @brief How many characters a text needs. */
template<typename T>
    requires StringRestriction<T>
struct AttrMinLength : refl::attr::usage::field
{
	const uint val;
	explicit constexpr AttrMinLength(uint v) noexcept : val(v) {}

	/**
	 * @brief Checks a value.
	 * @param comp The value.
	 * @return An error if it is too short.
	 */
	cpp::result<void, std::string> Validate(const T& comp) const
	{
		if (comp.length() < val)
		{
			return cpp::fail(std::format("it is shorter than {} characters", val));
		}
		return {};
	}
};

template<typename T>
using AttrLambda = cpp::result<void, std::string> (*)(T);

template<typename T, typename TT>
concept LambdaConstraint = std::is_same_v<T, AttrLambda<TT>>;

/** @brief Checks a setting with a function of the plugin. */
template<typename T, typename Lambda>
struct AttrCustom : refl::attr::usage::field
{
	Lambda func;
	explicit constexpr AttrCustom(const Lambda& l) noexcept : func(l) {}

	/**
	 * @brief Checks a value.
	 * @param comp The value.
	 * @return What is wrong with it if it is not allowed, or an error.
	 */
	cpp::result<void, std::string> Validate(const T& comp) const { return func(comp); }
};

/** @brief The text or the list can't be empty. */
template<typename T>
struct AttrNotEmpty : refl::attr::usage::field
{
	explicit constexpr AttrNotEmpty() noexcept {}

	/**
	 * @brief Checks a value.
	 * @param comp The value.
	 * @return An error if it is empty.
	 */
	cpp::result<void, std::string> Validate(const T& comp) const
	{
		if (comp.empty())
		{
			return cpp::fail(std::string("it is empty"));
		}
		return {};
	}
};

/** @brief What the window calls the setting, if its name in the file is not clear enough. */
struct AttrName : refl::attr::usage::field
{
	const char* name;
	explicit constexpr AttrName(const char* name) noexcept : name(name) {}

	/** @brief Adds the name to the description of the setting. */
	void Describe(SettingInfo& info) const { info.title = name; }
};

/** @brief Explains the setting to the admins of the server. */
struct AttrHelp : refl::attr::usage::field
{
	const char* text;
	explicit constexpr AttrHelp(const char* text) noexcept : text(text) {}

	/** @brief Adds the help text to the description of the setting. */
	void Describe(SettingInfo& info) const { info.help = text; }
};

/** @brief Tells what a text, or each text in a list, is the nickname of, so that it can be chosen. For a map, the first one is for its keys. */
struct AttrPick : refl::attr::usage::field
{
	GameList list;
	GameList mapValues;
	explicit constexpr AttrPick(GameList list, GameList mapValues = GameList::None) noexcept : list(list), mapValues(mapValues) {}

	/** @brief Adds the list to the description of the setting. */
	void Describe(SettingInfo& info) const
	{
		if (info.kind != SettingInfo::Kind::Map)
			return SetList(info, list);

		info.list = list;
		SetList(info.parts.front(), mapValues);
	}

  private:
	/**
	 * @brief Sets the list to pick from. For a setting with several values, each of them is picked from it.
	 * @param info The description of the setting.
	 * @param list The list.
	 */
	static void SetList(SettingInfo& info, GameList list)
	{
		if (info.kind == SettingInfo::Kind::List)
			SetList(info.parts.front(), list);
		else
			info.list = list;
	}
};

/** @brief Names the columns of a map, for example "Restart" and "Cost". The first one is not needed if AttrPick tells what the keys are. */
struct AttrColumns : refl::attr::usage::field
{
	const char* key;
	const char* value;
	explicit constexpr AttrColumns(const char* key, const char* value = "") noexcept : key(key), value(value) {}

	/** @brief Adds the titles of the columns to the description of the setting. */
	void Describe(SettingInfo& info) const
	{
		info.keyName = key;
		info.parts.front().name = value;
	}
};

/** @brief The text is the path of a file that is written, so the window lets admins browse for it. A path without a drive starts in the folder EXE. */
struct AttrFile : refl::attr::usage::field
{
	explicit constexpr AttrFile() noexcept {}

	/** @brief Adds this to the description of the setting. */
	void Describe(SettingInfo& info) const { info.isFile = true; }
};

/** @brief Suggestions for a text, with a space between them. */
struct AttrOptions : refl::attr::usage::field
{
	const char* options;
	explicit constexpr AttrOptions(const char* options) noexcept : options(options) {}

	/** @brief Adds the possible values to the description of the setting. */
	void Describe(SettingInfo& info) const
	{
		std::istringstream stream(options);
		for (std::string option; stream >> option;)
			info.options.push_back(option);
	}
};

/**
 * @brief Suggests the names in a map of the settings, for example "npcs". For another plugin, it is "config/npc_control.json#npcs". For a map, this is about
 * its keys.
 */
struct AttrPickFrom : refl::attr::usage::field
{
	const char* source;
	explicit constexpr AttrPickFrom(const char* source) noexcept : source(source) {}

	/** @brief Adds where the values come from to the description of the setting. */
	void Describe(SettingInfo& info) const { info.source = source; }
};
