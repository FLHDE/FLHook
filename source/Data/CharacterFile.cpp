#include "Global.hpp"

constexpr auto LINE_END = "\r\n";
constexpr auto PLAYER = "player"; // the section with everything that can be changed

/**
 * @brief Finds the value in a line.
 * @param line The line, which has a "=".
 * @return What is after it.
 */
static std::string GetValue(const std::string& line)
{
	return Trim(line.substr(line.find('=') + 1));
}

/** @brief Takes a text apart. */
CharacterFile::CharacterFile(const std::string& text)
{
	std::istringstream stream(text);
	std::string section;
	for (std::string line; std::getline(stream, line);)
	{
		if (line.ends_with('\r'))
			line.pop_back();

		if (const auto trimmed = Trim(line); trimmed.starts_with('['))
			section = ToLower(trimmed.substr(1, trimmed.find(']') - 1));
		const auto equals = line.find('=');
		lines_.push_back({section, equals == std::string::npos ? "" : ToLower(Trim(line.substr(0, equals))), line});
	}
}

/** @brief Reads a file, also if it is encrypted. */
CharacterFile CharacterFile::Read(const std::filesystem::path& path)
{
	// The server has to be able to replace the file meanwhile
	HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return CharacterFile("");
	std::string text(GetFileSize(file, nullptr), '\0');
	DWORD size = 0;
	text.resize(ReadFile(file, text.data(), text.size(), &size, nullptr) ? size : 0);
	CloseHandle(file);
	return CharacterFile(text.starts_with("FLS1") ? FlcDecode(text) : text);
}

/** @brief Replaces a file, and encrypts it unless the server is set up not to. */
bool CharacterFile::Write(const std::filesystem::path& path) const
{
	if (!IsValid())
		return false;

	auto text = ToText();
	if (!FLHookConfig::GetConst()->general.disableCharfileEncryption)
		text = FlcEncode(text);

	auto newFile = path;
	newFile += ".new";
	std::ofstream file(newFile, std::ios::binary);
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file.close();
	if (file && MoveFileExW(newFile.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
		return true;

	DeleteFileW(newFile.c_str());
	return false;
}

/** @brief Checks whether this can be a character. */
bool CharacterFile::IsValid() const
{
	return std::ranges::find(lines_, PLAYER, &Line::section) != lines_.end();
}

/** @brief Puts the text together again. */
std::string CharacterFile::ToText() const
{
	std::string text;
	for (const auto& line : lines_)
		text += line.text + LINE_END;
	return text;
}

/** @brief Finds a value. */
std::string CharacterFile::Get(const std::string& key, const std::string& section) const
{
	const auto line = std::ranges::find_if(lines_, [&](const Line& other) { return other.key == key && other.section == section; });
	return line == lines_.end() ? "" : GetValue(line->text);
}

/** @brief Finds all values with a name. */
std::vector<std::string> CharacterFile::GetAll(const std::string& key, const std::string& section) const
{
	std::vector<std::string> values;
	for (const auto& line : lines_)
	{
		if (line.key == key && line.section == section)
			values.push_back(GetValue(line.text));
	}
	return values;
}

/** @brief Finds all values of a section. */
std::map<std::string, std::string> CharacterFile::GetSection(const std::string& section) const
{
	std::map<std::string, std::string> values;
	for (const auto& line : lines_)
	{
		if (line.section == section && !line.key.empty())
			values[Trim(line.text.substr(0, line.text.find('=')))] = GetValue(line.text);
	}
	return values;
}

/** @brief Replaces all values with a name in the section [Player]. */
void CharacterFile::Set(const std::string& key, const std::vector<std::string>& values)
{
	const auto isOld = [&key](const Line& line) {
		return line.key == key && line.section == PLAYER;
	};
	auto place = std::ranges::find_if(lines_, isOld);
	if (place == lines_.end()) // after the last line of the section
		place = std::ranges::find(lines_ | std::views::reverse, PLAYER, &Line::section).base();
	const auto position = place - lines_.begin();
	std::erase_if(lines_, isOld);

	std::vector<Line> lines;
	lines.reserve(values.size());
	for (const auto& value : values)
		lines.push_back({PLAYER, key, std::format("{} = {}", key, value)}); // Without the spaces, Ioncross Server Operator can't read the file
	lines_.insert(lines_.begin() + position, lines.begin(), lines.end());
}

/** @brief Finds the name of the character. */
std::wstring CharacterFile::GetName() const
{
	return DecodeText(Get("name"));
}

/** @brief Changes the name of the character. */
void CharacterFile::SetName(const std::wstring& name)
{
	Set("name", {EncodeText(name)});
}
