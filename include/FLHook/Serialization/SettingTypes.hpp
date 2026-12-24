#pragma once

// Things that several plugins have in their settings

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Math.hpp>
#include <FLHook/Helpers/Message.hpp>
#include <FLHook/Serialization/Attributes.hpp>

#include <refl.hpp>

#include <algorithm>
#include <string>

struct Range
{
	int minimum = 0;
	int maximum = 0;

	//! Returns a random number between these two, or one of them.
	int GetRandom() const { return Hk::Math::RandomInt(minimum, (std::max)(minimum, maximum)); }
};

//! What a message looks like
struct TextStyle
{
	MessageColor color = MessageColor::White;
	MessageFormat format = MessageFormat::Normal;

	//! Returns the text the way it has to be sent, for example with Hk::Message::FMsg.
	std::wstring Apply(const std::wstring& text) const { return Hk::Message::FormatMsg(color, format, text); }
};

//! A line for the chat
struct MessageLine
{
	std::wstring text;
	MessageColor color = MessageColor::White;
	MessageFormat format = MessageFormat::Normal;

	void Send(ClientId client) const { Hk::Message::FMsg(client, Hk::Message::FormatMsg(color, format, text)); }
};

REFL_AUTO(type(Range), field(minimum), field(maximum));
REFL_AUTO(type(TextStyle), field(color), field(format));
REFL_AUTO(type(MessageLine), field(text), field(color), field(format));
REFL_AUTO(type(Vector), field(x), field(y), field(z));
