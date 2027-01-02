#include "Afterglow.h"

#define PLAYER_SPEED 500.0f

enum InputDevice : uint8
{
	INPUT_DEVICE_KEYBOARD_MOUSE,
	INPUT_DEVICE_GAMEPAD
};

static bool InputVectorMoved(Vector2 value, real32 threshold)
{
	return (((value.X * value.X) + (value.Y * value.Y)) > (threshold * threshold));
}

static InputDevice InputGetActiveDevice(Input* input, InputDevice current)
{
	for(uint8 key = 0; key < KEY_COUNT; ++key)
	{
		if(InputStatePressed(&input->Keyboard.Keys[key]))
		{
			return (INPUT_DEVICE_KEYBOARD_MOUSE);
		}
	}

	for(uint8 mouseButton = 0; mouseButton < MOUSE_BUTTON_COUNT; ++mouseButton)
	{
		if(InputStatePressed(&input->Mouse.Buttons[mouseButton]))
		{
			return (INPUT_DEVICE_KEYBOARD_MOUSE);
		}
	}

	if((input->Mouse.Wheel != 0.0f) || InputVectorMoved(input->Mouse.Delta, 10.0f))
	{
		return (INPUT_DEVICE_KEYBOARD_MOUSE);
	}

	for(uint8 gamepadButton = 0; gamepadButton < GAMEPAD_BUTTON_COUNT; ++gamepadButton)
	{
		if(InputStatePressed(&input->Gamepad.Buttons[gamepadButton]))
		{
			return (INPUT_DEVICE_GAMEPAD);
		}
	}

	if(InputVectorMoved(input->Gamepad.LeftThumbstick, 0.5f) ||
	   InputVectorMoved(input->Gamepad.RightThumbstick, 0.5f) ||
	   (input->Gamepad.LeftTrigger > 0.5f) || (input->Gamepad.RightTrigger > 0.5f))
	{
		return (INPUT_DEVICE_GAMEPAD);
	}

	return (current);
}

struct Player
{
	Vector2 Position;
	Vector2 Size;
	Vector4 Color;
};

struct GameState
{
	bool IsInitialized;
	InputDevice ActiveDevice;
	Player PlayerOne;
	bool WasHittingBoundary;
	real32 RumbleTime;
	bool IsCameraMode;
};

