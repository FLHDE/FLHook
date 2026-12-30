#pragma once

#include <FLHook/Export.hpp>

#include <functional>
#include <string>
#include <vector>

/**
 * @brief Changes to the files of characters. The server overwrites these files as long as the player is online, so the player is kicked, and the change is made
 * once they are gone. A plugin that needs this keeps an object of this class and calls Process in a timer.
 */
class OfflineChanges
{
	/** @brief What has to be done when the players are gone. */
	struct Change
	{
		std::string description;
		std::vector<std::wstring> characters;
		std::function<void()> apply;
	};

	std::vector<Change> pending;

  public:
	/**
	 * @brief Kicks some characters, and makes a change after all of them have left.
	 * @param description What it is about. It is written to the log with the result.
	 * @param characters The names of the characters.
	 * @param kickMessage What the players are told.
	 * @param change Makes the change. It throws an exception if it fails.
	 */
	DLL void Add(
	    const std::string& description, const std::vector<std::wstring>& characters, const std::wstring& kickMessage, const std::function<void()>& change);

	/** @brief Makes the changes to the characters that are offline by now. */
	DLL void Process();
};
