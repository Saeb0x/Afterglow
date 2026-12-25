#if !defined(AG_AFTERGLOW_H)
#define AG_AFTERGLOW_H

#include "Core/Types.h"
#include "Core/Math.h"
#include "Core/Memory.h"

struct InputButtonState
{
	uint32 HalfTransitionCount;
	bool EndedDown;
};

struct InputController
{
	InputButtonState MoveUp;
	InputButtonState MoveDown;
	InputButtonState MoveLeft;
	InputButtonState MoveRight;
};

enum InputControllerKind
{
	INPUT_CONTROLLER_KIND_KEYBOARD,
	INPUT_CONTROLLER_KIND_GAMEPAD
};

struct Input
{
	// NOTE(saeb): One keyboard + one gamepad.
	InputController Controllers[2];
};

enum DrawCommandPrimitive
{
	DRAW_COMMAND_PRIMITIVE_POINT,
	DRAW_COMMAND_PRIMITIVE_LINE,
	DRAW_COMMAND_PRIMITIVE_QUAD
};

struct DrawCommand
{
	DrawCommandPrimitive Primitive;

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
			Vector2 Positions[6];
			Vector4 Color;
		} Quad;

	} Data;
};

struct DrawCommandList
{
	DrawCommand Commands[3072];
	uint16 Count;
};

#define AG_DRAW_SPRITE(drawCommandList, position, size, color)                                     \
	DrawCommand drawCommand = {};                                                                  \
	drawCommand.Primitive = DRAW_COMMAND_PRIMITIVE_QUAD;                                           \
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

inline void PushDrawCommandList(DrawCommandList* drawCommandList, const DrawCommand& drawCommand)
{
	if(drawCommandList->Count >= 3072)
	{
		return;
	}

	drawCommandList->Commands[drawCommandList->Count++] = drawCommand;
}

#endif