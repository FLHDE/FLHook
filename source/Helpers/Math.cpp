#include "Global.hpp"
#include <random>

namespace Hk::Math
{
	/** @brief Measures how far two points are away from each other. */
	float Distance3D(Vector v1, Vector v2)
	{
		const float differenceX = v1.x - v2.x;
		const float differenceY = v1.y - v2.y;
		const float differenceZ = v1.z - v2.z;
		return sqrt(differenceX * differenceX + differenceY * differenceY + differenceZ * differenceZ);
	}

	/** @brief Measures how far two ships are away from each other. */
	cpp::result<float, Error> Distance3DByShip(uint ship1, uint ship2)
	{
		Vector v1 {};
		Matrix orientation1 {};
		pub::SpaceObj::GetLocation(ship1, v1, orientation1);

		if (v1.x == 0.f && v1.y == 0.f && v1.z == 0.f)
			return cpp::fail(Error::InvalidShip);

		Vector v2 {};
		Matrix orientation2 {};
		pub::SpaceObj::GetLocation(ship2, v2, orientation2);

		if (v2.x == 0.f && v2.y == 0.f && v2.z == 0.f)
			return cpp::fail(Error::InvalidShip);

		return Distance3D(v1, v2);
	}

	/** @brief Converts a rotation. */
	Quaternion MatrixToQuaternion(const Matrix& m)
	{
		Quaternion quaternion {};
		quaternion.w = sqrt(std::max(0.0f, 1.0f + m.data[0][0] + m.data[1][1] + m.data[2][2])) / 2;
		quaternion.x = sqrt(std::max(0.0f, 1.0f + m.data[0][0] - m.data[1][1] - m.data[2][2])) / 2;
		quaternion.y = sqrt(std::max(0.0f, 1.0f - m.data[0][0] + m.data[1][1] - m.data[2][2])) / 2;
		quaternion.z = sqrt(std::max(0.0f, 1.0f - m.data[0][0] - m.data[1][1] + m.data[2][2])) / 2;
		quaternion.x = std::copysign(quaternion.x, m.data[2][1] - m.data[1][2]);
		quaternion.y = std::copysign(quaternion.y, m.data[0][2] - m.data[2][0]);
		quaternion.z = std::copysign(quaternion.z, m.data[1][0] - m.data[0][1]);
		return quaternion;
	}

	/** @brief Finds the sector of the navigation map. */
	std::wstring VectorToSectorCoord(uint systemId, Vector position)
	{
		float scale = 1.0;
		if (const Universe::ISystem* system = Universe::get_system(systemId))
			scale = system->NavMapScale;

		const float gridSize = 34000.0f / scale;
		const auto getSector = [gridSize](float coordinate) {
			return std::clamp(static_cast<int>((coordinate + gridSize * 5) / gridSize) - 1, 0, 7);
		};
		const auto column = static_cast<wchar_t>(L'A' + getSector(position.x));
		return std::format(L"{}-{}", column, getSector(position.z) + 1);
	}

	constexpr float PI = std::numbers::pi_v<float>;

	/** @brief Converts radians to degrees, rounded to two decimal places. */
	float Degrees(float radians)
	{
		radians *= 180 / PI;

		// 180 instead of -180, and 0 instead of -0
		if (radians < 0)
		{
			if (radians > -0.005f)
				radians = 0;
			else if (radians <= -179.995f)
				radians = 180;
		}

		// %g leaves out decimals that are 0, so this is rounded to two of them
		if (const float frac = modff(radians * 100, &radians); frac >= 0.5f)
			++radians;
		else if (frac <= -0.5f)
			--radians;

		return radians / 100;
	}

	/** @brief Converts a rotation the same way as the game does for its files. */
	Vector MatrixToEuler(const Matrix& matrix)
	{
		const Vector x = {matrix.data[0][0], matrix.data[1][0], matrix.data[2][0]};
		const Vector y = {matrix.data[0][1], matrix.data[1][1], matrix.data[2][1]};
		const Vector z = {matrix.data[0][2], matrix.data[1][2], matrix.data[2][2]};

		Vector angles {};
		if (const auto h = static_cast<float>(_hypot(x.x, x.y)); h > 1 / 524288.0f)
		{
			angles.x = Degrees(atan2f(y.z, z.z));
			angles.y = Degrees(atan2f(-x.z, h));
			angles.z = Degrees(atan2f(x.y, x.x));
		}
		else
		{
			angles.x = Degrees(atan2f(-z.y, y.y));
			angles.y = Degrees(atan2f(-x.z, h));
			angles.z = 0;
		}
		return angles;
	}

	/** @brief Swaps red and blue, because the game stores some colors the other way around. */
	uint RgbToBgr(uint color)
	{
		return (color & 0xFF000000) | ((color & 0xFF0000) >> 16) | (color & 0x00FF00) | ((color & 0x0000FF) << 16);
	};

	/** @brief Writes a number in the hexadecimal system. */
	std::wstring UintToHexString(uint number, uint width, bool addPrefix)
	{
		return std::format(L"{}{:0{}x}", addPrefix ? L"0x" : L"", number, width);
	}

	/**
	 * @brief The source of random numbers for everything in FLHook.
	 * @return The generator.
	 */
	static std::mt19937& RandomEngine()
	{
		static std::mt19937 engine(std::random_device {}());
		return engine;
	}

	/** @brief Chooses a random whole number. */
	int RandomInt(int min, int max)
	{
		return max > min ? std::uniform_int_distribution(min, max)(RandomEngine()) : min;
	}

	/** @brief Chooses a random number. */
	float RandomFloat(float min, float max)
	{
		return max > min ? std::uniform_real_distribution(min, max)(RandomEngine()) : min;
	}

	/** @brief Chooses a random place up to about 2 km away, so that several objects can be created at once. */
	Vector RandomPlaceNear(const Vector& position)
	{
		return {position.x + RandomFloat(0, 1000), position.y + RandomFloat(0, 1000), position.z + RandomFloat(0, 2000)};
	}

	/** @brief Chooses a random position in a list. */
	size_t RandomIndex(const std::vector<int>& weights)
	{
		return std::discrete_distribution<size_t>(weights.begin(), weights.end())(RandomEngine());
	}
} // namespace Hk::Math
