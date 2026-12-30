#pragma once

#include <FLHook/Admin/Blowfish.hpp>
#include <FLHook/Export.hpp>
#include <FLHook/Helpers/Error.hpp>
#include <FLHook/Types.hpp>
#include <FLHook/Windows.hpp>

#include <memory>
#include <string>
#include <vector>

/** @brief What an admin may do. */
enum AdminRights : uint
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

/**
 * @brief Finds the names of the rights, for example for the command setadmin.
 * @return The names in lower case. The first one is superadmin.
 */
DLL std::vector<std::wstring> GetRightNames();

/**
 * @brief Sends an event to the programs that are connected to the admin socket, and to the plugins.
 * @param text The event, e.g. "kill victim=Bob by=Alice".
 */
DLL void ProcessEvent(const std::wstring& text);

/** @brief An admin who has typed a command, with the functions to answer it. */
class CCmds
{
	bool hasAnswered_ = false;

  protected:
	~CCmds() = default;

  public:
	DWORD rights = 0;
#ifdef FLHOOK
	/**
	 * @brief Runs a command, and writes to the log who has typed it.
	 * @param text The command with its arguments.
	 */
	void ExecuteCommandString(const std::wstring& text);

	/**
	 * @brief Sets what this admin may do.
	 * @param rightsText The names of the rights, e.g. "cash, kickban".
	 */
	void SetRightsByString(const std::string& rightsText);
#endif

	/**
	 * @brief Sends an answer as it is. Commands use Print instead.
	 * @param text The text.
	 */
	virtual void DoPrint(const std::string& text) = 0;

	/**
	 * @brief Sends the reason why a command did not work.
	 * @param text The text.
	 */
	DLL virtual void DoPrintError(const std::string& text) { DoPrint(text); }

	/**
	 * @brief Answers a command.
	 * @param text The text.
	 */
	DLL void Print(const std::string& text);

	/**
	 * @brief Answers a command. Programs recognise by "OK" and "ERR" whether it worked, so they get these words. Everybody else gets plain sentences.
	 * @param forPrograms The answer for programs on the admin socket.
	 * @param forPeople The answer for everybody else.
	 */
	DLL void Print(const std::string& forPrograms, const std::string& forPeople);

	/** @brief Answers that the command worked, after everything else was printed. People only read "Done." if that was nothing. */
	DLL void Ok();

	/**
	 * @brief Answers that the command did not work.
	 * @param reason The reason.
	 */
	DLL void Fail(const std::string& reason);

	/**
	 * @brief Answers that the command did not work.
	 * @param err The reason.
	 */
	DLL void PrintError(Error err);

	/**
	 * @brief Answers with the reason if something did not work.
	 * @param result What a function has returned.
	 * @return True if it did not work.
	 */
	template<typename T>
	bool HasFailed(const cpp::result<T, Error>& result)
	{
		if (result.has_error())
			PrintError(result.error());
		return result.has_error();
	}

	/**
	 * @brief Answers whether something worked.
	 * @param result What a function has returned.
	 * @param forPeople What the command has done and to whom, for everybody except programs, e.g. "Kicked Bob."
	 */
	void Answer(const cpp::result<void, Error>& result, const std::string& forPeople)
	{
		if (!HasFailed(result))
			Print("OK", forPeople);
	}

	/**
	 * @brief Who this is, for the log.
	 * @return The name of the character, or a description like "Admin console".
	 */
	DLL virtual std::wstring GetAdminName() { return L""; };

	/**
	 * @brief Checks whether this is a player in the game.
	 * @return True if that is the case.
	 */
	DLL virtual bool IsPlayer() { return false; }

	/**
	 * @brief Checks whether this is a program on the admin socket, and not somebody who can read.
	 * @return True if that is the case.
	 */
	DLL virtual bool IsProgram() { return false; }
};

/** @brief An admin who types commands in the chat of the game. */
class CInGame final : public CCmds
{
  public:
	uint client = 0;
	std::wstring adminName;
	DLL void DoPrint(const std::string& text) override;

	/**
	 * @brief Reads what this admin may do.
	 * @param adminFile The file "flhookadmin.ini" of the account.
	 */
	DLL void ReadRights(const std::string& adminFile);
	DLL std::wstring GetAdminName() override;
	DLL bool IsPlayer() override { return true; }
};

/** @brief A program on the admin socket. */
class CSocket final : public CCmds
{
  public:
	SOCKET socket {};
	std::shared_ptr<BLOWFISH_CTX> blowfish;
	bool isAuthed = false;
	bool isEventMode = false;
	bool isUnicode = false;
	bool isEncrypted = false;
	std::string ip;
	ushort port = 0;

	DLL void DoPrint(const std::string& text) override;
	DLL std::wstring GetAdminName() override;
	DLL bool IsProgram() override { return true; }
};
