#pragma once

// The encryption of the admin socket

#include <FLHook/Export.hpp>

/** @brief A key, prepared for encryption. */
struct BLOWFISH_CTX
{
	unsigned long P[16 + 2];
	unsigned long S[4][256];
};

/**
 * @brief Prepares a key, so that it can be used by the other functions.
 * @param ctx Receives the prepared key.
 * @param key The key.
 * @param keyLen The number of bytes in the key.
 */
DLL void Blowfish_Init(BLOWFISH_CTX* ctx, unsigned char* key, int keyLen);

/**
 * @brief Encrypts data, which is replaced by the result.
 * @param ctx The key, prepared by Blowfish_Init.
 * @param ptr The data.
 * @param dataLen The number of bytes, which has to be a multiple of 8.
 * @return 1 if it worked, and 0 if the length is wrong.
 */
DLL char Blowfish_Encrypt(BLOWFISH_CTX* ctx, void* ptr, unsigned long dataLen);

/**
 * @brief Decrypts data, which is replaced by the result.
 * @param ctx The key, prepared by Blowfish_Init.
 * @param ptr The data.
 * @param dataLen The number of bytes, which has to be a multiple of 8.
 * @return 1 if it worked, and 0 if the length is wrong.
 */
DLL char Blowfish_Decrypt(BLOWFISH_CTX* ctx, void* ptr, unsigned long dataLen);
