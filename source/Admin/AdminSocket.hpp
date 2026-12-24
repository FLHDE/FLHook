#pragma once

/** @brief The programs of admins connect to the admin socket to send commands, and to receive events. */
namespace AdminSocket
{
	/** @brief Opens the ports that are in the settings. Those that can't be opened are only reported. */
	void Open();

	/** @brief Closes the ports and all connections. */
	void Close();

	/** @brief Accepts new connections, and runs the commands that have arrived. */
	void ProcessCommands();
} // namespace AdminSocket
