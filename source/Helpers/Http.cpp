#include "Global.hpp"

#include <winhttp.h>

#include <thread>

namespace Hk::Http
{
	/** @brief Closes what WinHTTP has opened. */
	struct Closer
	{
		void operator()(HINTERNET handle) const { WinHttpCloseHandle(handle); }
	};
	using Handle = std::unique_ptr<std::remove_pointer_t<HINTERNET>, Closer>;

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
		const std::wstring address = Utf8ToWString(text);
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
	 * @param text The address.
	 * @param json What is sent.
	 * @return The answer.
	 */
	static Answer SendAndWait(const std::string& method, const std::string& text, std::string json)
	{
		constexpr int TIMEOUT = 10'000; // for each step, in milliseconds

		const auto address = SplitAddress(text);
		if (!address)
			return {};

		const Handle session(WinHttpOpen(L"FLHook", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
		if (!session)
			return {};
		WinHttpSetTimeouts(session.get(), TIMEOUT, TIMEOUT, TIMEOUT, TIMEOUT);

		const Handle connection(WinHttpConnect(session.get(), address->host.c_str(), address->port, 0));
		if (!connection)
			return {};

		const Handle request(WinHttpOpenRequest(connection.get(),
		    ToWide(method).c_str(),
		    address->path.c_str(),
		    nullptr,
		    WINHTTP_NO_REFERER,
		    WINHTTP_DEFAULT_ACCEPT_TYPES,
		    address->isEncrypted ? WINHTTP_FLAG_SECURE : 0));
		const auto size = static_cast<DWORD>(json.size());
		if (!request || !WinHttpSendRequest(request.get(), L"Content-Type: application/json", static_cast<DWORD>(-1), json.data(), size, size, 0) ||
		    !WinHttpReceiveResponse(request.get(), nullptr))
			return {};

		DWORD status = 0;
		DWORD statusSize = sizeof(status);
		WinHttpQueryHeaders(
		    request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX);
		return {status, ReadText(request.get())};
	}

	/** @brief Sends JSON to a web server, for example to a webhook of Discord. */
	std::future<Answer> SendJson(const std::string& method, const std::string& address, const std::string& json)
	{
		std::promise<Answer> promise;
		auto answer = promise.get_future();

		// Nobody waits for the thread, so that a plugin can be unloaded at any time. FLHook itself stays loaded until all of its threads have ended.
		std::thread([promise = std::move(promise), method, address, json]() mutable {
			try
			{
				promise.set_value(SendAndWait(method, address, json));
			}
			catch (const std::exception&)
			{
				promise.set_value({});
			}
		}).detach();
		return answer;
	}
} // namespace Hk::Http
