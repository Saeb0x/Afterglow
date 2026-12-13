#if !defined(AG_APP_H)
#define AG_APP_H

#include "Afterglow.h"

extern "C" void AppUpdate(MemoryArena* appMemory, real32 deltaTime);
extern "C" void AppRender(MemoryArena* appMemory, RendererDrawCommandsList* drawCommandsList);

#endif