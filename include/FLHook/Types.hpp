#pragma once

using uint = unsigned int;
using uchar = unsigned char;
using ushort = unsigned short;
using ulong = unsigned long;
using int64 = long long;
using uint64 = unsigned long long;
using mstime = uint64;

// Common types that can be used to explain what is being used

using ClientId = const uint;
using SystemId = const uint;
using ShipId = const uint;
using EquipId = const uint;
using BaseId = const uint;
using RepId = const ushort;
using GoodId = const uint;
using ArchId = const uint;

constexpr int TIME_UPDATE = 50;
constexpr int MAX_CLIENT_ID = 249;
