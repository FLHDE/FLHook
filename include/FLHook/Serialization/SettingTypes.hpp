#pragma once

// Things that several plugins have in their settings

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Math.hpp>

#include <refl.hpp>

struct Range
{
	int minimum = 0;
	int maximum = 0;

	//! Returns a random number between these two, or one of them.
	int GetRandom() const { return Hk::Math::RandomInt(minimum, std::max(minimum, maximum)); }
};

REFL_AUTO(type(Range), field(minimum), field(maximum));
REFL_AUTO(type(Vector), field(x), field(y), field(z));
