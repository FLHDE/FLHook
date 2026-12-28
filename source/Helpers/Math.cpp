#include "Global.hpp"
#include <random>

namespace Hk::Math
{
	float Distance3D(Vector v1, Vector v2)
	{
		const float differenceX = v1.x - v2.x;
		const float differenceY = v1.y - v2.y;
		const float differenceZ = v1.z - v2.z;
		return sqrt(differenceX * differenceX + differenceY * differenceY + differenceZ * differenceZ);
	}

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

	Quaternion MatrixToQuaternion(const Matrix& m)
	{
		Quaternion quaternion {};
		quaternion.w = sqrt(std::max(0.0f, 1.0f + m.data[0][0] + m.data[1][1] + m.data[2][2])) / 2;
		quaternion.x = sqrt(std::max(0.0f, 1.0f + m.data[0][0] - m.data[1][1] - m.data[2][2])) / 2;
		quaternion.y = sqrt(std::max(0.0f, 1.0f - m.data[0][0] + m.data[1][1] - m.data[2][2])) / 2;
		quaternion.z = sqrt(std::max(0.0f, 1.0f - m.data[0][0] - m.data[1][1] + m.data[2][2])) / 2;
		quaternion.x = (float)_copysign(quaternion.x, m.data[2][1] - m.data[1][2]);
		quaternion.y = (float)_copysign(quaternion.y, m.data[0][2] - m.data[2][0]);
		quaternion.z = (float)_copysign(quaternion.z, m.data[1][0] - m.data[0][1]);
		return quaternion;
	}

	std::wstring VectorToSectorCoord(uint systemId, Vector position)
	{
		float scale = 1.0;
		if (const Universe::ISystem* system = Universe::get_system(systemId))
			scale = system->NavMapScale;

		const float gridSize = 34000.0f / scale;
		int gridRefX = (int)((position.x + (gridSize * 5)) / gridSize) - 1;
		int gridRefZ = (int)((position.z + (gridSize * 5)) / gridSize) - 1;

		gridRefX = std::min(std::max(gridRefX, 0), 7);
		const wchar_t column = static_cast<wchar_t>(L'A' + gridRefX);

		gridRefZ = std::min(std::max(gridRefZ, 0), 7);
		const wchar_t row = static_cast<wchar_t>(L'1' + gridRefZ);

		return std::format(L"{}-{}", column, row);
	}

	constexpr float PI = std::numbers::pi_v<float>;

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

	uint RgbToBgr(uint color)
	{
		return (color & 0xFF000000) | ((color & 0xFF0000) >> 16) | (color & 0x00FF00) | ((color & 0x0000FF) << 16);
	};

	std::wstring UintToHexString(uint number, uint width, bool addPrefix)
	{
		std::wstringstream stream;
		if (addPrefix)
		{
			stream << L"0x";
		}
		stream << std::setfill(L'0') << std::setw(width) << std::hex << number;
		return stream.str();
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

	int RandomInt(int min, int max)
	{
		return max > min ? std::uniform_int_distribution(min, max)(RandomEngine()) : min;
	}

	float RandomFloat(float min, float max)
	{
		return max > min ? std::uniform_real_distribution(min, max)(RandomEngine()) : min;
	}

	Vector RandomPlaceNear(const Vector& position)
	{
		return {position.x + RandomFloat(0, 1000), position.y + RandomFloat(0, 1000), position.z + RandomFloat(0, 2000)};
	}

	size_t RandomIndex(const std::vector<int>& weights)
	{
		return std::discrete_distribution<size_t>(weights.begin(), weights.end())(RandomEngine());
	}
} // namespace Hk::Math
