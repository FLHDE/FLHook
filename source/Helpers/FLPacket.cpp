#include <FLHook.hpp>

/** @brief Creates a packet. */
FLPacket* FLPacket::Create(uint size, byte type, byte kind)
{
	// The size, the kind and the type come before the content. SendTo frees the memory.
	auto* packet = static_cast<FLPacket*>(operator new(offsetof(FLPacket, content) + size));
	packet->Size = size + 2;
	packet->type = type;
	packet->kind = kind;

	return packet;
}

/** @brief Creates a packet that both the server and the client can send. */
FLPacket* FLPacket::Create(uint size, CommonPacket kind)
{
	return Create(size, 1, static_cast<byte>(kind));
}

/** @brief Creates a packet that only the server sends. */
FLPacket* FLPacket::Create(uint size, ServerPacket kind)
{
	return Create(size, 2, static_cast<byte>(kind));
}

/** @brief Creates a packet that only the client sends. */
FLPacket* FLPacket::Create(uint size, ClientPacket kind)
{
	return Create(size, 3, static_cast<byte>(kind));
}

/** @brief Sends the packet to a player, and frees its memory. */
bool FLPacket::SendTo(ClientId client)
{
	CDPClientProxy* directPlayClient = clientProxyArray[client - 1];

	// The size at the start of the object is not sent
	const bool result = directPlayClient->Send(&kind, Size);

	// Create has reserved this memory
	operator delete(this);

	return result;
}