extern "C" void GameUpdate(GameMemory* memory, Input* input, Output* output)
{
	GameState* gameState = nullptr;
	if(memory->Used == 0)
	{
		gameState = (GameState*)PushMemory(memory, sizeof(GameState), alignof(GameState));
	}
	else
	{
		gameState = (GameState*)memory->BaseAddress;
	}

	if(gameState)
	{
		Player* player = &gameState->PlayerOne;
		if(!gameState->IsInitialized)
		{
			player->Position.X = 200.0f;
			player->Position.Y = 200.0f;
			player->Size.X = 100.0f;
			player->Size.Y = 100.0f;
			player->Color = { { { 1.0f, 1.0f, 1.0f, 1.0f } } };
			gameState->WasHittingBoundary = false;
			gameState->RumbleTime = 0.0f;
			gameState->IsCameraMode = false;
			gameState->ActiveDevice = INPUT_DEVICE_KEYBOARD_MOUSE;

			gameState->IsInitialized = true;
		}

		gameState->ActiveDevice = InputGetActiveDevice(input, gameState->ActiveDevice);
		InputKeyboard* keyboard = &input->Keyboard;
		InputGamepad* gamepad = &input->Gamepad;

		bool hitBoundary = false;

		if(InputStateHeld(&keyboard->Keys[KEY_W]) || InputStateHeld(&keyboard->Keys[KEY_UP]) ||
		   InputStateHeld(&gamepad->Buttons[GAMEPAD_BUTTON_DPAD_UP]))
		{
			if(player->Position.Y >= 0.0f)
			{
				gameState->PlayerOne.Position.Y -= PLAYER_SPEED * input->DeltaTime;
			}
			else
			{
				hitBoundary = true;
				player->Color = { { { 1.0f, 0.0f, 0.0f, 1.0f } } };
			}
		}

		if(InputStateHeld(&keyboard->Keys[KEY_S]) || InputStateHeld(&keyboard->Keys[KEY_DOWN]) ||
		   InputStateHeld(&gamepad->Buttons[GAMEPAD_BUTTON_DPAD_DOWN]))
		{
			if(player->Position.Y + player->Size.Y <= input->WindowClientArea.Y)
			{
				gameState->PlayerOne.Position.Y += PLAYER_SPEED * input->DeltaTime;
			}
			else
			{
				hitBoundary = true;
				player->Color = { { { 1.0f, 0.0f, 0.0f, 1.0f } } };
			}
		}

		if(InputStateHeld(&keyboard->Keys[KEY_A]) || InputStateHeld(&keyboard->Keys[KEY_LEFT]) ||
		   InputStateHeld(&gamepad->Buttons[GAMEPAD_BUTTON_DPAD_LEFT]))
		{
			if(player->Position.X >= 0.0f)
			{
				gameState->PlayerOne.Position.X -= PLAYER_SPEED * input->DeltaTime;
			}
			else
			{
				hitBoundary = true;
				player->Color = { { { 0.0f, 1.0f, 0.0f, 1.0f } } };
			}
		}

		if(InputStateHeld(&keyboard->Keys[KEY_D]) || InputStateHeld(&keyboard->Keys[KEY_RIGHT]) ||
		   InputStateHeld(&gamepad->Buttons[GAMEPAD_BUTTON_DPAD_RIGHT]))
		{
			if(player->Position.X + player->Size.X <= input->WindowClientArea.X)
			{
				gameState->PlayerOne.Position.X += PLAYER_SPEED * input->DeltaTime;
			}
			else
			{
				hitBoundary = true;
				player->Color = { { { 0.0f, 1.0f, 0.0f, 1.0f } } };
			}
		}

		if(hitBoundary && !gameState->WasHittingBoundary)
		{
			gameState->RumbleTime = 0.15f;
			PushSound(output, SOUND_HIT, 0.8f);
		}
		gameState->WasHittingBoundary = hitBoundary;

		if(gameState->RumbleTime > 0.0f)
		{
			if(gameState->ActiveDevice == INPUT_DEVICE_GAMEPAD)
			{
				output->RumbleLow = 0.5f;
			}

			gameState->RumbleTime -= input->DeltaTime;
		}

		if(InputStatePressed(&input->Keyboard.Keys[KEY_C]))
		{
			gameState->IsCameraMode = !gameState->IsCameraMode;
		}
		output->LockCursor = gameState->IsCameraMode;

		if(gameState->IsCameraMode)
		{
			player->Position.X += input->Mouse.Delta.X;
			player->Position.Y += input->Mouse.Delta.Y;
		}
	}
}

extern "C" void GameRender(GameMemory* memory, DrawCommandList* drawCommandList)
{
	GameState* gameState = (GameState*)memory->BaseAddress;
	Player* player = &gameState->PlayerOne;

	Vector2 nameSize = MeasureText(drawCommandList, "Player One");
	Vector2 namePosition = { { { player->Position.X + (player->Size.X - nameSize.X) / 2.0f,
								 player->Position.Y - nameSize.Y } } };
	DrawText(drawCommandList, "Player One", namePosition, { { { 1.0f, 1.0f, 1.0f, 1.0f } } });
	DrawTexturedQuad(drawCommandList, gameState->PlayerOne.Position, gameState->PlayerOne.Size,
					 gameState->PlayerOne.Color, TEXTURE_SMILEY);

	DrawTexturedQuadPart(drawCommandList, { { { 900.0f, 500.0f } } }, { { { 200.0f, 200.0f } } },
						 { { { 1.0f, 1.0f, 1.0f, 1.0f } } }, TEXTURE_SMILEY, { { { 0.0f, 1.0f } } },
						 { { { 1.0f, 0.0f } } });

	DrawPoint(drawCommandList, { { { 400.0f, 400.0f } } }, { { { 1.0f, 0.0f, 0.0f, 1.0f } } });
	DrawPoint(drawCommandList, { { { 700.0f, 700.0f } } }, { { { 1.0f, 0.0f, 0.0f, 1.0f } } });
	DrawLine(drawCommandList, { { { 400.0f, 400.0f } } }, { { { 700.0f, 700.0f } } },
			 { { { 0.0f, 1.0f, 0.0f, 1.0f } } });
}