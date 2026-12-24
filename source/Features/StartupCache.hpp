#pragma once
#include "Global.hpp"

/** @brief Makes the start faster: the server reads the files of all characters then, and only needs the names. */
namespace StartupCache
{
	/** @brief Makes the start of the server faster. Has to be called before it. */
	void Init();

	/** @brief Undoes this after the start of the server, and saves the cache. */
	void Done();
} // namespace StartupCache
