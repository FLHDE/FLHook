#include "Data/CharacterFile.hpp"

constexpr auto LINE_END = "\r\n";

/** @brief Takes a text apart. */
CharacterFile::CharacterFile(const std::string& text)
{
	std::istringstream stream(text);
	bool isAfter = false;
	for (std::string line; std::getline(stream, line);)
	{
		if (line.ends_with('\r'))
			line.pop_back();

		isAfter = isAfter || (isValid_ && Trim(line).starts_with('['));
		if (isAfter)
			after_ += line + LINE_END;
		else if (!isValid_)
		{
			before_ += line + LINE_END;
			isValid_ = ToLower(Trim(line)) == "[player]";
		}
		else
		{
			const auto equals = line.find('=');
			lines_.push_back({equals == std::string::npos ? "" : ToLower(Trim(line.substr(0, equals))), line});
		}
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

/** @brief Replaces a file. If this fails, the old one is still there. */
bool CharacterFile::Write(const std::filesystem::path& path, bool encrypt) const
{
	auto text = ToText();
	if (encrypt)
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

/** @brief Puts the text together again. */
std::string CharacterFile::ToText() const
{
	auto text = before_;
	for (const auto& line : lines_)
		text += line.text + LINE_END;
	return text + after_;
}

/** @brief Finds a value. */
std::string CharacterFile::Get(const std::string& key) const
{
	const auto values = GetAll(key);
	return values.empty() ? "" : values.front();
}

/** @brief Finds all values with a name. */
std::vector<std::string> CharacterFile::GetAll(const std::string& key) const
{
	std::vector<std::string> values;
	for (const auto& line : lines_)
	{
		if (line.key == key)
			values.push_back(Trim(line.text.substr(line.text.find('=') + 1)));
	}
	return values;
}

/** @brief Replaces all values with a name. */
void CharacterFile::Set(const std::string& key, const std::vector<std::string>& values)
{
	const auto position = std::ranges::find(lines_, key, &Line::key) - lines_.begin();
	std::erase_if(lines_, [&key](const Line& line) { return line.key == key; });

	std::vector<Line> lines;
	lines.reserve(values.size());
	for (const auto& value : values)
		lines.push_back({key, std::format("{} = {}", key, value)});
	lines_.insert(lines_.begin() + position, lines.begin(), lines.end());
}
