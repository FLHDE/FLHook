#pragma once

// The encryption of the admin socket

#include <FLHook/Export.hpp>

struct BLOWFISH_CTX
{
	unsigned long P[16 + 2];
	unsigned long S[4][256];
};

DLL void Blowfish_Init(BLOWFISH_CTX* ctx, unsigned char* key, int keyLen);
DLL char Blowfish_Encrypt(BLOWFISH_CTX* ctx, void* ptr, unsigned long dataLen);
DLL char Blowfish_Decrypt(BLOWFISH_CTX* ctx, void* ptr, unsigned long dataLen);
