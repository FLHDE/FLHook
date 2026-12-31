#include "Test.hpp"
#include "Rename.hpp"

using Plugins::Rename::RenameCommunicator;

constexpr uint LONG_ENOUGH = 20; // to be kicked, and until the character is changed

TEST_CASE("Rename: players can rename their character")
{
	const LoadedPlugin plugin("rename", R"({"renameCost": 1000})");
	Player anna(L"Anna");
	RunAsAdmin(L"setcash Anna 5000");

	anna.Say(L"/rename Cleo");
	Wait(LONG_ENOUGH);
	CHECK(RunAsProgram(L"getcash Anna").front().starts_with(L"ERR"));
	CHECK(RunAsProgram(L"getcash Cleo") == Lines {L"cash=4000\nOK\n"});

	anna.ComeBack();
	anna.Select(L"Cleo");
	CHECK(anna.Say(L"Hello") == Lines {L"Cleo: Hello"});
	CHECK(RunAsProgram(L"getcash Cleo") == Lines {L"cash=4000\nOK\n"});
}

TEST_CASE("Rename: a character who can't get the name after all does not pay")
{
	const LoadedPlugin plugin("rename", R"({"renameCost": 1000})");
	Player anna(L"Anna");
	RunAsAdmin(L"setcash Anna 5000");

	anna.Say(L"/rename Cleo");
	const Player cleo(L"Cleo"); // somebody else was faster
	Wait(LONG_ENOUGH);
	CHECK(RunAsProgram(L"getcash Anna") == Lines {L"cash=5000\nOK\n"});
	CHECK(IsOnline(cleo));

	// The next name can follow at once
	anna.ComeBack();
	anna.Select(L"Anna");
	(void)anna.Read();
	anna.Say(L"/rename Clea");
	Wait(LONG_ENOUGH);
	CHECK(RunAsProgram(L"getcash Clea") == Lines {L"cash=4000\nOK\n"});
}

TEST_CASE("Rename: only those who know the password can use a tag")
{
	const LoadedPlugin plugin("rename", R"({"tagCost": 1000})");
	const Player anna(L"Anna");
	const Player bobby(L"Bobby");
	RunAsAdmin(L"setcash Anna 5000");
	anna.Say(L"/tag create [LN] secret The Navy");
	anna.Say(L"/tag password [LN] secret member");
	CHECK(Hk::Player::GetCash(anna.client).value() == 4000);

	bobby.Say(L"/rename [LN]Bobby");
	bobby.Say(L"/rename [LN]Bobby wrong");
	Wait(LONG_ENOUGH);
	CHECK(RunAsProgram(L"isonserver Bobby") == Lines {L"onserver=yes\nOK\n"});

	bobby.Say(L"/rename [LN]Bobby member");
	Wait(LONG_ENOUGH);
	CHECK(RunAsProgram(L"getcash [LN]Bobby") == Lines {L"cash=1000\nOK\n"});
}

TEST_CASE("Rename: players can move a character to another account")
{
	const LoadedPlugin plugin("rename", R"({"moveCost": 1000})");
	const Player anna(L"Anna");
	Player bob(L"Bob");
	RunAsAdmin(L"setcash Anna 7000");
	RunAsAdmin(L"setcash Bob 5000");

	CHECK(bob.Say(L"/movechar Nobody code") == Lines {L"There is no character with this name."});
	bob.Say(L"/movecode code");
	CHECK(bob.Say(L"/movechar Bob code") == Lines {L"This character is on your account already."});
	bob.Say(L"/movechar Anna code"); // she has not allowed it yet
	anna.Say(L"/movecode code");
	bob.Say(L"/movechar Anna wrong");
	Wait(LONG_ENOUGH);
	CHECK(RunAsProgram(L"isonserver Anna") == Lines {L"onserver=yes\nOK\n"});

	bob.Say(L"/movechar Anna code");
	Wait(LONG_ENOUGH);
	CHECK(RunAsProgram(L"getcash Bob") == Lines {L"cash=4000\nOK\n"});

	bob.ComeBack();
	bob.Select(L"Anna");
	CHECK(bob.Say(L"Hello") == Lines {L"Anna: Hello"});
	CHECK(RunAsProgram(L"getcash Anna") == Lines {L"cash=7000\nOK\n"});
}

