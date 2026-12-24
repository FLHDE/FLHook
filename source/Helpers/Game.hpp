#pragma once
#include "Global.hpp"

/** @brief Finds the DLLs and objects of the game. Throws an exception if a DLL is missing. Some are only there when the server runs. */
void FindGame();

/** @brief Finds the functions with which the game allocates memory. */
void FindMemoryFunctions();
