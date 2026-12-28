#pragma once

#include <FLHook.hpp>

namespace Plugins::Discord
{
	/**
	 * @brief A connection to a web server that stays open, so that both sides can send something at any time. All of the waiting happens in the background, so
	 * none of the functions keeps the players waiting.
	 */
	class WebSocket
	{
	  public:
		/**
		 * @brief Starts to connect.
		 * @param address The address, which starts with wss:// or ws://.
		 */
		explicit WebSocket(const std::string& address);

		/** @brief Closes the connection. */
		~WebSocket();
		WebSocket(const WebSocket&) = delete;
		WebSocket& operator=(const WebSocket&) = delete;

		/**
		 * @brief Sends a text. If there is no connection yet, it is sent as soon as there is one.
		 * @param text The text, in UTF-8.
		 */
		void Send(const std::string& text);

		/**
		 * @brief Gets the texts that have arrived since the last time.
		 * @return The texts, in UTF-8.
		 */
		std::vector<std::string> Receive();

		/**
		 * @brief Finds out whether the connection has ended.
		 * @return True if that is the case, or if there never was one. There can still be texts that have arrived before.
		 */
		bool IsClosed() const;

		/**
		 * @brief Finds out why the web server has closed the connection.
		 * @return The number that the web server gives as the reason, or 0 if it has not said anything.
		 */
		uint GetCloseCode() const;

		/**
		 * @brief Closes the connection after everything has been sent.
		 * @param code The number that tells the web server the reason. 1000 means that everything is fine.
		 */
		void Close(ushort code = 1000);

	  private:
		struct Connection;
		std::shared_ptr<Connection> connection_; // the threads have it too
	};
} // namespace Plugins::Discord
