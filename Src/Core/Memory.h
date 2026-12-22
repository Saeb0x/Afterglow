#if !defined(AG_MEMORY_H)
#define AG_MEMORY_H

#include "Core/Types.h"

#define AG_KILOBYTES(count) ((count) * 1024ULL)
#define AG_MEGABYTES(count) (AG_KILOBYTES(count) * 1024ULL)
#define AG_GIGABYTES(count) (AG_MEGABYTES(count) * 1024ULL)
#define AG_TERABYTES(count) (AG_GIGABYTES(count) * 1024ULL)

struct MemoryArena
{
	void* BaseAddress;
	uint64 Size;
	uint64 Used;
	uint32 SnapshotCount;
};
typedef MemoryArena PlatformMemory;
typedef MemoryArena GameMemory;

struct MemorySnapshot
{
	MemoryArena* Arena;
	uint64 Used;
};

inline void InitializeMemory(MemoryArena* arena, void* baseAddress, uint64 size)
{
	arena->BaseAddress = baseAddress;
	arena->Size = size;
	arena->Used = 0;
	arena->SnapshotCount = 0;
};

inline void ResetMemory(MemoryArena* arena)
{
	arena->Used = 0;
	arena->SnapshotCount = 0;
}

inline void* PushMemory(MemoryArena* arena, uint64 size, uint64 alignment)
{
	if((alignment == 0) || ((alignment & (alignment - 1)) != 0))
	{
		return (nullptr);
	}

	void* currentAddress = (void*)((uaddress)arena->BaseAddress + arena->Used);
	uint64 alignmentOffset =
		(alignment - ((uaddress)currentAddress & (alignment - 1))) & (alignment - 1);
	uint64 totalSize = alignmentOffset + size;

	if(totalSize > (arena->Size - arena->Used))
	{
		return (nullptr);
	}

	void* result = (void*)((uaddress)currentAddress + alignmentOffset);
	arena->Used += totalSize;

	return (result);
}

inline MemorySnapshot SnapshotMemory(MemoryArena* arena)
{
	MemorySnapshot memorySnapshot;
	memorySnapshot.Arena = arena;
	memorySnapshot.Used = arena->Used;
	++memorySnapshot.Arena->SnapshotCount;

	return (memorySnapshot);
}

inline void EndSnapshotMemory(MemorySnapshot* memorySnapshot)
{
	memorySnapshot->Arena->Used = memorySnapshot->Used;
	--memorySnapshot->Arena->SnapshotCount;
}

#endif