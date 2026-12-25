#if !defined(AG_AFTERGLOW_H)
#define AG_AFTERGLOW_H

#include "Core/Types.h"
#include "Core/Math.h"
#include "Core/Memory.h"

struct InputState
{
	uint8 HalfTransitionCount;
	bool EndedDown;
};

enum Key : uint8
{
	KEY_NONE,

	KEY_A,
	KEY_B,
	KEY_C,
	KEY_D,
	KEY_E,
	KEY_F,
	KEY_G,
	KEY_H,
	KEY_I,
	KEY_J,
	KEY_K,
	KEY_L,
	KEY_M,
	KEY_N,
	KEY_O,
	KEY_P,
	KEY_Q,
	KEY_R,
	KEY_S,
	KEY_T,
	KEY_U,
	KEY_V,
	KEY_W,
	KEY_X,
	KEY_Y,
	KEY_Z,

	KEY_0,
	KEY_1,
	KEY_2,
	KEY_3,
	KEY_4,
	KEY_5,
	KEY_6,
	KEY_7,
	KEY_8,
	KEY_9,

	KEY_UP,
	KEY_DOWN,
	KEY_LEFT,
	KEY_RIGHT,

	KEY_SPACE,
	KEY_ENTER,
	KEY_ESCAPE,
	KEY_TAB,
	KEY_BACKSPACE,
	KEY_SHIFT,
	KEY_CONTROL,
	KEY_ALT,

	KEY_COUNT
};

enum Button : uint8
{
	BUTTON_NONE,

	BUTTON_DPAD_UP,
	BUTTON_DPAD_DOWN,
	BUTTON_DPAD_LEFT,
	BUTTON_DPAD_RIGHT,

	BUTTON_A,
	BUTTON_B,
	BUTTON_X,
	BUTTON_Y,

	BUTTON_MENU,
	BUTTON_VIEW,

	BUTTON_LEFT_SHOULDER,
	BUTTON_RIGHT_SHOULDER,

	BUTTON_LEFT_THUMBSTICK,
	BUTTON_RIGHT_THUMBSTICK,

	BUTTON_COUNT
};

struct InputKeyboard
{
	InputState Keys[KEY_COUNT];
};

struct InputGamepad
{
	InputState Buttons[BUTTON_COUNT];

	Vector2 LeftThumbstick;
	Vector2 RightThumbstick;
	real32 LeftTrigger;
	real32 RightTrigger;
};

struct Input
{
	InputKeyboard Keyboard;
	InputGamepad Gamepad;
};

struct Output
{
	// NOTE(saeb): Heavy, slow motor or light, buzzy motor.
	real32 RumbleLow;
	real32 RumbleHigh;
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