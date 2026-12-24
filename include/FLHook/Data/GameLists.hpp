#pragma once

// The lists that the window of the server offers, most of them of things in the game that have a nickname

/** @brief What a nickname can be the name of. */
enum class GameList
{
	None,
	Bases,
	Systems,
	Factions,
	Ships,
	Loadouts, // of ships and of solars
	Equipment,
	Goods, // everything that can be in a cargo hold
	SolarArchetypes,
	Sounds,
	Pilots,
	BodyParts,
	AsteroidFields, // the zones with asteroids
	Jumps,          // jump gates and jump holes
	Formations,     // the names that players get on the radio, for example Alpha. These have a number instead of a nickname.
	Texts,          // everything that the game can show, for example the names of ships. These have a number too.
	PlayerCommands,
};
