#pragma once

// Things that several plugins have in their settings

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Math.hpp>
#include <FLHook/Helpers/Message.hpp>
#include <FLHook/Serialization/Attributes.hpp>

#include <refl.hpp>

#include <algorithm>
#include <string>

/** @brief A number is picked between these two. */
struct Range
{
	int minimum = 0;
	int maximum = 0;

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
	MessageFormat format = MessageFormat::Normal;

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
	MessageColor color = MessageColor::White;
	MessageFormat format = MessageFormat::Normal;

	/**
	 * @brief Sends the text to a player.
	 * @param client The player.
	 */
	void Send(ClientId client) const { Hk::Message::FMsg(client, Hk::Message::FormatMsg(color, format, text)); }
};

REFL_AUTO(type(Range), field(minimum), field(maximum));
REFL_AUTO(type(TextStyle), field(color), field(format));
REFL_AUTO(type(MessageLine), field(text), field(color), field(format));
REFL_AUTO(type(Vector), field(x), field(y), field(z));
