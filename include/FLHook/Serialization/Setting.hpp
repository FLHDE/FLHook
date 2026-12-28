#pragma once

// SETTING, which describes a setting for the file and for the window of the server

#include <FLHook/Serialization/Attributes.hpp>

#include <tuple>
#include <type_traits>
#include <utility>

/** @brief A member of a class that Serializer reads and writes, and what the window shows about it. */
template<typename Class, typename Value, typename... Attributes>
struct Setting
{
	const char* name;
	const char* help;
	Value Class::* member;
	std::tuple<Attributes...> attributes;
};

/**
 * @brief Describes a member that needs no explanation, for example because only the plugin itself writes the file.
 * @param name Its name in the file.
 * @param member The member.
 * @return The description.
 */
template<typename Class, typename Value>
constexpr Setting<Class, Value> DescribeSetting(const char* name, Value Class::* member, const std::tuple<>& = {})
{
	return {name, "", member, {}};
}

/**
 * @brief Describes a setting.
 * @param name Its name in the file.
 * @param member The member.
 * @param description The explanation for the admins of the server, and more about it, see Attributes.hpp.
 * @return The description.
 */
template<typename Class, typename Value, typename... Attributes>
constexpr Setting<Class, Value, Attributes...> DescribeSetting(
    const char* name, Value Class::* member, const std::tuple<const char*, Attributes...>& description)
{
	return std::apply(
	    [&](const char* help, const Attributes&... attributes) { return Setting<Class, Value, Attributes...> {name, help, member, {attributes...}}; },
	    description);
}

/**
 * @brief Lets SETTING count the settings of a class. Each SETTING adds a function CountSettings for the next higher number to the class. A call with the
 * highest number uses the last of these functions, because its argument is the closest one.
 */
template<int Number>
struct SettingCount : SettingCount<Number - 1>
{
	static constexpr int value = Number;
};

/** @brief No settings yet. */
template<>
struct SettingCount<0>
{
	static constexpr int value = 0;
};

using MaximumSettingCount = SettingCount<100>;

/** @brief What the first SETTING of each class finds. */
SettingCount<0> CountSettings(SettingCount<0>);

/**
 * @brief Makes a member of a class a setting. It belongs below the member:
 *
 *     uint maximumShips = 5;
 *     SETTING(maximumShips, "How many ships a player can have.", Min(1));
 *
 * After the member come the explanation for the admins, and what else there is to say about it, see Attributes.hpp. Both can be left out. The name of the
 * member is also its name in the file. Members without SETTING are not in the file. The window and the guide have the same order as the class.
 */
#define SETTING(member, ...)                                                                                     \
	static constexpr int numberOf_##member = decltype(CountSettings(MaximumSettingCount()))::value;              \
	static SettingCount<numberOf_##member + 1> CountSettings(SettingCount<numberOf_##member + 1>);               \
	constexpr auto GetSetting(std::integral_constant<int, numberOf_##member>) const                              \
	{                                                                                                            \
		using namespace SettingAttributes;                                                                       \
		return DescribeSetting(#member, &std::remove_cvref_t<decltype(*this)>::member, std::tuple(__VA_ARGS__)); \
	}

/**
 * @brief The settings of a class that can't contain SETTING itself, because it belongs to the game. For such a class, this has a function Get, which returns a
 * tuple with the results of DescribeSetting.
 */
template<typename T>
struct SettingsOfGameClass;

template<typename T>
concept IsGameClassWithSettings = requires { SettingsOfGameClass<T>::Get(); };

template<typename T>
concept HasSettings = IsGameClassWithSettings<T> || requires { T::CountSettings(MaximumSettingCount()); };

/**
 * @brief Calls a function for each setting of a class, in the order of the class.
 * @param object An object of this class.
 * @param function The function. Its argument is the Setting.
 */
template<typename T, typename Function>
void ForEachSetting(const T& object, const Function& function)
{
	static_assert(HasSettings<T>, "This class needs a SETTING below each member that is in the file.");

	if constexpr (IsGameClassWithSettings<T>)
	{
		std::apply([&](const auto&... settings) { (function(settings), ...); }, SettingsOfGameClass<T>::Get());
	}
	else
	{
		constexpr int COUNT = decltype(T::CountSettings(MaximumSettingCount()))::value;
		[&]<int... Numbers>(std::integer_sequence<int, Numbers...>) {
			(function(object.GetSetting(std::integral_constant<int, Numbers>())), ...);
		}(std::make_integer_sequence<int, COUNT>());
	}
}
