#pragma once
#include "Global.hpp"

//! Kicks the players whose address or host name is banned in the settings.
namespace AddressBans
{
	//! Starts the thread that looks up the host names. This can take seconds, so the server doesn't wait for it.
	void Start();
	void Stop();
	//! Checks the address of a player who has just logged in, and has the host name looked up.
	void CheckAddress(ClientId client, const std::wstring& address);
	//! Timer: Checks the host names that have been found.
	void CheckHostNames();
} // namespace AddressBans
