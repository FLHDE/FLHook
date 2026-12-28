#pragma once

// Things that several plugins have in their settings

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Math.hpp>
#include <FLHook/Helpers/Message.hpp>
#include <FLHook/Serialization/Setting.hpp>

#include <algorithm>
#include <string>
#include <tuple>

/** @brief A number is picked between these two. */
struct Range
{
	int minimum = 0;
	SETTING(minimum);
	int maximum = 0;
	SETTING(maximum);

	/**
	 * @brief Chooses a random number between these two.
	 * @return The number, which can also be one of the two.
	 */
	int GetRandom() const { return Hk::Math::RandomInt(minimum, (std::max)(minimum, maximum)); }
};

/** @brief What a message looks like. */
struct TextStyle
{
	MessageColor color = MessageColor::White;
	SETTING(color);
	MessageFormat format = MessageFormat::Normal;
	SETTING(format);

	/**
	 * @brief Gives a text this format.
	 * @param text The text.
	 * @return The text for Hk::Message::FMsg and the similar functions.
	 */
	std::wstring Apply(const std::wstring& text) const { return Hk::Message::FormatMsg(color, format, text); }
};

/** @brief A line for the chat. */
struct MessageLine
{
	std::wstring text;
	SETTING(text);
	MessageColor color = MessageColor::White;
	SETTING(color);
	MessageFormat format = MessageFormat::Normal;
	SETTING(format);

	/**
	 * @brief Sends the text to a player.
	 * @param client The player.
	 */
	void Send(ClientId client) const { Hk::Message::FMsg(client, Hk::Message::FormatMsg(color, format, text)); }
};

/** @brief The coordinates of a position or a rotation. */
template<>
struct SettingsOfGameClass<Vector>
{
	/**
	 * @brief Finds the settings.
	 * @return The settings.
	 */
	static constexpr auto Get() { return std::tuple(DescribeSetting("x", &Vector::x), DescribeSetting("y", &Vector::y), DescribeSetting("z", &Vector::z)); }
};
