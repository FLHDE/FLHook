#pragma once

#include <FLHook.hpp>

#include <winhttp.h>

#include <chrono>
#include <functional>
#include <future>

// Talking to web servers. All of the waiting happens in threads, because the players must not wait for it.

namespace Plugins::Discord
{
	/**
	 * @brief Starts a thread.
	 * @param work What it does.
	 */
	void RunInBackground(const std::function<void()>& work);

	/**
	 * @brief Waits until all threads have ended, because the plugin can't be unloaded before.
	 * @param patience How long to wait at most. The plugin stays in memory if a thread needs longer.
	 */
	void WaitForThreads(std::chrono::milliseconds patience);

	/** @brief Closes what WinHTTP has opened. */
	struct Closer
	{
		void operator()(HINTERNET handle) const { WinHttpCloseHandle(handle); }
	};
	using Handle = std::unique_ptr<std::remove_pointer_t<HINTERNET>, Closer>;

	/** @brief A request that has not been sent yet. It needs the other two as long as it exists, and has to be closed first. */
	struct Request
	{
		Handle session;
		Handle server;
		Handle request;
	};

	/**
	 * @brief Prepares a request to a web server.
	 * @param method What the web server should do, for example "GET".
	 * @param address The address, which starts with https://, http://, wss:// or ws://.
	 * @return The request. It is empty if this did not work, for example because it is not an address.
	 */
	Request OpenRequest(const std::string& method, const std::string& address);

	/** @brief What a web server has answered. */
	struct Answer
	{
		uint status = 0; // for example 200 if everything is fine, or 0 if there was no connection
		std::string text;
	};

	/**
	 * @brief Sends JSON to a web server, or asks it for something.
	 * @param method What the web server should do, for example "POST" or "GET".
	 * @param address The address, which starts with https:// or http://.
	 * @param token The token of the bot.
	 * @param json What is sent. It is empty if there is only a question.
	 * @return The answer as soon as there is one. Look in a timer whether it is ready.
	 */
	std::future<Answer> SendJson(const std::string& method, const std::string& address, const std::string& token, const std::string& json);
} // namespace Plugins::Discord
