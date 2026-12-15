#if !defined(AG_GAME_H)
#define AG_GAME_H

#include "Afterglow.h"

extern "C" void GameUpdate(GameMemory* memory, GameInput* input);
extern "C" void GameRender(GameMemory* memory, RendererDrawCommandList* drawCommandList);

#endif