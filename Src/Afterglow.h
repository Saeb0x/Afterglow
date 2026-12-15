#if !defined(AG_AFTERGLOW_H)
#define AG_AFTERGLOW_H

#include "Core/Types.h"
#include "Core/Memory.h"

#include "GLM/ext/vector_float2.hpp"
#include "GLM/ext/vector_float4.hpp"

struct GameInputButtonState
{
	uint32 HalfTransitionCount;
	bool32 EndedDown;
};

struct GameInputController
{
	GameInputButtonState MoveUp;
	GameInputButtonState MoveDown;
	GameInputButtonState MoveLeft;
	GameInputButtonState MoveRight;
};

struct GameInput
{
	// NOTE(saeb): One keyboard + 4 gamepads.
	GameInputController Controllers[5];
};

enum RendererDrawPrimitive
{
	RENDERER_DRAW_PRIMITIVE_POINT,
	RENDERER_DRAW_PRIMITIVE_LINE,
	RENDERER_DRAW_PRIMITIVE_TRIANGLE,
	RENDERER_DRAW_PRIMITIVE_QUAD
};

struct RendererDrawCommand
{
	RendererDrawPrimitive Primitive;

	union
	{
		struct
		{
			glm::vec2 Position;
			glm::vec4 Color;
		} Point;

		struct
		{
			glm::vec2 Positions[2];
			glm::vec4 Color;
		} Line;

		struct
		{
			glm::vec2 Positions[3];
			glm::vec4 Color;
		} Triangle;

		struct
		{
			glm::vec2 Positions[6];
			glm::vec4 Color;
		} Quad;

	} Data;
};

#define AG_RENDERER_MAX_DRAW_COMMANDS 1024
struct RendererDrawCommandList
{
	RendererDrawCommand Commands[AG_RENDERER_MAX_DRAW_COMMANDS];
	uint32 Count;
};

#define AG_DRAW_SPRITE(drawCommandList, position, size, color)                                     \
	RendererDrawCommand drawCommand = {};                                                          \
	drawCommand.Primitive = RENDERER_DRAW_PRIMITIVE_QUAD;                                          \
	drawCommand.Data.Quad.Positions[0] = position;                                                 \
	drawCommand.Data.Quad.Positions[1] = glm::vec2((position.x + size.x), position.y);             \
	drawCommand.Data.Quad.Positions[2] = glm::vec2(position.x, (position.y + size.y));             \
	drawCommand.Data.Quad.Positions[3] = glm::vec2((position.x + size.x), position.y);             \
	drawCommand.Data.Quad.Positions[4] = glm::vec2((position.x + size.x), (position.y + size.y));  \
	drawCommand.Data.Quad.Positions[5] = glm::vec2(position.x, (position.y + size.y));             \
	drawCommand.Data.Quad.Color = color;                                                           \
	PushDrawCommandList(drawCommandList, drawCommand);

inline void PushDrawCommandList(RendererDrawCommandList* drawCommandList,
								const RendererDrawCommand& drawCommand)
{
	if(drawCommandList->Count >= AG_RENDERER_MAX_DRAW_COMMANDS)
	{
		return;
	}

	drawCommandList->Commands[drawCommandList->Count++] = drawCommand;
}

#endif