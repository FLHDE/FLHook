#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	cpp::result<std::string, Error> GetCharFilePath(const std::variant<uint, std::wstring>& player)
	{
		const auto acc = Hk::Client::ExtractAccount(player);
		if (acc.has_error() || !acc.value())
			return cpp::fail(Error::CharacterDoesNotExist);

		const auto file = Hk::Client::GetCharFileName(player);
		if (file.has_error())
			return cpp::fail(file.error());

		std::string path = CoreGlobals::c()->accPath + wstos(Hk::Client::GetAccountDirName(acc.value())) + "\\" + wstos(file.value()) + ".fl";
		if (!std::filesystem::exists(path))
			return cpp::fail(Error::CharacterDoesNotExist);

		return path;
	}

	cpp::result<std::list<std::wstring>, Error> ReadCharFile(const std::variant<uint, std::wstring>& player)
	{
		return ReadFromCharFile(player, [](const std::string& file) {
			std::list<std::wstring> lines;
			std::ifstream ifs(file);
			for (std::string line; getline(ifs, line);)
				lines.emplace_back(stows(line));
			return lines;
		});
	}

	cpp::result<void, Error> WriteCharFile(const std::variant<uint, std::wstring>& player, std::wstring wscData)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX)
		{
			return cpp::fail(Error::InvalidClientId);
		}

		const auto file = GetCharFilePath(player);
		if (file.has_error())
			return cpp::fail(file.error());

		const std::string& scCharFile = file.value();
		const bool bEncode = Hk::Client::IsEncoded(scCharFile);
		const std::string scFileToWrite = bEncode ? scCharFile + ".ini" : scCharFile;

		std::ofstream ofs;
		ofs.open(scFileToWrite.c_str(), std::ios_base::out);
		if (!ofs.is_open())
			return cpp::fail(Error::UnknownError);

		size_t iPos = 0;
		while ((iPos = wscData.find(L"\\n")) != -1)
		{
			std::wstring wscLine = wscData.substr(0, iPos);
			ofs << wstos(wscLine) << '\n';
			wscData.erase(0, iPos + 2);
		}

		if (!wscData.empty())
			ofs << wstos(wscData);

		ofs.close();
		if (bEncode)
		{
			// Only drop the plaintext copy once the encoded charfile has actually been written, otherwise a
			// failed write leaves the player with no charfile at all.
			if (!FlcEncodeFile(scFileToWrite.c_str(), scCharFile.c_str()))
				return cpp::fail(Error::UnknownError);

			DeleteFile(scFileToWrite.c_str());
		}
		return {};
	}

	cpp::result<void, Error> SaveChar(const std::variant<uint, std::wstring>& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		void* pJmp = SRV_ADDR(0x7EFA8);
		char szNop[2] = {'\x90', '\x90'};
		char szTestAlAl[2] = {'\x74', '\x44'};
		WriteProcMem(pJmp, szNop, sizeof(szNop)); // nop the SinglePlayer() check
		try
		{
			pub::Save(client, 1);
		}
		catch (...)
		{
			WriteProcMem(pJmp, szTestAlAl, sizeof(szTestAlAl)); // restore
			throw;
		}
		WriteProcMem(pJmp, szTestAlAl, sizeof(szTestAlAl)); // restore

		return {};
	}

	void SaveChar(ClientId client)
	{
		SaveChar(std::variant<uint, std::wstring>(client));
	}

	cpp::result<void, Error> PlayerRecalculateCRC(ClientId client)
	{
		try
		{
			const PlayerData* pd = &Players[client];
			char* ACCalcCRC = SRV_ADDR(0x6FAF0);
			__asm {
			pushad
			mov ecx, [pd]
			call[ACCalcCRC]
			mov ecx, [pd]
			mov[ecx + 320h], eax
			popad
			}
		}
		catch (...)
		{
			return cpp::fail(Error::InvalidClientId);
		}

		return {};
	}
} // namespace Hk::Player

std::string GetUserFilePath(const std::variant<uint, std::wstring>& player, const std::string& scExtension)
{
	const auto acc = Hk::Client::ExtractAccount(player);
	if (acc.has_error() || !acc.value())
		return "";

	const auto file = Hk::Client::GetCharFileName(player);
	if (file.has_error())
		return "";

	return CoreGlobals::c()->accPath + wstos(Hk::Client::GetAccountDirName(acc.value())) + "\\" + wstos(file.value()) + scExtension;
}
