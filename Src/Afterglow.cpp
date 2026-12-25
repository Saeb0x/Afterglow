#include "Afterglow.h"

#define PLAYER_SPEED 10.0f

static bool InputButtonPressed(InputState* state)
{
	return ((state->HalfTransitionCount >= 2) ||
			(state->EndedDown && state->HalfTransitionCount == 1));
}

static bool InputButtonReleased(InputState* state)
{
	return ((state->HalfTransitionCount >= 2) ||
			(!state->EndedDown && state->HalfTransitionCount == 1));
}

static bool InputButtonHeld(InputState* state)
{
	return (state->EndedDown);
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
	Player PlayerOne;
};

extern "C" void GameUpdate(GameMemory* memory, Input* input)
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
			player->Color = { { { 0.75f, 0.87f, 1.0f, 1.0f } } };

			gameState->IsInitialized = true;
		}

		InputKeyboard* keyboard = &input->Keyboard;
		InputGamepad* gamepad = &input->Gamepad;

		if(InputButtonHeld(&keyboard->Keys[KEY_W]) || InputButtonHeld(&keyboard->Keys[KEY_UP]) ||
		   InputButtonHeld(&gamepad->Buttons[BUTTON_DPAD_UP]))
		{
			if(player->Position.Y >= 0.0f)
			{
				gameState->PlayerOne.Position.Y -= PLAYER_SPEED;
			}
			else
			{
				player->Color = { { { 1.0f, 0.0f, 0.0f, 1.0f } } };
			}
		}

		if(InputButtonHeld(&keyboard->Keys[KEY_S]) || InputButtonHeld(&keyboard->Keys[KEY_DOWN]) ||
		   InputButtonHeld(&gamepad->Buttons[BUTTON_DPAD_DOWN]))
		{
			if(player->Position.Y + player->Size.Y <= 720.0f)
			{
				gameState->PlayerOne.Position.Y += PLAYER_SPEED;
			}
			else
			{
				player->Color = { { { 1.0f, 0.0f, 0.0f, 1.0f } } };
			}
		}

		if(InputButtonHeld(&keyboard->Keys[KEY_A]) || InputButtonHeld(&keyboard->Keys[KEY_LEFT]) ||
		   InputButtonHeld(&gamepad->Buttons[BUTTON_DPAD_LEFT]))
		{
			if(player->Position.X >= 0.0f)
			{
				gameState->PlayerOne.Position.X -= PLAYER_SPEED;
			}
			else
			{
				player->Color = { { { 0.0f, 1.0f, 0.0f, 1.0f } } };
			}
		}

		if(InputButtonHeld(&keyboard->Keys[KEY_D]) || InputButtonHeld(&keyboard->Keys[KEY_RIGHT]) ||
		   InputButtonHeld(&gamepad->Buttons[BUTTON_DPAD_RIGHT]))
		{
			if(player->Position.X + player->Size.X <= 1280.0f)
			{
				gameState->PlayerOne.Position.X += PLAYER_SPEED;
			}
			else
			{
				player->Color = { { { 0.0f, 1.0f, 0.0f, 1.0f } } };
			}
		}
	}
}

extern "C" void GameRender(GameMemory* memory, DrawCommandList* drawCommandList)
{
	GameState* gameState = (GameState*)memory->BaseAddress;
	AG_DRAW_SPRITE(drawCommandList, gameState->PlayerOne.Position, gameState->PlayerOne.Size,
				   gameState->PlayerOne.Color);
}