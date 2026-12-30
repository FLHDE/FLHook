#include "Global.hpp"

namespace Hk::Err
{
	/** @brief Describes an error. */
	std::wstring ErrGetText(Error error)
	{
		switch (error)
		{
			case Error::NicknameNotFound:
				return L"There is nothing with this nickname.";
			case Error::PlayerNotInSpace:
				return L"The player is not in space.";
			case Error::PlayerNotLoggedIn:
				return L"The player is not online.";
			case Error::PlayerNotDocked:
				return L"The player is not docked.";
			case Error::CharacterNotSelected:
				return L"The player has not selected a character.";
			case Error::CharacterDoesNotExist:
				return L"There is no character with this name.";
			case Error::CannotGetAccount:
				return L"There is no such account.";
			case Error::MpNewCharacterFileNotFoundOrInvalid:
				return L"The file mpnewcharacter.fl is missing or damaged.";
			case Error::NoTargetSelected:
				return L"Nothing is targeted.";
			case Error::TargetIsNotPlayer:
				return L"The target is not a player.";
			case Error::TooManyCredits:
				return L"That is more than a character can have.";
			case Error::PlayerIsTrading:
				return L"This is not possible while one of you is trading.";
			case Error::CouldNotDecodeCharFile:
				return L"The file of the character could not be read.";
			case Error::CouldNotEncodeCharFile:
				return L"The file of the character could not be written.";
			case Error::NoAdmin:
				return L"The player is not an admin.";
			case Error::WrongXmlSyntax:
				return L"This is not the XML of a message.";
			case Error::InvalidClientId:
				return L"There is no player with this ID.";
			case Error::InvalidGood:
				return L"There is no such item.";
			case Error::InvalidShip:
				return L"There is no such ship.";
			case Error::InvalidBase:
			case Error::InvalidBaseName:
				return L"There is no such base.";
			case Error::InvalidIdString:
				return L"This is not an ID.";
			case Error::InvalidSystem:
				return L"There is no such system.";
			case Error::InvalidRepGroup:
				return L"There is no such faction.";
			case Error::InvalidGroupId:
				return L"There is no such group.";
			case Error::AlreadyExists:
				return L"There already is a character with this name.";
			case Error::CharacterNameTooLong:
				return L"The name is too long. It can have up to 23 characters.";
			case Error::CharacterNameTooShort:
				return L"The name is too short.";
			case Error::AmbiguousShortcut:
				return L"Several players fit this.";
			case Error::NoMatchingPlayer:
				return L"No player fits this.";
			case Error::InvalidShortcutString:
				return L"This is not a part of a name.";
			case Error::PluginCannotBeUnloaded:
				return L"This plugin can't be unloaded while the server is running.";
			case Error::PluginNotFound:
				return L"There is no such plugin.";
			case Error::InvalidIdType:
				return L"This is not a ship or a solar.";
			case Error::InvalidSpaceObjId:
				return L"This is no longer there.";
			case Error::DockingDenied:
				return L"Docking is not allowed.";
			case Error::NoCopyOfCharacter:
				return L"There is nothing to undo, because no admin has changed this character yet.";
			case Error::AccountIsFull:
				return L"There is not enough room on the account. It can have up to five characters.";
			case Error::SameAccount:
				return L"Both characters are on the same account.";
			case Error::NotEnoughRoom:
				return L"There is not enough room in the cargo hold.";
			case Error::ChangedMeanwhile:
				return L"The player has changed something in the ship meanwhile, so nothing was saved. Open the character again.";
			case Error::UnknownError:
				break;
		}
		return L"Something went wrong.";
	}
} // namespace Hk::Err
