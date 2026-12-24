#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

#include <string>
#include <vector>

namespace Hk::Math
{
	/**
	 * Computes the difference between two points in 3d space,
	 * @param v1 3d vector 1
	 * @param v2 3d vector 2
	 * @returns a scalar of the distance between point v2 and v1
	 */
	DLL float Distance3D(Vector v1, Vector v2);

	/**
	 * See Distance3D for more information
	 * @see Distance3D
	 */
	DLL cpp::result<float, Error> Distance3DByShip(uint ship1, uint ship2);

	/**
	 * Converts a 3x3 rotation matrix into an equivalent quaternion.
	 */
	DLL Quaternion MatrixToQuaternion(const Matrix& m);
	//! The sector of the navigation map, e.g. "D-4"
	DLL std::wstring VectorToSectorCoord(uint systemId, Vector vPos);
	DLL float Degrees(float rad);
	DLL Vector MatrixToEuler(const Matrix& mat);
	DLL uint RgbToBgr(uint color);
	DLL std::wstring UintToHexString(uint number, uint width, bool addPrefix = false);
	//! A random whole number from min to max, both included
	DLL int RandomInt(int min, int max);
	//! A random number from min to max
	DLL float RandomFloat(float min, float max);
	//! A random place up to about 2 km away, so that several objects can be created at once
	DLL Vector RandomPlaceNear(const Vector& position);
	//! A random position in the list. A position with twice the weight is chosen twice as often.
	DLL size_t RandomIndex(const std::vector<int>& weights);
} // namespace Hk::Math
