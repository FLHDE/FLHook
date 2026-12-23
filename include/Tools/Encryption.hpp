#pragma once

// The encryption that the game uses for its files
DLL std::string FlcDecode(std::string& input);
DLL std::string FlcEncode(std::string& input);
DLL bool EncodeDecode(const char* input, const char* output, bool encode);
DLL bool FlcDecodeFile(const char* input, const char* outputFile);
DLL bool FlcEncodeFile(const char* input, const char* outputFile);

// The encryption of the admin socket
DLL void Blowfish_Init(BLOWFISH_CTX* ctx, unsigned char* key, int keyLen);
DLL char Blowfish_Encrypt(BLOWFISH_CTX* ctx, void* ptr, unsigned long dataLen);
DLL char Blowfish_Decrypt(BLOWFISH_CTX* ctx, void* ptr, unsigned long dataLen);
