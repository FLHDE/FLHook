#include "Internet.hpp"

#include <thread>

#pragma comment(lib, "winhttp.lib")

namespace Plugins::Discord
{
	/** @brief The threads that were started. Only the thread of the server uses this. */
	struct Threads
	{
		std::vector<std::thread> list;

		/** @brief Lets go of those that are still running when the server ends. */
		~Threads()
		{
			for (auto& thread : list)
				thread.detach();
		}
	};
	static Threads threads;

	/** @brief Starts a thread. */
	void RunInBackground(const std::function<void()>& work)
	{
		std::erase_if(threads.list, [](std::thread& thread) {
			const bool hasEnded = WaitForSingleObject(thread.native_handle(), 0) == WAIT_OBJECT_0;
			if (hasEnded)
				thread.join();
			return hasEnded;
		});
		threads.list.emplace_back(work);
	}

	/** @brief Waits until all threads have ended. */
	void WaitForThreads(std::chrono::milliseconds patience)
	{
		using Clock = std::chrono::steady_clock;
		const auto end = Clock::now() + patience;
		for (auto& thread : threads.list)
		{
			const auto rest = std::chrono::duration_cast<std::chrono::milliseconds>(end - Clock::now()).count();
			if (WaitForSingleObject(thread.native_handle(), static_cast<DWORD>(std::max<long long>(rest, 0))) == WAIT_OBJECT_0)
				thread.join();
			else
				thread.detach();
		}
		threads.list.clear();
	}

	/** @brief The parts of an address. */
	struct Address
	{
		std::wstring host;
		INTERNET_PORT port = 0;
		std::wstring path;
		bool isEncrypted = false;
	};

	/**
	 * @brief Splits an address into its parts.
	 * @param text The address.
	 * @return The parts, or nothing if it is not an address.
	 */
	static std::optional<Address> SplitAddress(const std::string& text)
	{
		// Web sockets use the same ports and the same encryption, but Windows doesn't know their addresses
		std::wstring address = Utf8ToWString(text);
		if (address.starts_with(L"ws://") || address.starts_with(L"wss://"))
			address.replace(0, 2, L"http");

		URL_COMPONENTS parts {sizeof(parts)};
		parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = static_cast<DWORD>(-1); // asks for them
		if (!WinHttpCrackUrl(address.c_str(), 0, 0, &parts) || !parts.lpszHostName)
			return std::nullopt;

		return Address {
		    std::wstring(parts.lpszHostName, parts.dwHostNameLength),
		    parts.nPort,
		    std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) + std::wstring(parts.lpszExtraInfo, parts.dwExtraInfoLength),
		    parts.nScheme == INTERNET_SCHEME_HTTPS,
		};
	}

	/** @brief Prepares a request to a web server. */
	Request OpenRequest(const std::string& method, const std::string& address)
	{
		constexpr int TIMEOUT = 10'000; // for each step, in milliseconds

		const auto parts = SplitAddress(address);
		if (!parts)
			return {};

		// Discord wants to know the name of a program in this way, and refuses others
		constexpr auto NAME = L"DiscordBot (https://github.com/FLHDE/FLHook, " FLHOOK_VERSION_NUMBER ")";
		Request result;
		result.session.reset(WinHttpOpen(NAME, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
		if (!result.session)
			return {};
		WinHttpSetTimeouts(result.session.get(), TIMEOUT, TIMEOUT, TIMEOUT, TIMEOUT);

		result.server.reset(WinHttpConnect(result.session.get(), parts->host.c_str(), parts->port, 0));
		if (!result.server)
			return {};

		result.request.reset(WinHttpOpenRequest(result.server.get(),
		    ToWide(method).c_str(),
		    parts->path.c_str(),
		    nullptr,
		    WINHTTP_NO_REFERER,
		    WINHTTP_DEFAULT_ACCEPT_TYPES,
		    parts->isEncrypted ? WINHTTP_FLAG_SECURE : 0));
		return result;
	}

	/**
	 * @brief Reads the text of an answer.
	 * @param request The request.
	 * @return The text. It ends after a megabyte, because nobody needs more here.
	 */
	static std::string ReadText(HINTERNET request)
	{
		constexpr size_t LIMIT = 1024 * 1024;
		std::string text;
		std::array<char, 4096> part {};
		DWORD size = 0;
		while (text.size() < LIMIT && WinHttpReadData(request, part.data(), static_cast<DWORD>(part.size()), &size) && size > 0)
			text.append(part.data(), size);
		return text;
	}

	/**
	 * @brief Sends JSON to a web server, and waits for the answer.
	 * @param method What the web server should do.
	 * @param address The address.
	 * @param token The token of the bot.
	 * @param json What is sent.
	 * @return The answer.
	 */
	static Answer SendAndWait(const std::string& method, const std::string& address, const std::string& token, std::string json)
	{
		const auto [session, server, request] = OpenRequest(method, address);
		const auto headers = std::format(L"Content-Type: application/json\r\nAuthorization: Bot {}", Utf8ToWString(token));
		const auto size = static_cast<DWORD>(json.size());
		if (!request || !WinHttpSendRequest(request.get(), headers.c_str(), static_cast<DWORD>(-1), json.data(), size, size, 0) ||
		    !WinHttpReceiveResponse(request.get(), nullptr))
			return {};

		DWORD status = 0;
		DWORD statusSize = sizeof(status);
		WinHttpQueryHeaders(
		    request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX);
		return {status, ReadText(request.get())};
	}

	/** @brief Sends JSON to a web server, or asks it for something. */
	std::future<Answer> SendJson(const std::string& method, const std::string& address, const std::string& token, const std::string& json)
	{
		const auto promise = std::make_shared<std::promise<Answer>>();
		RunInBackground([promise, method, address, token, json] {
			try
			{
				promise->set_value(SendAndWait(method, address, token, json));
			}
			catch (const std::exception&)
			{
				promise->set_value({});
			}
		});
		return promise->get_future();
	}
} // namespace Plugins::Discord
