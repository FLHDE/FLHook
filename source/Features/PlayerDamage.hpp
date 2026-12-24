#pragma once
#include "Global.hpp"

/**
 * @brief Checks whether one player may damage another one now.
 * @param client The player who attacks.
 * @param clientTarget The player who is attacked, or 0.
 * @return True if that is the case.
 */
bool AllowPlayerDamage(ClientId client, ClientId clientTarget);
