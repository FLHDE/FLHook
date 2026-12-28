#pragma once
#include "Global.hpp"

/**
 * @brief Tells the players, and the admin socket with an event, who has killed a player.
 * @param client The player who died.
 * @param damage The last damage.
 */
void AnnounceDeath(ClientId client, DamageList damage);
