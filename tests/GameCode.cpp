#include "GameCode.hpp"

#include "Global.hpp"

#include <iostream>

/**
 * @brief Reads a DLL from its file, and arranges it like Windows does when it is loaded to an address.
 * @param path The file.
 * @param header The header of the DLL.
 * @param address The address.
 * @return The memory of the DLL.
 */
static std::vector<char> ReadDll(const std::string& path, const IMAGE_NT_HEADERS* header, const char* address)
{
	std::ifstream stream(path, std::ios::binary);
	const std::vector<char> file {std::istreambuf_iterator(stream), {}};

	std::vector<char> dll(header->OptionalHeader.SizeOfImage);
	const auto* section = IMAGE_FIRST_SECTION(header);
	for (WORD i = 0; i < header->FileHeader.NumberOfSections; i++, section++)
		std::copy_n(&file[section->PointerToRawData], std::min(section->SizeOfRawData, section->Misc.VirtualSize), &dll[section->VirtualAddress]);

	// All pointers in the DLL are for its usual address. There is a list of them for each page.
	const DWORD usualAddress =
	    reinterpret_cast<const IMAGE_NT_HEADERS*>(&file[reinterpret_cast<const IMAGE_DOS_HEADER*>(file.data())->e_lfanew])->OptionalHeader.ImageBase;
	const DWORD distance = reinterpret_cast<DWORD>(address) - usualAddress;
	const auto& relocations = header->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
	for (DWORD at = relocations.VirtualAddress; at < relocations.VirtualAddress + relocations.Size;)
	{
		const auto* page = reinterpret_cast<const IMAGE_BASE_RELOCATION*>(&dll[at]);
		const auto* pointers = reinterpret_cast<const WORD*>(page + 1);
		for (size_t i = 0; i < (page->SizeOfBlock - sizeof(*page)) / sizeof(WORD); i++)
		{
			if (pointers[i] >> 12 == IMAGE_REL_BASED_HIGHLOW)
				*reinterpret_cast<DWORD*>(&dll[page->VirtualAddress + (pointers[i] & 0xFFF)]) += distance;
		}
		at += page->SizeOfBlock;
	}
	return dll;
}

/**
 * @brief Compares the code of a DLL in memory with its file.
 * @param name The name of the DLL.
 * @return True if it is the same.
 */
static bool IsUnchanged(const std::string& name)
{
	const auto* memory = reinterpret_cast<const char*>(GetModuleHandleA(name.c_str()));
	const auto* header = reinterpret_cast<const IMAGE_NT_HEADERS*>(memory + reinterpret_cast<const IMAGE_DOS_HEADER*>(memory)->e_lfanew);
	const auto original = ReadDll(name, header, memory);
	// Windows writes the addresses of the imported functions here
	const auto& imports = header->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IAT];

	bool isUnchanged = true;
	const auto* section = IMAGE_FIRST_SECTION(header);
	for (WORD i = 0; i < header->FileHeader.NumberOfSections; i++, section++)
	{
		if (section->Characteristics & (IMAGE_SCN_MEM_WRITE | IMAGE_SCN_MEM_DISCARDABLE))
			continue; // variables, and what is only needed to load the DLL

		for (DWORD at = section->VirtualAddress; at < section->VirtualAddress + section->Misc.VirtualSize; at++)
		{
			if (memory[at] == original[at] || at - imports.VirtualAddress < imports.Size)
				continue;

			std::cout << std::format("{}+0x{:X} is {:02X} instead of {:02X}\n", name, at, static_cast<byte>(memory[at]), static_cast<byte>(original[at]));
			isUnchanged = false;
		}
	}
	return isUnchanged;
}

/** @brief Compares the code of the game in memory with its files, and prints where it is different. */
bool IsGameCodeUnchanged()
{
	bool isUnchanged = true;
	for (const auto* dll : {"Common.dll", "Content.dll", "engbase.dll", "RemoteClient.dll", "Server.dll"})
		isUnchanged &= IsUnchanged(dll);
	return isUnchanged;
}
