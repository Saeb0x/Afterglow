#include "App.h"

void AppUpdate(MemoryArena* appMemory, real32 deltaTime)
{
	(void)appMemory;
	(void)deltaTime;
}

void AppRender(MemoryArena* appMemory, RendererDrawCommandsList* drawCommandsList)
{
	(void)appMemory;

	real32 x = 100.0f;
	real32 y = 100.0f;

	for(uint32 i = 0; i < 10; i++)
	{
		AG_DRAW_SPRITE(drawCommandsList, glm::vec2(x, y), glm::vec2(50.0f, 50.0f),
					   glm::vec4(0.75f, 0.87f, 1.0f, 1.0f));
		x += 150.0f;
		y += 20.0f;
	}
}