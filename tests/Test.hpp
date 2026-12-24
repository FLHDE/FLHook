#pragma once

#include "Global.hpp"
#include "FakeNetwork.hpp"
#include "Hooks/Interface.hpp"

#include <doctest/doctest.h>

//! So that a failed test shows the texts
template<>
struct doctest::StringMaker<std::wstring>
{
	static String convert(const std::wstring& text) { return ('"' + wstos(text) + '"').c_str(); }
};

using Lines = std::vector<std::wstring>;

//! What FLHook has written to its console since the last time
std::vector<std::string> TakeConsole();

//! Lets the server run as if this time had passed, for what FLHook only does after a while.
void Wait(uint seconds);

//! Runs an admin command. Returns the answer.
Lines RunAsAdmin(const std::wstring& command);
//! The same for a program on the admin socket
Lines RunAsProgram(const std::wstring& command);

//! Somebody who plays on the server, in a new account with a new character. They leave at the end of the test.
struct Player
{
	uint client;
	const std::wstring name;
	const std::wstring account;

	explicit Player(const std::wstring& name);
	~Player();
	Player(const Player&) = delete;
	Player& operator=(const Player&) = delete;

	//! Plays with this character. A new one is on Planet Manhattan.
	void Select(const std::wstring& character) const;
	void GoToCharacterList() const;
	//! Adds another character to the account.
	void CreateCharacter(const std::wstring& character) const;
	void Launch() const;
	//! Selects the ship of another player.
	void Target(const Player& other) const;
	//! Buys goods on the base. Returns what the player can read then.
	Lines Buy(const std::string& good, int count) const;
	//! Asks for permission to dock at an object in space. Returns what the player can read then.
	Lines AskToDock(const std::string& object) const;
	Lines CancelDocking() const;
	void Leave() const;
	//! Connects to the server again, after they have left or were kicked. They still have to select a character.
	void ComeBack();

	//! Writes in the chat. Returns what the player can read then.
	Lines Say(const std::wstring& text, uint to = SpecialChatIds::SYSTEM) const;
	//! What was in the chat since the last time
	Lines Read() const;
};

//! Loads a plugin like the server does. Settings that the test does not give have their defaults. The plugin is unloaded at the end of the test.
class LoadedPlugin
{
	std::string name_;

  public:
	explicit LoadedPlugin(const std::string& name, const std::string& settings = "");
	~LoadedPlugin();
	LoadedPlugin(const LoadedPlugin&) = delete;
	LoadedPlugin& operator=(const LoadedPlugin&) = delete;
};
