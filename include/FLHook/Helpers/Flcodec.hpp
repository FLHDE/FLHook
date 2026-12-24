#pragma once

// The encryption that the game uses for its files

#include <FLHook/Export.hpp>

#include <string>

/**
 * @brief Decrypts the content of a file of a character.
 * @param input The content of the file.
 * @return The result, or an empty text if it was not encrypted.
 */
DLL std::string FlcDecode(std::string& input);

/**
 * @brief Encrypts the content of a file of a character.
 * @param input The content of the file.
 * @return The result.
 */
DLL std::string FlcEncode(std::string& input);

/**
 * @brief Encrypts or decrypts the file of a character.
 * @param input The path of the file.
 * @param output Where the result is written to.
 * @param encode Whether it is encrypted, instead of decrypted.
 * @return True if the result was written.
 */
DLL bool EncodeDecode(const char* input, const char* output, bool encode);

/**
 * @brief Decrypts the file of a character.
 * @param input The path of the file.
 * @param outputFile Where the result is written to. This can be the same file.
 * @return True if the result was written.
 */
DLL bool FlcDecodeFile(const char* input, const char* outputFile);

/**
 * @brief Encrypts the file of a character.
 * @param input The path of the file.
 * @param outputFile Where the result is written to. This can be the same file.
 * @return True if the result was written.
 */
DLL bool FlcEncodeFile(const char* input, const char* outputFile);
