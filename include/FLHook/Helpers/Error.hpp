#pragma once

// Functions that can fail return a cpp::result, which has either their result or one of these errors

#include <FLHook/Export.hpp>

#include <result.hpp>

#include <string>

/** @brief Why a function did not work. ErrGetText has the texts for them. */
enum class Error
{
	NicknameNotFound,
	PlayerNotInSpace,
	PlayerNotLoggedIn,
	PlayerNotDocked,
	CharacterNotSelected,
	CharacterDoesNotExist,
	CannotGetAccount,
	MpNewCharacterFileNotFoundOrInvalid,
	NoTargetSelected,
	TargetIsNotPlayer,
	TooManyCredits,
	PlayerIsTrading,
	CouldNotDecodeCharFile,
	CouldNotEncodeCharFile,
	NoAdmin,
	WrongXmlSyntax,
	InvalidClientId,
	InvalidGood,
	InvalidShip,
	InvalidBase,
	InvalidBaseName,
	InvalidIdString,
	InvalidSystem,
	InvalidRepGroup,
	InvalidGroupId,
	AlreadyExists,
	CharacterNameTooLong,
	CharacterNameTooShort,
	AmbiguousShortcut,
	NoMatchingPlayer,
	InvalidShortcutString,
	PluginCannotBeUnloaded,
	PluginNotFound,
	InvalidIdType,
	InvalidSpaceObjId,
	DockingDenied,
	NoCopyOfCharacter,
	AccountIsFull,
	SameAccount,
	NotEnoughRoom,
	ChangedMeanwhile,
	UnknownError = 1000,
};

namespace Hk::Err
{
	/**
	 * @brief Describes an error. Both admins and players read these texts, and they can be about themselves or about somebody else.
	 * @param error The error.
	 * @return The text.
	 */
	DLL std::wstring ErrGetText(Error error);
} // namespace Hk::Err
