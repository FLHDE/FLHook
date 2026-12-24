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

template<typename T>
    requires IsNumeric<T>
struct AttrMin : refl::attr::usage::field
{
	const T val;
	explicit constexpr AttrMin(T v) noexcept : val(v)
	{
		// no impl
	}

	cpp::result<void, std::string> Validate(const T& comp) const
	{
		if (comp >= val)
		{
			return {};
		}
		return cpp::fail(std::string("Value was below minimum threshold"));
	}

	void Describe(SettingInfo& info) const { info.minimum = static_cast<double>(val); }
};

template<typename T>
    requires IsNumeric<T>
struct AttrMax : refl::attr::usage::field
{
	const T val;

	explicit constexpr AttrMax(T v) noexcept : val(v)
	{
		// no impl
	}

	cpp::result<void, std::string> Validate(const T& comp) const
	{
		if (comp <= val)
		{
			return {};
		}
		return cpp::fail(std::string("Value was above maximum threshold"));
	}

	void Describe(SettingInfo& info) const { info.maximum = static_cast<double>(val); }
};

template<typename T>
    requires StringRestriction<T>
struct AttrNotEmptyNotWhiteSpace : refl::attr::usage::field
{
	explicit constexpr AttrNotEmptyNotWhiteSpace() noexcept
	{
		// no impl
	}

	cpp::result<void, std::string> Validate(const T& comp) const
	{
		if (comp.empty() || std::ranges::all_of(comp, [](const auto& c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; }))
		{
			return cpp::fail(std::string("Value was empty"));
		}
		return {};
	}
};

template<typename T>
    requires StringRestriction<T>
struct AttrMaxLength : refl::attr::usage::field
{
	const uint val;
	explicit constexpr AttrMaxLength(uint v) noexcept : val(v)
	{
		// no impl
	}

	cpp::result<void, std::string> Validate(const T& comp) const
	{
		if (comp.length() > val)
		{
			return cpp::fail(std::format("Value {} was above max of {}", comp.length(), val));
		}
		return {};
	}
};

template<typename T>
    requires StringRestriction<T>
struct AttrMinLength : refl::attr::usage::field
{
	const uint val;
	explicit constexpr AttrMinLength(uint v) noexcept : val(v)
	{
		// no impl
	}

	cpp::result<void, std::string> Validate(const T& comp) const
	{
		if (comp.length() < val)
		{
			return cpp::fail(std::format("Value {} was below max of {}", comp.length(), val));
		}
		return {};
	}
};

template<typename T>
using AttrLambda = cpp::result<void, std::string> (*)(T);

template<typename T, typename TT>
concept LambdaConstraint = std::is_same_v<T, AttrLambda<TT>>;

template<typename T, typename Lambda>
struct AttrCustom : refl::attr::usage::field
{
	Lambda func;
	explicit constexpr AttrCustom(const Lambda& l) noexcept : func(l)
	{
		// no impl
	}

	cpp::result<void, std::string> Validate(const T& comp) const { return func(comp); }
};

template<typename T>
struct AttrNotEmpty : refl::attr::usage::field
{
	explicit constexpr AttrNotEmpty() noexcept
	{
		// no impl
	}

	cpp::result<void, std::string> Validate(const T& comp) const
	{
		if (comp.empty())
		{
			return cpp::fail(std::string("Value was empty"));
		}
		return {};
	}
};

//! What the window calls the setting, if its name in the file is not clear enough.
struct AttrName : refl::attr::usage::field
{
	const char* name;
	explicit constexpr AttrName(const char* name) noexcept : name(name) {}

	void Describe(SettingInfo& info) const { info.title = name; }
};

//! Explains the setting to the admins of the server.
struct AttrHelp : refl::attr::usage::field
{
	const char* text;
	explicit constexpr AttrHelp(const char* text) noexcept : text(text) {}

	void Describe(SettingInfo& info) const { info.help = text; }
};

//! Tells what a text, or each text in a list, is the nickname of, so that it can be chosen. For a map, the first one is for its keys.
struct AttrPick : refl::attr::usage::field
{
	GameList list;
	GameList mapValues;
	explicit constexpr AttrPick(GameList list, GameList mapValues = GameList::None) noexcept : list(list), mapValues(mapValues) {}

	void Describe(SettingInfo& info) const
	{
		if (info.kind != SettingInfo::Kind::Map)
			return SetList(info, list);

		info.list = list;
		SetList(info.parts.front(), mapValues);
	}

  private:
	static void SetList(SettingInfo& info, GameList list)
	{
		if (info.kind == SettingInfo::Kind::List)
			SetList(info.parts.front(), list);
		else
			info.list = list;
	}
};

//! Names the columns of a map, for example "Restart" and "Cost". The first one is not needed if AttrPick tells what the keys are.
struct AttrColumns : refl::attr::usage::field
{
	const char* key;
	const char* value;
	explicit constexpr AttrColumns(const char* key, const char* value = "") noexcept : key(key), value(value) {}

	void Describe(SettingInfo& info) const
	{
		info.keyName = key;
		info.parts.front().name = value;
	}
};

//! Suggestions for a text, with a space between them.
struct AttrOptions : refl::attr::usage::field
{
	const char* options;
	explicit constexpr AttrOptions(const char* options) noexcept : options(options) {}

	void Describe(SettingInfo& info) const
	{
		std::istringstream stream(options);
		for (std::string option; stream >> option;)
			info.options.push_back(option);
	}
};

//! Suggests the names in a map of the settings, for example "npcs". For another plugin, it is "config/npc_control.json#npcs". For a map, this is about its
//! keys.
struct AttrPickFrom : refl::attr::usage::field
{
	const char* source;
	explicit constexpr AttrPickFrom(const char* source) noexcept : source(source) {}

	void Describe(SettingInfo& info) const { info.source = source; }
};
