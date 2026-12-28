#include "Window/ValueEditor.hpp"
#include "Window/SettingValues.hpp"

namespace Window
{
	/** @brief Creates the fields for a setting. */
	ValueEditor::ValueEditor(Panel& panel, const SettingInfo& info, const std::wstring& name) : isGroup_(info.kind == SettingInfo::Kind::Group)
	{
		if (!isGroup_)
		{
			parts_.emplace_back(&info, std::make_unique<Field>(panel, ToField(info, name)), L"");
			return;
		}
		for (const auto& part : info.parts)
			parts_.emplace_back(&part, std::make_unique<Field>(panel, ToField(part, GetName(part))), L"");
	}

	/** @brief Moves the fields. */
	int ValueEditor::Move(int x, int y, int width) const
	{
		constexpr int LONGEST_IN_GROUP = 300;
		constexpr int MESSAGE = 640;

		const int gap = Scale(GAP);
		int left = x;
		int top = y;
		int height = 0;
		for (const auto& part : parts_)
		{
			const bool isMessage =
			    part.info->kind == SettingInfo::Kind::Text && part.info->list == GameList::None && part.info->options.empty() && !part.info->isFile;
			const int alone = isMessage ? MESSAGE : part.field->GetWidth();
			const int wanted = isGroup_ ? std::min(part.field->GetWidth(), LONGEST_IN_GROUP) : alone;
			const int fieldWidth = std::min(Scale(wanted), width);
			if (left > x && left + fieldWidth > x + width)
			{
				left = x;
				top += height + gap;
			}
			height = Scale(part.field->GetHeight());
			part.field->Move(left, top, fieldWidth, isGroup_ ? 0 : width);
			left += fieldWidth + gap;
		}
		return top + height - y;
	}

	/** @brief Shows a value. */
	void ValueEditor::Show(const nlohmann::json& value)
	{
		for (auto& part : parts_)
		{
			part.field->SetValue(ToText(*part.info, isGroup_ ? value.at(part.info->name) : value));
			part.shown = part.field->GetValue();
		}
	}

	/** @brief Takes over what was entered. */
	std::wstring ValueEditor::Take(nlohmann::json& value, bool onlyChanged)
	{
		for (auto& part : parts_)
		{
			const auto text = part.field->GetValue();
			if (onlyChanged && text == part.shown)
				continue;
			auto result = FromText(*part.info, text);
			if (result.has_error())
				return std::format(L"{} {}", part.field->GetInfo().name, result.error());
			(isGroup_ ? value[part.info->name] : value) = std::move(result).value();
			part.shown = text;
		}
		return L"";
	}
} // namespace Window
