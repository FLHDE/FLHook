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
