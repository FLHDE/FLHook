#pragma once

#include <FLHook/Export.hpp>

#include <functional>
#include <string>
#include <vector>

/** Changes to the files of characters. The server overwrites these files as long as the player is online, so the player is kicked, and the change is made once
 * they are gone. A plugin that needs this keeps an object of this class and calls Process in a timer. */
class OfflineChanges
{
	struct Change
	{
		std::string description;
		std::vector<std::wstring> characters;
		std::function<void()> apply;
	};

	std::vector<Change> pending;

  public:
	/** Kicks the characters, and makes the change after all of them have left. The change throws an exception if it fails. The description is written to the
	 * log with the result. */
	DLL void Add(
	    const std::string& description, const std::vector<std::wstring>& characters, const std::wstring& kickMessage, const std::function<void()>& change);

	//! Makes the changes to the characters that are offline by now.
	DLL void Process();

	//! Decrypts the file of a character, calls the function that changes it, and encrypts it again unless the server is set up not to.
	DLL static void EditCharFile(const std::string& path, const std::function<void()>& edit);
};
