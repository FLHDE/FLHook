#pragma once
#include "Global.hpp"

/**
 * @brief Registers the server with more list servers, so that players find it in all of these lists on the internet. FLServer itself only knows the one in
 * freelancer.ini. All of this happens on the thread that FLServer has for its own list server.
 */
namespace ListServers
{
	/** @brief Reads the settings. From now on, the server registers itself whenever players may join over the internet. */
	void Start();

	/** @brief Disconnects from the list servers. */
	void Stop();
} // namespace ListServers
