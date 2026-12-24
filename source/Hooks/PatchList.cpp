#include <FLHook/Hooks/PatchList.hpp>

void PatchList::Write(void* address, const void* bytes, size_t size)
{
	std::vector<byte> before(size);
	ReadProcMem(address, before.data(), static_cast<int>(size));
	WriteProcMem(address, bytes, static_cast<int>(size));
	undo.emplace_back([address, before] { WriteProcMem(address, before.data(), static_cast<int>(before.size())); });
}

void PatchList::Undo()
{
	for (; !undo.empty(); undo.pop_back())
		undo.back()();
}
