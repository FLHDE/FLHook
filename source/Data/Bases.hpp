#pragma once
#include "Global.hpp"

/** @brief Finds all bases, and loads the systems that they are in. */
void LoadBases();

/**
 * @brief Reads which goods the bases sell and buy, and at which price.
 * @return False if the file of the game can't be read.
 */
bool LoadBaseMarket();
