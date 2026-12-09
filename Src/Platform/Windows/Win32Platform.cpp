#include "Platform/Platform.h"

#include "Core/Log.h"
#include "Core/Assert.h"
#include "RHI/OpenGL/GLRHI.h"
#include "App/App.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

struct Win32Console
{
	HANDLE Handle;
	char Title[64];
	uint16 Width;
	uint16 Height;
};

struct Win32Window
{
	HINSTANCE Instance;
	const char* ClassName = "AfterglowWindowClass";
	HWND Handle;
	char Title[64];
	uint16 Width;
	uint16 Height;
};

static struct
{
	Win32Console Console;
	Win32Window Window;
	bool Running;
	LARGE_INTEGER PerformanceCounterFrequency;
} Win32Platform;

static void Win32CleanupResources()
{
	if(!AppShutdown() || !GLRHIShutdown() || !FreeConsole() ||
	   !DestroyWindow(Win32Platform.Window.Handle) ||
	   !UnregisterClass(Win32Platform.Window.ClassName, Win32Platform.Window.Instance))
	{
		PlatformError("Couldn't cleanup resources, error %lu.", GetLastError());
	}
}

static void Win32ConsoleLogOutputCallback(const char* text, usize length)
{
	DWORD written = 0;
	WriteFile(Win32Platform.Console.Handle, text, (DWORD)length, &written, nullptr);
}

static void Win32ConsoleCreate(const char* title, uint16 width, uint16 height)
{
	if(AllocConsole())
	{
		snprintf(Win32Platform.Console.Title, sizeof(Win32Platform.Console.Title), "%s", title);
		SetConsoleTitleA(Win32Platform.Console.Title);

		Win32Platform.Console.Width = width;
		Win32Platform.Console.Height = height;
		MoveWindow(GetConsoleWindow(), 0, 0, Win32Platform.Console.Width,
				   Win32Platform.Console.Height, true);

		HANDLE consoleOutput =
			CreateFileA("CONOUT$", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
						OPEN_EXISTING, 0, nullptr);

		if(consoleOutput != INVALID_HANDLE_VALUE)
		{
			Win32Platform.Console.Handle = consoleOutput;
			LogSetOutputCallback(Win32ConsoleLogOutputCallback);

			AG_LOG_DEBUG("Console: Created \"%s\" with a non-client area of %ux%u.",
						 Win32Platform.Console.Title, Win32Platform.Console.Width,
						 Win32Platform.Console.Height);
			return;
		}
	}

	PlatformError("Couldn't create the console, error %lu.", GetLastError());
}

static LRESULT CALLBACK Win32WindowProc(HWND windowHandle, UINT message, WPARAM wParam,
										LPARAM lParam)
{
	switch(message)
	{
		case WM_CREATE:
		{
			AG_LOG_DEBUG("Window: Created \"%s\" with a client area of %ux%u.",
						 Win32Platform.Window.Title, Win32Platform.Window.Width,
						 Win32Platform.Window.Height);

			GLRHIContextConfig glContextConfig = {};
			glContextConfig.MajorVersion = 4;
			glContextConfig.MinorVersion = 5;
			glContextConfig.Profile = GLRHI_PROFILE_CORE;
#if AG_DEBUG
			glContextConfig.Flags =
				static_cast<GLRHIFlags>(GLRHI_FLAGS_FORWARD_COMPATIBLE | GLRHI_FLAGS_DEBUG);
#else
			glContextConfig.Flags = GLRHI_FLAGS_FORWARD_COMPATIBLE;
#endif

			if(!GLRHIInit(glContextConfig, windowHandle, Win32Platform.Window.Width,
						  Win32Platform.Window.Height))
			{
				PlatformError("Couldn't initialize the GLRHI, error %lu.", GetLastError());
			}

			if(!AppInit())
			{
				PlatformError("Couldn't initialize the app.");
			}

			return (0);
		}

		case WM_CLOSE:
		{
			Win32CleanupResources();
			PostQuitMessage(0);

			return (0);
		}

		case WM_SIZE:
		{
			if(Win32Platform.Window.Width != LOWORD(lParam) ||
			   Win32Platform.Window.Height != HIWORD(lParam))
			{
				Win32Platform.Window.Width = LOWORD(lParam);
				Win32Platform.Window.Height = HIWORD(lParam);
				GLRHIResize(Win32Platform.Window.Width, Win32Platform.Window.Height);

				AG_LOG_DEBUG("Window: Client area has been resized (%ux%u) and GLRHI context "
							 "viewport updated.",
							 Win32Platform.Window.Width, Win32Platform.Window.Height);
			}

			return (0);
		}

		case WM_KEYDOWN:
		{
			if(wParam == VK_ESCAPE)
			{
				Win32CleanupResources();
				PostQuitMessage(0);
			}

			return (0);
		}
	}

	return (DefWindowProcA(windowHandle, message, wParam, lParam));
}

static void Win32WindowCreate(const char* title, uint16 width, uint16 height)
{
	snprintf(Win32Platform.Window.Title, sizeof(Win32Platform.Window.Title), "%s", title);
	Win32Platform.Window.Width = width;
	Win32Platform.Window.Height = height;

	Win32Platform.Window.Instance = GetModuleHandleA(nullptr);

	WNDCLASSA windowClass = {};
	windowClass.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
	windowClass.lpfnWndProc = Win32WindowProc;
	windowClass.hInstance = Win32Platform.Window.Instance;
	windowClass.hCursor = LoadCursorA(nullptr, IDC_ARROW);
	windowClass.lpszClassName = Win32Platform.Window.ClassName;

	if(!RegisterClassA(&windowClass))
	{
		PlatformError("Couldn't register the window class, error %lu.", GetLastError());
	}

	RECT rect = {};
	rect.right = Win32Platform.Window.Width;
	rect.bottom = Win32Platform.Window.Height;
	DWORD style = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
	AdjustWindowRect(&rect, style, FALSE);

	Win32Platform.Window.Handle = CreateWindowExA(
		0, Win32Platform.Window.ClassName, Win32Platform.Window.Title, style, CW_USEDEFAULT,
		CW_USEDEFAULT, (rect.right - rect.left), (rect.bottom - rect.top), nullptr, nullptr,
		Win32Platform.Window.Instance, nullptr);

	if(!Win32Platform.Window.Handle)
	{
		PlatformError("Couldn't create the window, error %lu.", GetLastError());
	}
}

