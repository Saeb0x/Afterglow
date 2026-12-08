#include "Core/Log.cpp"
#include "RHI/OpenGL/GLRHI.cpp"
#include "Win32Platform.cpp"
#include "App/App.cpp"

int WINAPI WinMain(HINSTANCE instance, HINSTANCE prevInstance, LPSTR commandLine, int showCommand)
{
	(void)instance, (void)prevInstance, (void)commandLine, (void)showCommand;

	PlatformConfig config = {};
	config.ConsoleTitle = "Afterglow Console";
	config.ConsoleWidth = 1200;
	config.ConsoleHeight = 400;
	config.WindowTitle = "Afterglow";
	config.WindowWidth = 1280;
	config.WindowHeight = 720;

	PlatformCreateResources(config);
	PlatformLoop();

	return (0);
}