#pragma once

//! Sends an event to the programs that are connected to the admin socket.
DLL void ProcessEvent(const std::wstring& text);

//! An admin who has typed a command, with the functions to answer it
class CCmds
{
  protected:
	~CCmds() = default;

  private:
	bool bId = false;
	bool bShortCut = false;
	bool bSelf = false;
	bool bTarget = false;

  public:
	DWORD rights = 0;
#ifdef FLHOOK
	void ExecuteCommandString(const std::wstring& wscCmd);
	void SetRightsByString(const std::string& scRightStr);
	std::wstring wscCurCmdString;
#endif

	virtual void DoPrint(const std::string& text) = 0;
	DLL void PrintError(Error err);
	DLL std::wstring ArgCharname(uint iArg);
	DLL int ArgInt(uint iArg) const;
	DLL uint ArgUInt(uint iArg) const;
	DLL float ArgFloat(uint iArg) const;
	DLL std::wstring ArgStr(uint iArg) const;
	DLL std::wstring ArgStrToEnd(uint iArg);
	DLL void Print(const std::string& text);
	DLL virtual std::wstring GetAdminName() { return L""; };
	DLL virtual bool IsPlayer() { return false; }
};

class CInGame final : public CCmds
{
  public:
	uint client = 0;
	std::wstring wscAdminName;
	DLL void DoPrint(const std::string& text) override;
	DLL void ReadRights(const std::string& scIniFile);
	DLL std::wstring GetAdminName() override;
	DLL bool IsPlayer() override { return true; }
};

class CSocket final : public CCmds
{
  public:
	SOCKET s {};
	std::shared_ptr<BLOWFISH_CTX> bfc;
	bool bAuthed;
	bool bEventMode;
	bool bUnicode;
	bool bEncrypted = false;
	std::string sIP;
	ushort iPort = 0;

	CSocket()
	{
		bAuthed = false;
		bEventMode = false;
		bUnicode = false;
	}
	DLL void DoPrint(const std::string& text) override;
	DLL std::wstring GetAdminName() override;
};
