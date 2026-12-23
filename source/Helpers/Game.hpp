#pragma once
#include "Global.hpp"

//! Finds the DLLs and objects of the game. Throws an exception if a DLL is missing, some are only there when the server runs.
void FindGame();
void FindMemoryFunctions();
