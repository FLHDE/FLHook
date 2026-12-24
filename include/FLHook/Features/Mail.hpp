#pragma once

#include <FLHook/Export.hpp>
#include <FLHook/Helpers/Error.hpp>
#include <FLHook/Helpers/Sql.hpp>
#include <FLHook/Singleton.hpp>
#include <FLHook/Types.hpp>

#include <array>
#include <chrono>
#include <string>
#include <variant>
#include <vector>

/** @brief Keeps the mail of the players in a database. */
class DLL MailManager : public Singleton<MailManager>
{
	/**
	 * @brief Finds the name under which mail is stored.
	 * @param character The character, as client ID or name.
	 * @return The name, or an empty text if there is no such character.
	 */
	static std::string GetCharacterName(const std::variant<uint, std::wstring>& character);

  public:
	/** @brief One mail. */
	struct MailItem
	{
		int64 id = 0;
		bool unread = true;
		std::string subject;
		std::string author;
		std::string body;
		int64 timestamp = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
		std::string characterName;
	};

  private:
	SQLite::Database db = SqlHelpers::Create("mail.sqlite");

	/** @brief Why something did not work. */
	enum class ErrorTypes
	{
		InvalidCharacter,
		SubjectTooLong,
		AuthorTooLong,
		BodyTooLong,
		MailIdNotFound
	};

	/**
	 * @brief Describes an error.
	 * @param err The error.
	 * @return The text for players.
	 */
	static std::string GetErrorCode(ErrorTypes err)
	{
		constexpr std::array errors = {"There is no such character.",
		    "The subject can have up to 32 characters.",
		    "The author can have up to 36 characters.",
		    "The text can have up to 255 characters.",
		    "You have no mail with this number."};
		return errors[static_cast<size_t>(err)];
	}

  public:
	/** @brief Opens the database, and creates the table if there is none. */
	MailManager();

	/**
	 * @brief Sends a mail to a character.
	 * @param character The character, as client ID or name.
	 * @param item The mail.
	 * @return An error if it could not be sent.
	 */
	cpp::result<void, std::string> SendNewMail(const std::variant<uint, std::wstring>& character, const MailItem& item) const;

	/**
	 * @brief Reads the mail of a character, the newest first.
	 * @param character The character, as client ID or name.
	 * @param ignoreRead Whether mail that has been read is left out.
	 * @param page Which 15 of them. The first page is 1.
	 * @return The mail, or an error.
	 */
	cpp::result<std::vector<MailItem>, std::string> GetMail(const std::variant<uint, std::wstring>& character, const bool& ignoreRead, const int& page);

	/**
	 * @brief Reads one mail, which counts as read after that.
	 * @param character The character, as client ID or name.
	 * @param index The number of the mail.
	 * @return The mail, or an error.
	 */
	cpp::result<MailItem, std::string> GetMailById(const std::variant<uint, std::wstring>& character, const int64& index);

	/**
	 * @brief Deletes one mail.
	 * @param character The character, as client ID or name.
	 * @param index The number of the mail.
	 * @return An error if it could not be deleted.
	 */
	cpp::result<void, std::string> DeleteMail(const std::variant<uint, std::wstring>& character, const int64& index) const;

	/**
	 * @brief Deletes all mail of a character.
	 * @param character The character, as client ID or name.
	 * @param readMailOnly Whether mail that has not been read stays.
	 * @return How many have been deleted, or an error.
	 */
	cpp::result<int64, std::string> PurgeAllMail(const std::variant<uint, std::wstring>& character, const bool& readMailOnly);

	/**
	 * @brief Gives the mail of a character to the new name.
	 * @param oldCharacterName The name until now.
	 * @param newCharacterName The new name, which has to exist.
	 * @return How many have been changed, or an error.
	 */
	cpp::result<int64, std::string> UpdateCharacterName(const std::string& oldCharacterName, const std::string& newCharacterName);

	/**
	 * @brief Counts the mail that a character has not read.
	 * @param character The character, as client ID or name.
	 * @return How many there are, or an error.
	 */
	cpp::result<int64, std::string> GetUnreadMail(const std::variant<uint, std::wstring>& character);

	/**
	 * @brief Tells a player if there is mail that they have not read.
	 * @param character The character, as client ID or name.
	 */
	void SendMailNotification(const std::variant<uint, std::wstring>& character);

	/** @brief Deletes the mail of characters that no longer exist. */
	void CleanUpOldMail();
};
