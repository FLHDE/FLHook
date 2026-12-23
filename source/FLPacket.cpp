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

// Common packets are being sent from server to client and from client to server.
FLPACKET* FLPACKET::Create(uint size, CommonPacket kind)
{
	return Create(size, 1, static_cast<byte>(kind));
}

// Server packets are being sent only from server to client.
FLPACKET* FLPACKET::Create(uint size, ServerPacket kind)
{
	return Create(size, 2, static_cast<byte>(kind));
}

// Client packets are being sent only from client to server. Can't imagine why you ever need to create such a packet at side of server.
FLPACKET* FLPACKET::Create(uint size, ClientPacket kind)
{
	return Create(size, 3, static_cast<byte>(kind));
}

// Returns true if sent succesfully, false if not. Frees memory allocated for packet.
bool FLPACKET::SendTo(ClientId client)
{
	CDPClientProxy* cdpClient = clientProxyArray[client - 1];

	// We don't include first 4 bytes directly in packet, it is info about size. Type and kind are already included.
	const bool result = cdpClient->Send(&kind, Size);

	// No mistakes, free allocated memory.
	operator delete(this);

	return result;
}
