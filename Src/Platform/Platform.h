#if !defined(AG_PLATFORM_H)
#define AG_PLATFORM_H

#include "Core/Types.h"

struct PlatformConfig
{
	const char* ConsoleTitle;
	uint16 ConsoleWidth;
	uint16 ConsoleHeight;
	const char* WindowTitle;
	uint16 WindowHeight;
	uint16 WindowWidth;
};

void PlatformError(const char* format, ...);
void* PlatformAllocateMemory(usize size);
void PlatformFreeMemory(void* memory);
bool PlatformReadFile(char* buffer, usize size, const char* path);

void PlatformCreateResources(const PlatformConfig& config);
void PlatformLoop();

#endif