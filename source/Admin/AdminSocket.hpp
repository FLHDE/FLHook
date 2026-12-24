#pragma once

// The programs of admins connect to the admin socket to send commands, and to receive events.
namespace AdminSocket
{
	//! Opens the ports that are in the settings. Those that can't be opened are only reported.
	void Open();
	//! Closes the ports and all connections.
	void Close();
	//! Accepts new connections, and executes the commands that have arrived.
	void ProcessCommands();
} // namespace AdminSocket