TEST_CASE("Rename: a character who can't be moved after all costs nothing, and keeps the code")
{
	const LoadedPlugin plugin("rename", R"({"moveCost": 1000})");
	const Player anna(L"Anna");
	const Player cleo(L"Cleo");
	Player bob(L"Bob");
	for (const auto* name : {L"Bob2", L"Bob3", L"Bob4"})
		bob.CreateCharacter(name);
	bob.Select(L"Bob");
	RunAsAdmin(L"setcash Bob 5000");
	anna.Say(L"/movecode code");
	cleo.Say(L"/movecode code");
	const auto hasSameAccount = [](const wchar_t* name, const wchar_t* other) {
		return Hk::Client::GetAccountByCharName(name).value() == Hk::Client::GetAccountByCharName(other).value();
	};

	bob.Say(L"/movechar Anna code");
	bob.Say(L"/movechar Cleo code"); // there is only room for one of them
	Wait(LONG_ENOUGH);
	CHECK(hasSameAccount(L"Anna", L"Bob"));
	CHECK_FALSE(hasSameAccount(L"Cleo", L"Bob"));
	CHECK(RunAsProgram(L"getcash Bob") == Lines {L"cash=4000\nOK\n"});

	RunAsAdmin(L"deletechar Bob2");
	bob.ComeBack();
	bob.Select(L"Bob");
	bob.Say(L"/movechar Cleo code");
	Wait(LONG_ENOUGH);
	CHECK(hasSameAccount(L"Cleo", L"Bob"));
	CHECK(RunAsProgram(L"getcash Bob") == Lines {L"cash=3000\nOK\n"});
}

TEST_CASE("Rename: a code only works once")
{
	const LoadedPlugin plugin("rename", R"({"moveCost": 1000})");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const Player cleo(L"Cleo");
	RunAsAdmin(L"setcash Bob 5000");
	RunAsAdmin(L"setcash Cleo 5000");
	anna.Say(L"/movecode code");

	bob.Say(L"/movechar Anna code");
	cleo.Say(L"/movechar Anna code"); // before Bob has got the character
	Wait(LONG_ENOUGH);
	CHECK(Hk::Client::GetAccountByCharName(L"Anna").value() == Hk::Client::GetAccountByCharName(L"Bob").value());
	CHECK(RunAsProgram(L"getcash Bob") == Lines {L"cash=4000\nOK\n"});
	CHECK(RunAsProgram(L"getcash Cleo") == Lines {L"cash=5000\nOK\n"});
}

TEST_CASE("Rename: the time of the last rename stays with the character")
{
	const LoadedPlugin plugin("rename", R"({"renameCost": 0})");
	Player anna(L"Anna");
	const Player bob(L"Bob");
	const auto getTime = [](const std::wstring& account) {
		const CAccount* folder = Hk::Client::GetAccountByCharName(account).value();
		const auto file = std::filesystem::path(Hk::Client::GetCharFilePath(folder, L"[XY]Cleo")).stem().string();
		return IniGetS(Hk::Client::GetAccountFolder(folder) + "rename.ini", "General", file, "");
	};
	anna.Say(L"/rename [XY]Cleo"); // an INI file can't have such a name
	Wait(LONG_ENOUGH);
	anna.ComeBack();
	anna.CreateCharacter(L"Anna2");
	const auto time = getTime(L"Anna2");
	CHECK(time.size() == 10);

	RunAsAdmin(L"movechar [XY]Cleo Bob");
	CHECK(getTime(L"Bob") == time);
	CHECK(getTime(L"Anna2").empty());

	// A new character with this name can be renamed at once, also if the files are encrypted
	RunAsAdmin(L"movechar [XY]Cleo Anna2");
	CHECK(getTime(L"Anna2") == time);
	const auto path = Hk::Client::GetCharFilePath(Hk::Client::GetAccountByCharName(L"[XY]Cleo").value(), L"[XY]Cleo");
	auto text = CharacterFile::Read(path).ToText();
	std::ofstream(path, std::ios::binary) << FlcEncode(text);
	anna.ComeBack();
	CHARACTER_ID file {};
	strcpy_s(file.szCharFilename, std::filesystem::path(path).filename().string().c_str());
	GetServer().DestroyCharacter(file, anna.client);
	CHECK(getTime(L"Anna2").empty());
}

