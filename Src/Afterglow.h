#if !defined(AG_AFTERGLOW_H)
#define AG_AFTERGLOW_H

#include "Core/Types.h"
#include "Core/Math.h"
#include "Core/Memory.h"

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
			Vector2 Position;
			Vector4 Color;
		} Point;

		struct
		{
			Vector2 Positions[2];
			Vector4 Color;
		} Line;

		struct
		{
			Vector2 Positions[3];
			Vector4 Color;
		} Triangle;

		struct
		{
			Vector2 Positions[6];
			Vector4 Color;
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
	drawCommand.Data.Quad.Positions[1].X = position.X + size.X;                                    \
	drawCommand.Data.Quad.Positions[1].Y = position.Y;                                             \
	drawCommand.Data.Quad.Positions[2].X = position.X;                                             \
	drawCommand.Data.Quad.Positions[2].Y = position.Y + size.Y;                                    \
	drawCommand.Data.Quad.Positions[3].X = position.X + size.X;                                    \
	drawCommand.Data.Quad.Positions[3].Y = position.Y;                                             \
	drawCommand.Data.Quad.Positions[4].X = position.X + size.X;                                    \
	drawCommand.Data.Quad.Positions[4].Y = position.Y + size.Y;                                    \
	drawCommand.Data.Quad.Positions[5].X = position.X;                                             \
	drawCommand.Data.Quad.Positions[5].Y = position.Y + size.Y;                                    \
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