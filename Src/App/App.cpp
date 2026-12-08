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
	RendererDrawPoint({ 640.0f, 360.0f }, { 0.75f, 0.87f, 1.0f, 1.0f });
	RendererDrawLine({ 50.0f, 0.0f }, { 0.0f, 50.0f }, { 1.0f, 0.0f, 0.0f, 1.0f });
	RendererDrawLine({ 100.0f, 0.0f }, { 0.0f, 100.0f }, { 0.0f, 1.0f, 0.0f, 1.0f });
	RendererDrawLine({ 200.0f, 0.0f }, { 0.0f, 200.0f }, { 0.0f, 0.0f, 1.0f, 1.0f });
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