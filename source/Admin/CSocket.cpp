#include "CSocket.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CSocket::DoPrint(const std::string& textIn)
{
	std::wstring text = stows(textIn);
	if (!text.ends_with(L'\n'))
		text += L'\n';
	text = ReplaceStr(text, L"\n", L"\r\n");

	const int bufferSize = 300000;
	setsockopt(this->s, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&bufferSize), sizeof(bufferSize));

	std::string data = bUnicode ? std::string(reinterpret_cast<const char*>(text.data()), text.size() * sizeof(wchar_t)) : wstos(text);
	if (bEncrypted)
	{
		// Only blocks of 8 bytes can be encrypted, so the last one is filled up with zeros.
		data.resize((data.size() + 7) / 8 * 8);
		SwapBytes(data.data(), data.size());
		Blowfish_Encrypt(bfc.get(), data.data(), data.size());
		SwapBytes(data.data(), data.size());
	}

	send(this->s, data.data(), static_cast<int>(data.size()), 0);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

std::wstring CSocket::GetAdminName()
{
	std::wstring wscReturn = L"Socket connection (";
	wscReturn += stows(this->sIP);
	wscReturn += L":";
	wscReturn += std::to_wstring(this->iPort);
	wscReturn += L")";
	return wscReturn;
}
