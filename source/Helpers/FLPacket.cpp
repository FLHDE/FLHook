#include <FLHook.hpp>

FLPACKET* FLPACKET::Create(uint size, byte type, byte kind)
{
	// The size, the kind and the type come before the content. SendTo frees the memory.
	auto* packet = static_cast<FLPACKET*>(operator new(offsetof(FLPACKET, content) + size));
	packet->Size = size + 2;
	packet->type = type;
	packet->kind = kind;

	return packet;
}

FLPACKET* FLPACKET::Create(uint size, CommonPacket kind)
{
	return Create(size, 1, static_cast<byte>(kind));
}

FLPACKET* FLPACKET::Create(uint size, ServerPacket kind)
{
	return Create(size, 2, static_cast<byte>(kind));
}

FLPACKET* FLPACKET::Create(uint size, ClientPacket kind)
{
	return Create(size, 3, static_cast<byte>(kind));
}

bool FLPACKET::SendTo(ClientId client)
{
	CDPClientProxy* directPlayClient = clientProxyArray[client - 1];

	// The size at the start of the object is not sent
	const bool result = directPlayClient->Send(&kind, Size);

	// Create has reserved this memory
	operator delete(this);

	return result;
}
