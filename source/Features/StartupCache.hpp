#pragma once
#include "Global.hpp"

//! Makes the start faster: the server reads the files of all characters then, and only needs the names.
namespace StartupCache
{
	void Init();
	void Done();
} // namespace StartupCache
