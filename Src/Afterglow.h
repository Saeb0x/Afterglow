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

inline bool InputStatePressed(InputState* state)
{
	return ((state->HalfTransitionCount >= 2) ||
			(state->EndedDown && state->HalfTransitionCount == 1));
}

inline bool InputStateReleased(InputState* state)
{
	return ((state->HalfTransitionCount >= 2) ||
			(!state->EndedDown && state->HalfTransitionCount == 1));
}

inline bool InputStateHeld(InputState* state)
{
	return (state->EndedDown);
}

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

enum GamepadButton : uint8
{
	GAMEPAD_BUTTON_DPAD_UP,
	GAMEPAD_BUTTON_DPAD_DOWN,
	GAMEPAD_BUTTON_DPAD_LEFT,
	GAMEPAD_BUTTON_DPAD_RIGHT,

	GAMEPAD_BUTTON_A,
	GAMEPAD_BUTTON_B,
	GAMEPAD_BUTTON_X,
	GAMEPAD_BUTTON_Y,

	GAMEPAD_BUTTON_MENU,
	GAMEPAD_BUTTON_VIEW,

	GAMEPAD_BUTTON_LEFT_SHOULDER,
	GAMEPAD_BUTTON_RIGHT_SHOULDER,

	GAMEPAD_BUTTON_LEFT_THUMBSTICK,
	GAMEPAD_BUTTON_RIGHT_THUMBSTICK,

	GAMEPAD_BUTTON_COUNT
};

enum MouseButton : uint8
{
	MOUSE_BUTTON_LEFT,
	MOUSE_BUTTON_RIGHT,
	MOUSE_BUTTON_MIDDLE,

	MOUSE_BUTTON_COUNT
};

struct InputMouse
{
	Vector2 Position;
	Vector2 Delta;
	InputState Buttons[MOUSE_BUTTON_COUNT];
	real32 Wheel;
};

struct InputKeyboard
{
	InputState Keys[KEY_COUNT];
};

struct InputGamepad
{
	InputState Buttons[GAMEPAD_BUTTON_COUNT];

	Vector2 LeftThumbstick;
	Vector2 RightThumbstick;
	real32 LeftTrigger;
	real32 RightTrigger;
};

struct Input
{
	Vector2 WindowClientArea;

	InputMouse Mouse;
	InputKeyboard Keyboard;
	InputGamepad Gamepad;
};

struct Output
{
	bool LockCursor;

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