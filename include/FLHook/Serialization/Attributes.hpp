#pragma once

// What SETTING can say about a setting apart from its explanation: limits, which are checked when the file is loaded, and what helps to choose a value in the
// window of the server. An attribute has a function Validate, Describe, or both.

#include <FLHook/Helpers/Error.hpp>
#include <FLHook/Serialization/SettingInfo.hpp>

#include <algorithm>
#include <format>
#include <sstream>
#include <string>
#include <type_traits>

/** @brief SETTING looks in here by itself. Other code needs the name of the namespace. */
namespace SettingAttributes
{
	/** @brief The lowest value that a number can have. */
	struct Min
	{
		double minimum;
		explicit constexpr Min(double minimum) : minimum(minimum) {}

		/**
		 * @brief Checks a value.
		 * @param value The value.
		 * @return An error if it is too low.
		 */
		template<typename T>
		cpp::result<void, std::string> Validate(const T& value) const
		{
			static_assert(std::is_arithmetic_v<T>, "Only a number can have a Min.");
			if (value >= static_cast<T>(minimum))
				return {};
			return cpp::fail(std::string("it is too low"));
		}

		/**
		 * @brief Adds this to the description of a setting.
		 * @param info The description.
		 */
		void Describe(SettingInfo& info) const { info.minimum = minimum; }
	};

	/** @brief The highest value that a number can have. */
	struct Max
	{
		double maximum;
		explicit constexpr Max(double maximum) : maximum(maximum) {}

		/**
		 * @brief Checks a value.
		 * @param value The value.
		 * @return An error if it is too high.
		 */
		template<typename T>
		cpp::result<void, std::string> Validate(const T& value) const
		{
			static_assert(std::is_arithmetic_v<T>, "Only a number can have a Max.");
			if (value <= static_cast<T>(maximum))
				return {};
			return cpp::fail(std::string("it is too high"));
		}

		/**
		 * @brief Adds this to the description of a setting.
		 * @param info The description.
		 */
		void Describe(SettingInfo& info) const { info.maximum = maximum; }
	};

	/** @brief The text, the list or the map can't be empty. */
	struct NotEmpty
	{
		/**
		 * @brief Checks a value.
		 * @param value The value.
		 * @return An error if it is empty.
		 */
		template<typename T>
		cpp::result<void, std::string> Validate(const T& value) const
		{
			if (value.empty())
				return cpp::fail(std::string("it is empty"));
			return {};
		}
	};

	/** @brief The text can't be empty or only have spaces. */
	struct NotBlank
	{
		/**
		 * @brief Checks a value.
		 * @param value The value.
		 * @return An error if there is nothing but spaces.
		 */
		template<typename T>
		cpp::result<void, std::string> Validate(const T& value) const
		{
			if (std::ranges::all_of(value, [](const auto& c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; }))
				return cpp::fail(std::string("it is empty"));
			return {};
		}
	};

	/** @brief How many characters a text needs. */
	struct MinLength
	{
		size_t minimum;
		explicit constexpr MinLength(size_t minimum) : minimum(minimum) {}

		/**
		 * @brief Checks a value.
		 * @param value The value.
		 * @return An error if it is too short.
		 */
		template<typename T>
		cpp::result<void, std::string> Validate(const T& value) const
		{
			if (value.length() < minimum)
				return cpp::fail(std::format("it is shorter than {} characters", minimum));
			return {};
		}
	};

	/** @brief How many characters a text can have. */
	struct MaxLength
	{
		size_t maximum;
		explicit constexpr MaxLength(size_t maximum) : maximum(maximum) {}

		/**
		 * @brief Checks a value.
		 * @param value The value.
		 * @return An error if it is too long.
		 */
		template<typename T>
		cpp::result<void, std::string> Validate(const T& value) const
		{
			if (value.length() > maximum)
				return cpp::fail(std::format("it is longer than {} characters", maximum));
			return {};
		}
	};

	/** @brief Checks a setting with a function of the plugin. It gets the value, and returns a cpp::result<void, std::string> with what is wrong with it. */
	template<typename Function>
	struct Check
	{
		Function function;
		explicit constexpr Check(const Function& function) : function(function) {}

		/**
		 * @brief Checks a value.
		 * @param value The value.
		 * @return What is wrong with it if it is not allowed.
		 */
		template<typename T>
		cpp::result<void, std::string> Validate(const T& value) const
		{
			return function(value);
		}
	};

	/** @brief What the window calls the setting, if its name in the file is not clear enough. */
	struct Title
	{
		const char* title;
		explicit constexpr Title(const char* title) : title(title) {}

		/**
		 * @brief Adds this to the description of a setting.
		 * @param info The description.
		 */
		void Describe(SettingInfo& info) const { info.title = title; }
	};

	/** @brief Tells what a text, or each text in a list, is the nickname of, so that it can be chosen. For a map, the first one is for its keys. */
	struct Pick
	{
		GameList list;
		GameList mapValues;
		explicit constexpr Pick(GameList list, GameList mapValues = GameList::None) : list(list), mapValues(mapValues) {}

		/**
		 * @brief Adds this to the description of a setting.
		 * @param info The description.
		 */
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

	/**
	 * @brief Suggests the names in a map of the settings, for example "npcs". For another plugin, it is "config/npc_control.json#npcs". For a map, this is
	 * about its keys.
	 */
	struct PickFrom
	{
		const char* source;
		explicit constexpr PickFrom(const char* source) : source(source) {}

		/**
		 * @brief Adds this to the description of a setting.
		 * @param info The description.
		 */
		void Describe(SettingInfo& info) const { info.source = source; }
	};

	/** @brief Suggestions for a text, with a space between them. */
	struct Suggestions
	{
		const char* suggestions;
		explicit constexpr Suggestions(const char* suggestions) : suggestions(suggestions) {}

		/**
		 * @brief Adds this to the description of a setting.
		 * @param info The description.
		 */
		void Describe(SettingInfo& info) const
		{
			std::istringstream stream(suggestions);
			for (std::string suggestion; stream >> suggestion;)
				info.options.push_back(suggestion);
		}
	};

	/** @brief Names the columns of a map, for example "Restart" and "Cost". The first one is not needed if Pick tells what the keys are. */
	struct Columns
	{
		const char* key;
		const char* value;
		explicit constexpr Columns(const char* key, const char* value = "") : key(key), value(value) {}

		/**
		 * @brief Adds this to the description of a setting.
		 * @param info The description.
		 */
		void Describe(SettingInfo& info) const
		{
			info.keyName = key;
			info.parts.front().name = value;
		}
	};

	/** @brief The text is the path of a file that is written, so the window lets admins browse for it. A path without a drive starts in the folder EXE. */
	struct FilePath
	{
		/**
		 * @brief Adds this to the description of a setting.
		 * @param info The description.
		 */
		void Describe(SettingInfo& info) const { info.isFile = true; }
	};
} // namespace SettingAttributes
