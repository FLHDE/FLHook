#pragma once
#include "Definitions.hpp"

/** @brief Reads the lines of mission files. */
namespace Plugins::Missions
{
	// Names with a weight for each. One of them is chosen.
	using Choice = std::vector<std::pair<uint, float>>;

	/** @brief Something like "position = 1, 2, 3" in a mission file. */
	struct Line final
	{
		int number = 0;
		std::string key;  // in lower case
		std::string text; // everything after the =
		std::vector<std::string> values;
	};

	/** @brief The parts of a mission that others use by their names. */
	enum class Part
	{
		Trigger,
		Solar,
		Npc,
		Formation,
		Orders,
		Dialog
	};

	/** @brief What is written down while a mission file is read. */
	struct Notes final
	{
		/** @brief A name that something in the mission has to have. */
		struct Reference final
		{
			int line = 0;
			Part part = Part::Trigger;
			std::string name;
		};

		std::vector<std::string> mistakes;
		std::vector<Reference> references; // that are checked at the end of the mission

		/**
		 * @brief Writes down a mistake.
		 * @param line The number of the line.
		 * @param text What is wrong.
		 */
		void AddMistake(int line, const std::string& text) { mistakes.push_back(std::format("line {}: {}", line, text)); }
	};

	/**
	 * @brief Reads the values of a line, one after the other. A mistake is written down for the admins, and the value is the default then.
	 */
	class Values final
	{
		const Line& line_;
		Notes& notes_;
		size_t next_ = 0;

		/**
		 * @brief Reads one of several words.
		 * @param words The words in lower case.
		 * @return The position of the word, or nothing if there is no value.
		 */
		std::optional<size_t> ReadWord(const std::vector<std::string_view>& words);

	  public:
		/**
		 * @brief Begins to read a line.
		 * @param line The line.
		 * @param notes Receives the mistakes.
		 */
		Values(const Line& line, Notes& notes) : line_(line), notes_(notes) {}

		/**
		 * @brief Writes down a mistake in this line.
		 * @param text What is wrong.
		 */
		void AddMistake(const std::string& text) const { notes_.AddMistake(line_.number, text); }

		/**
		 * @brief Checks something that has to exist in the game.
		 * @param exists Whether it does.
		 * @param what What it is.
		 * @param name Its nickname.
		 * @return The same as exists.
		 */
		bool Check(bool exists, const char* what, const std::string& name) const;

		/**
		 * @brief Checks whether there is another value.
		 * @return True if that is the case.
		 */
		bool HasMore() const;

		/**
		 * @brief Checks whether the next value is a number.
		 * @return True if that is the case.
		 */
		bool IsNumberNext() const;

		/**
		 * @brief Reads a text.
		 * @return The text. It is empty if there is none.
		 */
		std::string ReadText();

		/**
		 * @brief Reads everything that is left as one text, with its commas.
		 * @return The text.
		 */
		std::string ReadRest();

		/**
		 * @brief Reads a name that has to be there.
		 * @param what What it is the name of, for the message if it is missing.
		 * @return Its ID.
		 */
		uint ReadName(const char* what);

		/**
		 * @brief Reads the name of a part of the mission. It is a mistake if there is no such part.
		 * @param part What it is the name of.
		 * @return Its ID.
		 */
		uint ReadPart(Part part);

		/**
		 * @brief Reads the name of a list of orders.
		 * @return Its ID, or 0 if there is none or if it is "no_ol".
		 */
		uint ReadOrders();

		/**
		 * @brief Reads a name that can be left out.
		 * @return Its ID, or 0.
		 */
		uint ReadOptionalName();

		/**
		 * @brief Reads all names that are left.
		 * @return Their IDs.
		 */
		std::vector<uint> ReadNames();

		/**
		 * @brief Reads a number.
		 * @param standard What it is if there is none.
		 * @return The number.
		 */
		float ReadNumber(float standard = 0);

		/**
		 * @brief Reads a whole number.
		 * @param standard What it is if there is none.
		 * @return The number.
		 */
		int ReadInteger(int standard = 0);

		/**
		 * @brief Reads True or False.
		 * @param standard What it is if there is neither.
		 * @return The value.
		 */
		bool ReadFlag(bool standard = false);

		/**
		 * @brief Reads three numbers.
		 * @return The vector.
		 */
		Vector ReadVector();

		/**
		 * @brief Reads three numbers that can be left out.
		 * @return The vector, or nothing if there is no number.
		 */
		std::optional<Vector> ReadOptionalVector();

		/**
		 * @brief Reads the nickname of a system.
		 * @param isRequired Whether it is a mistake if there is none.
		 * @return The system, or 0 if there is none.
		 */
		uint ReadSystem(bool isRequired = false);

		/**
		 * @brief Reads the look of somebody: the head, the body and what they wear.
		 * @return The look.
		 */
		Costume ReadCostume();

		/**
		 * @brief Reads names of triggers, each with a weight or a probability.
		 * @param areInOtherMission Whether they belong to another mission.
		 * @return The names.
		 */
		Choice ReadTriggers(bool areInOtherMission = false);

		/**
		 * @brief Reads one of several words.
		 * @param words The words in lower case, with what they stand for.
		 * @param standard What it is if there is none.
		 * @return What the word stands for.
		 */
		template<typename T>
		T ReadOneOf(const std::vector<std::pair<std::string_view, T>>& words, const T& standard)
		{
			std::vector<std::string_view> names;
			names.reserve(words.size());
			for (const auto& [name, value] : words)
				names.push_back(name);
			const auto word = ReadWord(names);
			return word ? words[*word].second : standard;
		}
	};

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// What can be in a line
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Reads a condition.
	 * @param name Its name in lower case, without the "cnd_".
	 * @param values Its values.
	 * @return The condition. It is empty if there is a mistake.
	 */
	Condition ReadCondition(const std::string& name, Values& values);

	/**
	 * @brief Reads an action.
	 * @param name Its name in lower case, without the "act_".
	 * @param values Its values.
	 * @return The action. It is empty if there is a mistake.
	 */
	Action ReadAction(const std::string& name, Values& values);

	/**
	 * @brief Reads an order for NPCs.
	 * @param name Its name in lower case.
	 * @param values Its values.
	 * @return The order. It is empty if there is a mistake.
	 */
	Order ReadOrder(const std::string& name, Values& values);

	/**
	 * @brief Reads a message on the radio from somebody in space.
	 * @param values The values.
	 * @return The message.
	 */
	Comm ReadComm(Values& values);

	/**
	 * @brief Reads a message on the radio from somebody who is not in space.
	 * @param values The values.
	 * @return The message.
	 */
	Comm ReadEtherComm(Values& values);

	/**
	 * @brief Reads the button of a dialog.
	 * @param values The values.
	 * @return The button.
	 */
	uint ReadButton(Values& values);
} // namespace Plugins::Missions
