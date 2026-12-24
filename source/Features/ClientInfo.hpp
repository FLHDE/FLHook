#pragma once
#include "Global.hpp"

/**
 * @brief Forgets everything about a player, because the next one gets the same client ID.
 * @param client The player.
 */
void ClearClientInfo(ClientId client);

/**
 * @brief Loads what a player has set with commands like /set and /ignore.
 * @param client The player.
 */
void LoadUserSettings(ClientId client);
