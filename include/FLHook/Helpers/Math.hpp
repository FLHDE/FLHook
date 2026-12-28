#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

#include <string>
#include <vector>

namespace Hk::Math
{
	/**
	 * @brief Measures how far two points are away from each other.
	 * @param v1 The first point.
	 * @param v2 The second point.
	 * @return The distance in meters.
	 */
	DLL float Distance3D(Vector v1, Vector v2);

	/**
	 * @brief Measures how far two ships are away from each other.
	 * @param ship1 The first ship.
	 * @param ship2 The second ship.
	 * @return The distance in meters, or an error.
	 */
	DLL cpp::result<float, Error> Distance3DByShip(uint ship1, uint ship2);

	/**
	 * @brief Converts a rotation.
	 * @param m The rotation as a matrix.
	 * @return The rotation as a quaternion.
	 */
	DLL Quaternion MatrixToQuaternion(const Matrix& m);

	/**
	 * @brief Finds the sector of the navigation map.
	 * @param systemId The system.
	 * @param position The position.
	 * @return The sector, e.g. "D-4".
	 */
	DLL std::wstring VectorToSectorCoord(uint systemId, Vector position);

	/**
	 * @brief Converts radians to degrees, rounded to two decimal places.
	 * @param radians The angle in radians.
	 * @return The angle in degrees.
	 */
	DLL float Degrees(float radians);

	/**
	 * @brief Converts a rotation the same way as the game does for its files.
	 * @param matrix The rotation as a matrix.
	 * @return Pitch, yaw and roll in degrees.
	 */
	DLL Vector MatrixToEuler(const Matrix& matrix);

	/**
	 * @brief Swaps red and blue, because the game stores some colors the other way around.
	 * @param color The color.
	 * @return The other color.
	 */
	DLL uint RgbToBgr(uint color);

	/**
	 * @brief Writes a number in the hexadecimal system.
	 * @param number The number.
	 * @param width How many digits there are at least.
	 * @param addPrefix Whether it starts with "0x".
	 * @return The text.
	 */
	DLL std::wstring UintToHexString(uint number, uint width, bool addPrefix = false);

	/**
	 * @brief Chooses a random whole number.
	 * @param min The lowest possible number.
	 * @param max The highest possible number.
	 * @return The number.
	 */
	DLL int RandomInt(int min, int max);

	/**
	 * @brief Chooses a random number.
	 * @param min The lowest possible number.
	 * @param max The highest possible number.
	 * @return The number.
	 */
	DLL float RandomFloat(float min, float max);

	/**
	 * @brief Chooses a random place up to about 2 km away, so that several objects can be created at once.
	 * @param position The position.
	 * @return The place.
	 */
	DLL Vector RandomPlaceNear(const Vector& position);

	/**
	 * @brief Chooses a random position in a list. One with twice the weight is chosen twice as often.
	 * @param weights The weights of all positions.
	 * @return The position, starting with 0.
	 */
	DLL size_t RandomIndex(const std::vector<int>& weights);
} // namespace Hk::Math
