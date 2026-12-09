#include "App.h"

#include "Rendering/Renderer.cpp"

static struct
{
	glm::vec2 Position = { 50.0f, 50.0f };
	glm::vec2 Size = { 200.0f, 200.0f };
} Player;

bool AppInit()
{
	if(!RendererInit())
	{
		return (false);
	}

	return (true);
}

void AppUpdate(real32 deltaTime)
{
	if(Player.Position.x + Player.Size.x >= 1280.0f)
	{
		Player.Position.x = 50.0f;
	}
	else
	{
		Player.Position.x += 50.0f * deltaTime;
	}
}

void AppRender()
{
	RendererBegin();
	RendererDrawQuad(Player.Position, Player.Size, { 0.75f, 0.87f, 1.0f, 1.0f });
	RendererDrawQuad({ 500.0f, 500.0f }, { 50.0f, 100.0f }, { 0.75f, 0.87f, 1.0f, 1.0f });
	RendererEnd();
}

bool AppShutdown()
{
	if(!RendererShutdown())
	{
		return (false);
	}

	return (true);
}