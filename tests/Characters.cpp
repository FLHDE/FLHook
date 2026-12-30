#include "Test.hpp"

// The admin commands for characters.

/**
 * @brief Checks whether a command has worked.
 * @param command The command.
 * @return True if it has answered "OK".
 */
static bool HasWorked(const std::wstring& command)
{
	const auto lines = RunAsProgram(command);
	CAPTURE(command);
	return !lines.empty() && lines.back().find(L"OK") != std::wstring::npos;
}

TEST_CASE("A character keeps the mail with a new name")
{
	const Player anna(L"Anna");
	REQUIRE(MailManager::Get()->SendNewMail(L"Anna", {.subject = "Hello", .author = "Bob", .body = "How are you?"}).has_value());
	CHECK(HasWorked(L"rename Anna Cleo"));
	CHECK(MailManager::Get()->GetUnreadMail(L"Cleo").value() == 1);
}
