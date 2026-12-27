#pragma once

// What the window of the server has to know about settings to offer a form for them. Serializer::Describe creates it.

#include <FLHook/Data/GameLists.hpp>

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

/** @brief Describes a setting, and the settings in it. */
struct SettingInfo
{
	/** @brief What kind of value a setting has. */
	enum class Kind
	{
		Switch,
		Number, // without a fraction
		Decimal,
		Text,
		Choice,
		Color,
		Group, // a Reflectable
		List,
		Map,
	};

	Kind kind = Kind::Text;
	std::string name;
	std::string title; // what the window calls it, if not by its name
	std::string help;
	double minimum = 0; // of numbers
	double maximum = 0;
	GameList list = GameList::None; // what a text is the nickname of. For a map, this is about its keys.
	std::string keyName;            // what the keys of a map are called, if not by the name of the list
	std::vector<std::string> choices;
	std::vector<std::string> options; // suggestions for a text, or for the keys of a map
	std::string source;               // the map in the settings whose keys are the suggestions
	bool isFile = false;              // whether a text is the path of a file
	// The settings in a group. For a list or a map, this is one, which stands for each of the values in it.
	std::vector<SettingInfo> parts;
	nlohmann::json initial;
};
