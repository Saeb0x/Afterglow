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
	real32 DeltaTime;

	InputMouse Mouse;
	InputKeyboard Keyboard;
	InputGamepad Gamepad;
};

enum Sound : uint8
{
	SOUND_HIT,

	SOUND_COUNT
};

struct SoundCommand
{
	Sound ID;
	real32 Volume;
};

#define AG_MAX_SOUND_COMMANDS 32
struct Output
{
	bool LockCursor;

	// NOTE(saeb): Heavy, slow motor or light, buzzy motor.
	real32 RumbleLow;
	real32 RumbleHigh;

	SoundCommand Sounds[AG_MAX_SOUND_COMMANDS];
	uint8 SoundCount;
};

inline void PushSound(Output* output, Sound id, real32 volume)
{
	if(output->SoundCount >= AG_MAX_SOUND_COMMANDS)
	{
		return;
	}

	output->Sounds[output->SoundCount].ID = id;
	output->Sounds[output->SoundCount].Volume = volume;
	++output->SoundCount;
}

enum Texture : uint8
{
	TEXTURE_WHITE,
	TEXTURE_FONT,
	TEXTURE_SMILEY,

	TEXTURE_COUNT
};

#define AG_FONT_FIRST_LETTER 32
#define AG_FONT_LETTER_COUNT 95
#define AG_FONT_COLUMNS 16
#define AG_FONT_ROWS 6
#define AG_FONT_BOX_GAP 2
struct Font
{
	int32 BoxWidth;
	int32 BoxHeight;
	int32 Margin;
	int32 Advances[AG_FONT_LETTER_COUNT];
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
			Vector2 Position;
			Vector2 Size;
			Vector4 Color;
			Texture TextureID;
			Vector2 TextureStart;
			Vector2 TextureEnd;
		} Quad;

	} Data;
};

#define AG_MAX_DRAW_COMMANDS 6144
struct DrawCommandList
{
	DrawCommand Commands[AG_MAX_DRAW_COMMANDS];
	uint16 Count;

	Font Font;
};

inline void PushDrawCommandList(DrawCommandList* drawCommandList, const DrawCommand& drawCommand)
{
	if(drawCommandList->Count >= AG_MAX_DRAW_COMMANDS)
	{
		return;
	}

	drawCommandList->Commands[drawCommandList->Count++] = drawCommand;
}

inline void DrawPoint(DrawCommandList* drawCommandList, Vector2 position, Vector4 color)
{
	DrawCommand drawCommand;
	drawCommand.Primitive = DRAW_COMMAND_PRIMITIVE_POINT;
	drawCommand.Data.Point.Position = position;
	drawCommand.Data.Point.Color = color;

	PushDrawCommandList(drawCommandList, drawCommand);
}

inline void DrawLine(DrawCommandList* drawCommandList, Vector2 start, Vector2 end, Vector4 color)
{
	DrawCommand drawCommand;
	drawCommand.Primitive = DRAW_COMMAND_PRIMITIVE_LINE;
	drawCommand.Data.Line.Positions[0] = start;
	drawCommand.Data.Line.Positions[1] = end;
	drawCommand.Data.Line.Color = color;

	PushDrawCommandList(drawCommandList, drawCommand);
}

inline void DrawTexturedQuadPart(DrawCommandList* drawCommandList, Vector2 position, Vector2 size,
								 Vector4 color, Texture textureID, Vector2 textureStart,
								 Vector2 textureEnd)
{
	DrawCommand drawCommand;
	drawCommand.Primitive = DRAW_COMMAND_PRIMITIVE_QUAD;
	drawCommand.Data.Quad.Position = position;
	drawCommand.Data.Quad.Size = size;
	drawCommand.Data.Quad.Color = color;
	drawCommand.Data.Quad.TextureID = textureID;
	drawCommand.Data.Quad.TextureStart = textureStart;
	drawCommand.Data.Quad.TextureEnd = textureEnd;

	PushDrawCommandList(drawCommandList, drawCommand);
}

inline void DrawTexturedQuad(DrawCommandList* drawCommandList, Vector2 position, Vector2 size,
							 Vector4 color, Texture textureID)
{
	DrawTexturedQuadPart(drawCommandList, position, size, color, textureID, { { { 0.0f, 0.0f } } },
						 { { { 1.0f, 1.0f } } });
}

inline void DrawQuad(DrawCommandList* drawCommandList, Vector2 position, Vector2 size,
					 Vector4 color)
{
	DrawTexturedQuad(drawCommandList, position, size, color, TEXTURE_WHITE);
}

inline Vector2 MeasureText(DrawCommandList* drawCommandList, const char* text)
{
	Font* font = &drawCommandList->Font;
	Vector2 size = { { { 0.0f, (real32)font->BoxHeight } } };

	for(const char* letter = text; *letter; ++letter)
	{
		uint32 index = (uint8)*letter - AG_FONT_FIRST_LETTER;
		if(index >= AG_FONT_LETTER_COUNT)
		{
			continue;
		}

		size.X += (real32)font->Advances[index];
	}

	return (size);
}

inline void DrawText(DrawCommandList* drawCommandList, const char* text, Vector2 position,
					 Vector4 color)
{
	Font* font = &drawCommandList->Font;
	Vector2 size = { { { (real32)font->BoxWidth, (real32)font->BoxHeight } } };
	position.X = (real32)((int32)(position.X + 0.5f) - font->Margin);
	position.Y = (real32)(int32)(position.Y + 0.5f);

	for(const char* letter = text; *letter; ++letter)
	{
		uint32 index = (uint8)*letter - AG_FONT_FIRST_LETTER;
		if(index >= AG_FONT_LETTER_COUNT)
		{
			continue;
		}

		uint32 column = index % AG_FONT_COLUMNS;
		uint32 row = index / AG_FONT_COLUMNS;

		Vector2 textureStart = { { { (real32)column / AG_FONT_COLUMNS,
									 (real32)row / AG_FONT_ROWS } } };
		Vector2 textureEnd = { { { (real32)(column + 1) / AG_FONT_COLUMNS,
								   (real32)(row + 1) / AG_FONT_ROWS } } };

		DrawTexturedQuadPart(drawCommandList, position, size, color, TEXTURE_FONT, textureStart,
							 textureEnd);

		position.X += (real32)font->Advances[index];
	}
}

#endif