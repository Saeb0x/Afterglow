#include "App.h"

#include "Rendering/Renderer.cpp"

bool AppInit()
{
	if(!RendererInit())
	{
		return (false);
	}

	return (true);
}

void AppUpdate()
{
}

void AppRender()
{
	RendererBegin();
	RendererDrawPoint({ 0.5f, 0.5f }, { 0.75f, 0.87f, 1.0f, 1.0f });
	RendererDrawLine({ 0.0f, 0.0f }, { 0.0f, 0.5f }, { 0.0f, 1.0f, 0.0f, 1.0f });
	RendererDrawLine({ 0.0f, 0.0f }, { 0.0f, -0.5f }, { 0.0f, 1.0f, 0.0f, 1.0f });
	RendererDrawLine({ 0.5f, 0.0f }, { 0.0f, -0.5f }, { 0.0f, 1.0f, 0.0f, 1.0f });
	RendererDrawLine({ 0.0f, -0.5f }, { -0.5f, 0.0f }, { 0.0f, 1.0f, 0.0f, 1.0f });
	RendererDrawPoint({ -0.5f, -0.5f }, { 0.75f, 0.87f, 1.0f, 1.0f });
	RendererDrawTriangle({ 0.25f, 0.25f }, { -0.25f, 0.25f }, { 0.25f, -0.25f },
						 { 0.75f, 0.87f, 1.0f, 1.0f });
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