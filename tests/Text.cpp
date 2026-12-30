#include "Test.hpp"

TEST_CASE("Texts keep their letters when they are converted")
{
	CHECK(ToWide(ToNarrow(L"M\u00FCller 1")) == L"M\u00FCller 1");
	CHECK(Utf8ToWString(WStringToUtf8(L"M\u00FCller 1")) == L"M\u00FCller 1");
	CHECK(ToNarrow(L"").empty());
	CHECK(ToWide("").empty());
}

TEST_CASE("Texts of the code page end at the first zero")
{
	CHECK(ToNarrow(std::wstring(L"ab\0cd", 5)) == "ab");
	CHECK(ToWide(std::string("ab\0cd", 5)) == L"ab");
}

TEST_CASE("Lower case is the same for both kinds of text")
{
	CHECK(ToLower(std::wstring(L"Li01_01_BASE")) == L"li01_01_base");
	CHECK(ToLower(std::string("Li01_01_BASE")) == "li01_01_base");
}

TEST_CASE("Things are counted with the right ending")
{
	CHECK(CountOf(0, "ship") == "0 ships");
	CHECK(CountOf(1, "ship") == "1 ship");
	CHECK(CountOf(2, "ship") == "2 ships");
}

TEST_CASE("Large numbers have commas")
{
	CHECK(ToMoneyStr(999) == L"999");
	CHECK(ToMoneyStr(5000U) == L"5,000");
	CHECK(ToMoneyStr(-123456) == L"-123,456");
	CHECK(ToMoneyStr(12345678901LL) == L"12,345,678,901");
}

TEST_CASE("Small and large letters are the same for nicknames")
{
	CHECK(IsSameText("Li01_01_Base", "li01_01_BASE"));
	CHECK_FALSE(IsSameText("li01", "li01_01"));
	CHECK(IsTextBefore("Br01", "li01"));
	CHECK_FALSE(IsTextBefore("LI01", "li01"));
}
