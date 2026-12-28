#pragma once

#include <FLHook/Export.hpp>
#include <FLHook/Types.hpp>

#include <future>
#include <string>

namespace Hk::Http
{
	/** @brief What a web server has answered. */
	struct Answer
	{
		uint status = 0; // for example 200 if everything is fine, or 0 if there was no connection
		std::string text;
	};

	/**
	 * @brief Sends JSON to a web server, for example to a webhook of Discord. This happens in the background, because the players must not wait for it.
	 * @param method What the web server should do, for example "POST".
	 * @param address The address, which starts with https:// or http://.
	 * @param json What is sent.
	 * @return The answer as soon as there is one. Look in a timer whether it is ready.
	 */
	DLL std::future<Answer> SendJson(const std::string& method, const std::string& address, const std::string& json);
} // namespace Hk::Http
