#pragma once
#include "Global.hpp"

/** @brief Finds the DLLs of the game and functions in them, once the server has loaded them all. Throws an exception if one is missing. */
void FindGameFunctions();

/** @brief Finds the objects of the game for the connections and the load, which are only there when the server runs. */
void FindGameObjects();

/** @brief Finds the functions with which the game allocates memory. */
void FindMemoryFunctions();
