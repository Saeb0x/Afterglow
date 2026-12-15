#include "Game.h"

void GameUpdate(GameMemory* memory, GameInput* input)
{
	(void)memory;
	(void)input;
}

void GameRender(GameMemory* memory, RendererDrawCommandList* drawCommandList)
{
	(void)memory;
	AG_DRAW_SPRITE(drawCommandList, glm::vec2(200.0f, 200.0f), glm::vec2(150.0f, 150.0f),
				   glm::vec4(0.75f, 0.87f, 1.0f, 1.0f));
}