TEST_CASE("Rename: other plugins can rename characters by the same rules")
{
	const auto find = [] {
		return static_cast<RenameCommunicator*>(PluginCommunicator::ImportPluginCommunicator(RenameCommunicator::pluginName));
	};
	CHECK_FALSE(find());

	const LoadedPlugin plugin("rename", R"({"renameCost": 1000, "tagCost": 0})");
	const auto* rename = find();
	REQUIRE(rename);
	CHECK(rename->GetCost() == 1000);

	const Player bob(L"Bob");
	bob.Say(L"/tag create [LN] secret The Navy");
	bob.Say(L"/tag password [LN] secret member");
	const Player anna(L"Anna");
	RunAsAdmin(L"setcash Anna 1500");
	CHECK(rename->GetProblem(L"Anna", L"Cleo", {}).empty());
	CHECK(rename->Rename(L"Anna", L"Cleo", {}) == L"This character is still in the game.");
	anna.Leave();

	CHECK(rename->Rename(L"Nobody", L"Cleo", {}) == L"There is no character with this name.");
	CHECK(rename->Rename(L"Anna", L"Bob", {}) == L"There already is a character with this name.");
	CHECK(rename->Rename(L"Anna", L"Cl", {}) == L"The name has to have at least 3 characters.");
	CHECK(rename->Rename(L"Anna", L"Cleo the Great", {}) == L"Names can't have spaces.");
	CHECK(rename->Rename(L"Anna", L"[LN]Cleo", {}) == L"The tag [LN] is protected. Type its password after the name.");
	CHECK(RunAsProgram(L"getcash Anna") == Lines {L"cash=1500\nOK\n"});

	CHECK(rename->Rename(L"Anna", L"[LN]Cleo", L"member").empty());
	CHECK_FALSE(Hk::Client::GetAccountByCharName(L"Anna").has_value());
	CHECK(RunAsProgram(L"getcash [LN]Cleo") == Lines {L"cash=500\nOK\n"});
	CHECK(rename->GetProblem(L"[LN]Cleo", L"Anna", {}) == L"This costs 1,000 credits, but you only have 500.");

	RunAsAdmin(L"setcash [LN]Cleo 5000");
	CHECK(rename->GetProblem(L"[LN]Cleo", L"Anna", {}).empty()); // a mistake can be corrected at once
	SkipTime(600);
	CHECK(rename->GetProblem(L"[LN]Cleo", L"Anna", {}) == L"You have renamed this character too recently.");
	SkipTime(86400);
	CHECK(rename->GetProblem(L"[LN]Cleo", L"Anna", {}).empty());
}

TEST_CASE("Rename: the letters of names can be limited")
{
	const LoadedPlugin plugin("rename", R"({"allowedSigns": "-[]", "refuseUnreadableNames": true})");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/rename Anna*") == Lines {L"Names can only have letters without accents, digits and these signs: -[]"});
	CHECK(anna.Say(L"/rename Ann\u00e4") == Lines {L"Names can only have letters without accents, digits and these signs: -[]"});
	CHECK(anna.Say(L"/rename lIlIlI") == Lines {L"Names can't have so many l and I in a row, because nobody can read them."});

	const auto exists = [](const wchar_t* name) {
		return Hk::Client::GetAccountByCharName(name).has_value();
	};
	anna.CreateCharacter(L"Anna*");
	anna.CreateCharacter(L"lIlIlI");
	anna.CreateCharacter(L"[XY]-Bill");
	CHECK_FALSE(exists(L"Anna*"));
	CHECK_FALSE(exists(L"lIlIlI"));
	CHECK(exists(L"[XY]-Bill"));

	anna.Select(L"Anna");
	plugin.ChangeSettings(R"({"asciiNamesOnly": true})");
	CHECK(anna.Say(L"/rename Ann\u00e4") == Lines {L"Names can only have letters without accents, digits and the usual signs."});
}
