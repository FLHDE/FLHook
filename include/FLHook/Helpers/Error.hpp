#pragma once

// Functions that can fail return a cpp::result, which has either their result or one of these errors

#include <FLHook/Export.hpp>

#include <result.hpp>

#include <string>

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
	PluginCannotBeLoaded,
	PluginNotFound,
	InvalidIdType,
	InvalidSpaceObjId,
	DockingDenied,
	UnknownError = 1000,
};

namespace Hk::Err
{
	DLL std::wstring ErrGetText(Error Err);
} // namespace Hk::Err
