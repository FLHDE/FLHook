#pragma once

#include <FLHook/Admin/Blowfish.hpp>
#include <FLHook/Export.hpp>
#include <FLHook/Helpers/Error.hpp>
#include <FLHook/Types.hpp>
#include <FLHook/Windows.hpp>

#include <memory>
#include <string>

//! What an admin may do
enum CCMDS_RIGHTS : uint
{
	RIGHT_NOTHING = 0,
	RIGHT_SUPERADMIN = 0xFFFFFFFF,
	RIGHT_MSG = (1 << 0),
	RIGHT_KICKBAN = (1 << 1),
	RIGHT_EVENTMODE = (1 << 2),
	RIGHT_CASH = (1 << 3),
	RIGHT_BEAMKILL = (1 << 4),
	RIGHT_REPUTATION = (1 << 5),
	RIGHT_CARGO = (1 << 6),
	RIGHT_CHARACTERS = (1 << 7),
	RIGHT_SETTINGS = (1 << 8),
	RIGHT_PLUGINS = (1 << 9),
	RIGHT_OTHER = (1 << 10),
	RIGHT_SPECIAL1 = (1 << 11),
	RIGHT_SPECIAL2 = (1 << 12),
	RIGHT_SPECIAL3 = (1 << 13),
};

//! Sends an event to the programs that are connected to the admin socket.
DLL void ProcessEvent(const std::wstring& text);

//! An admin who has typed a command, with the functions to answer it
class CCmds
{
	bool hasAnswered_ = false;

  protected:
	~CCmds() = default;

  public:
	DWORD rights = 0;
#ifdef FLHOOK
	void ExecuteCommandString(const std::wstring& wscCmd);
	void SetRightsByString(const std::string& scRightStr);
#endif

	virtual void DoPrint(const std::string& text) = 0;
	DLL virtual void DoPrintError(const std::string& text) { DoPrint(text); }

	// The answers to a command. Programs recognise by "OK" and "ERR" whether it worked, so they get these words. Everybody else gets plain sentences.
	DLL void Print(const std::string& text);
	DLL void Print(const std::string& forPrograms, const std::string& forPeople);
	//! The command worked. People only read "Done." if they were told nothing else.
	DLL void Ok();
	//! The command did not work.
	DLL void Fail(const std::string& reason);
	DLL void PrintError(Error err);
	//! Tells the reason if something did not work. Returns whether that is the case.
	template<typename T>
	bool HasFailed(const cpp::result<T, Error>& result)
	{
		if (result.has_error())
			PrintError(result.error());
		return result.has_error();
	}
	//! For commands that have nothing to tell except whether they worked
	void Answer(const cpp::result<void, Error>& result)
	{
		if (!HasFailed(result))
			Ok();
	}

	DLL virtual std::wstring GetAdminName() { return L""; };
	DLL virtual bool IsPlayer() { return false; }
	//! Whether this is a program on the admin socket, and not somebody who can read
	DLL virtual bool IsProgram() { return false; }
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
	DLL bool IsProgram() override { return true; }
};
