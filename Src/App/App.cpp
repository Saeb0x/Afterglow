#include "App.h"

void AppUpdate(MemoryArena* appMemory)
{
	(void)appMemory;
}

void AppRender(MemoryArena* appMemory, RendererDrawCommandsList* drawCommandsList)
{
	(void)appMemory;

	AG_DRAW_SPRITE(drawCommandsList, glm::vec2(200.0f, 200.0f), glm::vec2(150.0f, 150.0f),
				   glm::vec4(0.75f, 0.87f, 1.0f, 1.0f));
}