void PlatformError(const char* format, ...)
{
	char errorMessage[1024];

	va_list arguments;
	va_start(arguments, format);
	int errorMessageLength = vsnprintf(errorMessage, sizeof(errorMessage), format, arguments);
	va_end(arguments);

	AG_LOG_ERROR("Platform: %s",
				 (errorMessageLength >= 0 && (usize)errorMessageLength < sizeof(errorMessage))
					 ? errorMessage
					 : format);

	if(IsDebuggerPresent())
	{
		AG_DEBUGBREAK();
	}

	MessageBoxA(nullptr,
				(errorMessageLength >= 0 && (usize)errorMessageLength < sizeof(errorMessage)
					 ? errorMessage
					 : format),
				Win32Platform.Window.Title, MB_OK | MB_ICONERROR | MB_TOPMOST);

	ExitProcess(1);
}

void* PlatformAllocateMemory(usize size)
{
	// NOTE(saeb): VirtualAlloc returns page-aligned, zero-initialized memory.
	return (VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
}

void PlatformFreeMemory(void* memory)
{
	if(memory)
	{
		VirtualFree(memory, 0, MEM_RELEASE);
	}
}

bool PlatformReadFile(char* buffer, usize size, const char* path)
{
	if(strlen(path) >= MAX_PATH)
	{
		PlatformError("Couldn't read file \"%s\" (path is too long).");
	}

	HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
							  FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
	if(!file)
	{
		PlatformError("Couldn't read file \"%s\", error %lu.", path, GetLastError());
	}

	LARGE_INTEGER fileSize = {};
	if(!GetFileSizeEx(file, &fileSize))
	{
		PlatformError("Couldn't read file \"%s\" (failed to get the file size), error %lu.", path,
					  GetLastError());
	}

	if(fileSize.QuadPart < 0 || (ULONGLONG)fileSize.QuadPart >= size)
	{
		PlatformError("Couldn't read file \"%s\" (sizing issue).", path);
	}

	DWORD bytesRead = 0;
	if(!ReadFile(file, buffer, (DWORD)fileSize.QuadPart, &bytesRead, nullptr) ||
	   bytesRead != (DWORD)fileSize.QuadPart)
	{
		PlatformError("Couldn't read file \"%s\" (reading error or read more bytes than intended), "
					  "error %lu.",
					  path, GetLastError());
	}

	CloseHandle(file);
	buffer[bytesRead] = '\0';

	return (true);
}

void PlatformCreateResources(const PlatformConfig& config)
{
	Win32ConsoleCreate(config.ConsoleTitle, config.ConsoleWidth, config.ConsoleHeight);
	Win32WindowCreate(config.WindowTitle, config.WindowWidth, config.WindowHeight);

	QueryPerformanceFrequency(&Win32Platform.PerformanceCounterFrequency);
}

static void Win32ProcessMessages()
{
	MSG message;
	while(PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE))
	{
		if(message.message == WM_QUIT)
		{
			Win32Platform.Running = false;
		}

		TranslateMessage(&message);
		DispatchMessageA(&message);
	}
}

void PlatformLoop()
{
	Win32Platform.Running = true;

	const real64 fixedDeltaTime = 1.0 / 120.0;
	const real64 maxFrameTime = 0.25;
	real64 accumulator = 0.0;

	LARGE_INTEGER previousPerformanceCounter = {};
	uint64 previousCyclesCounter = 0;
	bool timingInitialized = false;

	while(Win32Platform.Running)
	{
		Win32ProcessMessages();
		if(!Win32Platform.Running)
		{
			break;
		}

		LARGE_INTEGER currentPerformanceCounter;
		QueryPerformanceCounter(&currentPerformanceCounter);

		uint64 currentCyclesCounter = __rdtsc();
		real64 elapsedTime = 0.0;
		uint64 elapsedCycles = 0;

		if(timingInitialized)
		{
			elapsedTime =
				(real64)(currentPerformanceCounter.QuadPart - previousPerformanceCounter.QuadPart) /
				(real64)Win32Platform.PerformanceCounterFrequency.QuadPart;
			elapsedCycles = currentCyclesCounter - previousCyclesCounter;
		}
		else
		{
			timingInitialized = true;
		}

		previousPerformanceCounter = currentPerformanceCounter;
		previousCyclesCounter = currentCyclesCounter;

		real64 fps = elapsedTime > 0.0 ? 1.0 / elapsedTime : 0.0;

		AG_LOG_DEBUG("Frame elapsed time: %.3fms. Frame elapsed cycles: %.3fm. FPS: %.3f.",
					 elapsedTime * 1000.0, elapsedCycles / (1000.0 * 1000.0), fps);

		elapsedTime = fmin(elapsedTime, maxFrameTime);
		accumulator += elapsedTime;

		while(accumulator >= fixedDeltaTime)
		{
			AppUpdate((real32)fixedDeltaTime);
			accumulator -= fixedDeltaTime;
		}

		GLRHIClear(0.25f, 0.2f, 0.2f, 1.0f);
		AppRender();
		GLRHIPresent();
	}
}