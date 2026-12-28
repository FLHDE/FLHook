#include "Missions.hpp"

#include <charconv>

namespace Plugins::Missions
{
	/**
	 * @brief Converts a text to a number.
	 * @param text The text.
	 * @return The number, or nothing if it is none.
	 */
	static std::optional<float> ToNumber(const std::string& text)
	{
		float number = 0;
		const char* begin = text.data() + (text.starts_with('+') ? 1 : 0);
		const char* end = text.data() + text.size();
		const auto result = std::from_chars(begin, end, number);
		return result.ec == std::errc() && result.ptr == end ? std::optional(number) : std::nullopt;
	}

	/** @brief Checks something that has to exist in the game. */
	bool Values::Check(bool exists, const char* what, const std::string& name) const
	{
		if (!exists)
			AddMistake(std::format("there is no {} with the name '{}'.", what, name));
		return exists;
	}

	/** @brief Checks whether there is another value. */
	bool Values::HasMore() const
	{
		return next_ < line_.values.size();
	}

	/** @brief Checks whether the next value is a number. */
	bool Values::IsNumberNext() const
	{
		return HasMore() && ToNumber(line_.values[next_]);
	}

	/** @brief Reads a text. */
	std::string Values::ReadText()
	{
		return HasMore() ? line_.values[next_++] : "";
	}

	/** @brief Reads everything that is left as one text, with its commas. */
	std::string Values::ReadRest()
	{
		if (!HasMore())
			return "";
		size_t begin = 0;
		for (size_t value = 0; value < next_; value++)
			begin = line_.text.find(',', begin) + 1;
		next_ = line_.values.size();
		return Trim(line_.text.substr(begin));
	}

	/** @brief Reads a name that has to be there. */
	uint Values::ReadName(const char* what)
	{
		const std::string name = ReadText();
		if (name.empty())
			AddMistake(std::format("{} is missing.", what));
		return name.empty() ? 0 : CreateID(name.c_str());
	}

	/** @brief Reads the name of a part of the mission. */
	uint Values::ReadPart(Part part)
	{
		const std::string name = ReadText();
		notes_.references.push_back({line_.number, part, name});
		return CreateID(name.c_str());
	}

	/** @brief Reads the name of a list of orders. */
	uint Values::ReadOrders()
	{
		const std::string name = ReadText();
		if (name.empty() || ToLower(name) == "no_ol")
			return 0;
		notes_.references.push_back({line_.number, Part::Orders, name});
		return CreateID(name.c_str());
	}

	/** @brief Reads a name that can be left out. */
	uint Values::ReadOptionalName()
	{
		const std::string name = ReadText();
		return name.empty() ? 0 : CreateID(name.c_str());
	}

	/** @brief Reads all names that are left. */
	std::vector<uint> Values::ReadNames()
	{
		std::vector<uint> names;
		while (HasMore())
		{
			if (const uint name = ReadOptionalName())
				names.push_back(name);
		}
		return names;
	}

	/** @brief Reads a number. */
	float Values::ReadNumber(float standard)
	{
		const std::string text = ReadText();
		if (text.empty())
			return standard;
		const auto number = ToNumber(text);
		if (!number)
			AddMistake(std::format("'{}' is not a number.", text));
		return number.value_or(standard);
	}

	/** @brief Reads a whole number. */
	int Values::ReadInteger(int standard)
	{
		// Large numbers would not be exact as a float
		const std::string text = ReadText();
		int number = standard;
		if (const auto result = std::from_chars(text.data(), text.data() + text.size(), number);
		    result.ptr != text.data() + text.size() || result.ec != std::errc())
		{
			if (const auto fraction = ToNumber(text); fraction && std::abs(*fraction) < 1e9f)
				return static_cast<int>(*fraction);
			if (!text.empty())
				AddMistake(std::format("'{}' is not a whole number.", text));
			return standard;
		}
		return number;
	}

	/** @brief Reads one of several words. */
	std::optional<size_t> Values::ReadWord(const std::vector<std::string_view>& words)
	{
		const std::string word = ToLower(ReadText());
		if (word.empty())
			return std::nullopt;
		const auto found = std::ranges::find(words, word);
		if (found != words.end())
			return found - words.begin();

		std::string all;
		for (const auto& possible : words)
			all += (all.empty() ? "" : ", ") + std::string(possible);
		AddMistake(std::format("'{}' is not one of these: {}.", word, all));
		return std::nullopt;
	}

	/** @brief Reads True or False. */
	bool Values::ReadFlag(bool standard)
	{
		return ReadOneOf<bool>({{"true", true}, {"false", false}, {"yes", true}, {"no", false}, {"1", true}, {"0", false}}, standard);
	}

	/** @brief Reads three numbers. */
	Vector Values::ReadVector()
	{
		const float x = ReadNumber();
		const float y = ReadNumber();
		const float z = ReadNumber();
		return {x, y, z};
	}

	/** @brief Reads three numbers that can be left out. */
	std::optional<Vector> Values::ReadOptionalVector()
	{
		return HasMore() ? std::optional(ReadVector()) : std::nullopt;
	}

	/** @brief Reads the nickname of a system. */
	uint Values::ReadSystem(bool isRequired)
	{
		const std::string name = ReadText();
		if (name.empty())
		{
			if (isRequired)
				AddMistake("the system is missing.");
			return 0;
		}
		const uint system = CreateID(name.c_str());
		return Check(Universe::get_system(system), "system", name) ? system : 0;
	}

	/** @brief Reads the look of somebody: the head, the body and what they wear. */
	Costume Values::ReadCostume()
	{
		Costume costume {};
		costume.head = ReadOptionalName();
		costume.body = ReadOptionalName();
		for (const uint accessory : ReadNames())
		{
			if (costume.accessories < static_cast<int>(std::size(costume.accessory)))
				costume.accessory[costume.accessories++] = accessory;
		}
		return costume;
	}

	/** @brief Reads names of triggers, each with a weight or a probability. */
	Choice Values::ReadTriggers(bool areInOtherMission)
	{
		Choice triggers;
		while (HasMore())
		{
			const uint name = areInOtherMission ? ReadName("the name of the trigger") : ReadPart(Part::Trigger);
			triggers.emplace_back(name, ReadNumber(1));
		}
		if (triggers.empty())
			AddMistake("the name of the trigger is missing.");
		return triggers;
	}
} // namespace Plugins::Missions
