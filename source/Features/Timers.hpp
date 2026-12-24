#pragma once
#include "Global.hpp"

/** @brief Timer: forgets the bans whose time is over. */
void TimerTempBanCheck();

/** @brief Timer: kicks the players who have to leave. */
void TimerCheckKick();

/** @brief Timer: finishes what waits for a while when a player goes to the character menu or disconnects, and stops the NPCs if the server is too slow. */
void TimerNPCAndF1Check();
