#pragma once

// The programs of admins connect to the admin socket to send commands, and to receive events.
namespace AdminSocket
{
	//! Opens the ports that are in the settings. Throws an exception if one of them is in use.
	void Open();
	//! Nobody can connect any more. Those who are connected stay.
	void CloseListeners();
	//! Closes the ports and all connections.
	void Close();
	//! Accepts new connections, and executes the commands that have arrived.
	void ProcessCommands();
} // namespace AdminSocket
