#include "Afterglow.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GameInput.h>
#include "GL/glcorearb.h"
#include "GL/glext.h"
#include "GL/wglext.h"

#define AG_ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))

typedef void GameUpdateFunc(GameMemory*, Input*, Output*);
static void GameUpdateStub(GameMemory*, Input*, Output*)
{
}

typedef void GameRenderFunc(GameMemory*, DrawCommandList*);
static void GameRenderStub(GameMemory*, DrawCommandList*)
{
}

struct Win32Game
{
	const char* DLLName;
	const char* DLLTempName;
	HMODULE Module;
	FILETIME LastWriteTime;
	GameUpdateFunc* GameUpdate;
	GameRenderFunc* GameRender;
};

typedef HRESULT WINAPI GameInputCreateFunc(IGameInput**);

struct Win32Input
{
	HMODULE GameInputModule;
	IGameInput* GameInput;
	IGameInputDevice* Gamepad;
	real32 RumbleLow;
	real32 RumbleHigh;
};

struct Win32PerformanceCounter
{
	LARGE_INTEGER Frequency;
};

struct Win32Window
{
	HWND Handle;
	HDC DeviceContext;
	HGLRC OpenGLContext;
	int32 ClientAreaWidth;
	int32 ClientAreaHeight;
	WINDOWPLACEMENT Placement;
	bool IsRunning;
	bool ReleaseInput;
	bool IsCursorLocked;
};

struct OpenGLFunctions
{
	PFNGLCLEARBUFFERFVPROC glClearBufferfv;
	PFNGLCLEARBUFFERFIPROC glClearBufferfi;
	PFNGLCREATEVERTEXARRAYSPROC glCreateVertexArrays;
	PFNGLBINDVERTEXARRAYPROC glBindVertexArray;
	PFNGLDELETEVERTEXARRAYSPROC glDeleteVertexArrays;
	PFNGLCREATEBUFFERSPROC glCreateBuffers;
	PFNGLDELETEBUFFERSPROC glDeleteBuffers;
	PFNGLNAMEDBUFFERSTORAGEPROC glNamedBufferStorage;
	PFNGLNAMEDBUFFERSUBDATAPROC glNamedBufferSubData;
	PFNGLVERTEXARRAYVERTEXBUFFERPROC glVertexArrayVertexBuffer;
	PFNGLVERTEXARRAYATTRIBFORMATPROC glVertexArrayAttribFormat;
	PFNGLVERTEXARRAYATTRIBBINDINGPROC glVertexArrayAttribBinding;
	PFNGLENABLEVERTEXARRAYATTRIBPROC glEnableVertexArrayAttrib;
	PFNGLCREATESHADERPROC glCreateShader;
	PFNGLSHADERSOURCEPROC glShaderSource;
	PFNGLCOMPILESHADERPROC glCompileShader;
	PFNGLGETSHADERIVPROC glGetShaderiv;
	PFNGLGETSHADERINFOLOGPROC glGetShaderInfoLog;
	PFNGLATTACHSHADERPROC glAttachShader;
	PFNGLDELETESHADERPROC glDeleteShader;
	PFNGLCREATEPROGRAMPROC glCreateProgram;
	PFNGLLINKPROGRAMPROC glLinkProgram;
	PFNGLUSEPROGRAMPROC glUseProgram;
	PFNGLGETPROGRAMIVPROC glGetProgramiv;
	PFNGLGETPROGRAMINFOLOGPROC glGetProgramInfoLog;
	PFNGLDELETEPROGRAMPROC glDeleteProgram;
	PFNGLCREATETEXTURESPROC glCreateTextures;
	PFNGLTEXTURESTORAGE2DPROC glTextureStorage2D;
	PFNGLTEXTURESUBIMAGE2DPROC glTextureSubImage2D;
	PFNGLPROGRAMUNIFORMMATRIX4FVPROC glProgramUniformMatrix4fv;
	PFNGLPROGRAMUNIFORM1FPROC glProgramUniform1f;
	PFNGLPROGRAMUNIFORM1IPROC glProgramUniform1i;
	PFNGLDRAWARRAYSPROC glDrawArrays;
	PFNGLVIEWPORTPROC glViewport;
	PFNGLENABLEPROC glEnable;
	PFNGLDEBUGMESSAGECALLBACKPROC glDebugMessageCallback;
	PFNGLBLENDFUNCPROC glBlendFunc;
	PFNGLPOINTSIZEPROC glPointSize;
};

struct RendererVertex
{
	Vector2 Position;
	Vector4 Color;
};

#define AG_RENDERER_MAX_POINTS 1024
#define AG_RENDERER_POINTS_BUFFER_MAX_VERTICES (AG_RENDERER_MAX_POINTS * 1)
#define AG_RENDERER_MAX_LINES 1024
#define AG_RENDERER_LINES_BUFFER_MAX_VERTICES (AG_RENDERER_MAX_LINES * 2)
#define AG_RENDERER_MAX_QUADS 1024
#define AG_RENDERER_QUADS_BUFFER_MAX_VERTICES (AG_RENDERER_MAX_QUADS * 6)
struct Win32Renderer
{
	HMODULE GLModule;
	OpenGLFunctions GLFunctions;

	GLuint VertexArray;
	GLuint Buffer;
	GLuint ShaderProgram;
	Vector4 ClearColor;
	Matrix4 ViewProjectionMatrix;

	RendererVertex PointVertices[AG_RENDERER_POINTS_BUFFER_MAX_VERTICES];
	uint16 PointVertexCount;

	RendererVertex LineVertices[AG_RENDERER_LINES_BUFFER_MAX_VERTICES];
	uint16 LineVertexCount;

	RendererVertex QuadVertices[AG_RENDERER_QUADS_BUFFER_MAX_VERTICES];
	uint16 QuadVertexCount;

	DrawCommandList DrawCommandList;
};

struct Win32Platform
{
	Win32Game Game;
	Win32Input Input;
	Win32Window Window;
	Win32PerformanceCounter PerformanceCounter;
	Win32Renderer Renderer;
};
static Win32Platform* Platform;

static void Win32InitGameInput(Win32Input* input)
{
	input->GameInputModule = LoadLibraryExA("GameInput.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if(!input->GameInputModule)
	{
		return;
	}

	GameInputCreateFunc* GameInputCreateDynamic =
		(GameInputCreateFunc*)GetProcAddress(input->GameInputModule, "GameInputCreate");
	if(!GameInputCreateDynamic)
	{
		FreeLibrary(input->GameInputModule);
		input->GameInputModule = nullptr;
		return;
	}

	HRESULT hr = GameInputCreateDynamic(&input->GameInput);
	if(FAILED(hr) || !input->GameInput)
	{
		if(input->GameInput)
		{
			input->GameInput->Release();
			input->GameInput = nullptr;
		}

		FreeLibrary(input->GameInputModule);
		input->GameInputModule = nullptr;
	}
}

static void Win32InitRawInput(HWND windowHandle)
{
	RAWINPUTDEVICE mouse = {};
	mouse.usUsagePage = 0x01;
	mouse.usUsage = 0x02;
	mouse.hwndTarget = windowHandle;

	RegisterRawInputDevices(&mouse, 1, sizeof(RAWINPUTDEVICE));
}

static void Win32InputProcess(InputState* state, bool isDown)
{
	if(state->EndedDown != isDown)
	{
		state->EndedDown = isDown;
		++state->HalfTransitionCount;
	}
}

static void Win32InputProcessMouseButton(HWND windowHandle, InputMouse* mouse, MouseButton button,
										 bool isDown)
{
	Win32InputProcess(&mouse->Buttons[button], isDown);

	if(isDown)
	{
		SetCapture(windowHandle);
	}
	else if(!mouse->Buttons[MOUSE_BUTTON_LEFT].EndedDown &&
			!mouse->Buttons[MOUSE_BUTTON_RIGHT].EndedDown &&
			!mouse->Buttons[MOUSE_BUTTON_MIDDLE].EndedDown)
	{
		ReleaseCapture();
	}
}

static Key Win32InputTranslateKey(uint32 virtualKey)
{
	if(virtualKey >= 'A' && virtualKey <= 'Z')
	{
		return ((Key)(KEY_A + (virtualKey - 'A')));
	}

	if(virtualKey >= '0' && virtualKey <= '9')
	{
		return ((Key)(KEY_0 + (virtualKey - '0')));
	}

	switch(virtualKey)
	{
		case VK_UP:
		{
			return (KEY_UP);
		}

		case VK_DOWN:
		{
			return (KEY_DOWN);
		}

		case VK_LEFT:
		{
			return (KEY_LEFT);
		}

		case VK_RIGHT:
		{
			return (KEY_RIGHT);
		}

		case VK_SPACE:
		{
			return (KEY_SPACE);
		}

		case VK_RETURN:
		{
			return (KEY_ENTER);
		}

		case VK_ESCAPE:
		{
			return (KEY_ESCAPE);
		}

		case VK_TAB:
		{
			return (KEY_TAB);
		}

		case VK_BACK:
		{
			return (KEY_BACKSPACE);
		}

		case VK_SHIFT:
		{
			return (KEY_SHIFT);
		}

		case VK_CONTROL:
		{
			return (KEY_CONTROL);
		}

		case VK_MENU:
		{
			return (KEY_ALT);
		}
	}

	return (KEY_NONE);
}

static void Win32InputSetRumble(Win32Input* input, real32 low, real32 high)
{
	if(input->Gamepad && ((input->RumbleLow != low) || (input->RumbleHigh != high)))
	{
		GameInputRumbleParams rumbleParams = {};
		rumbleParams.lowFrequency = low;
		rumbleParams.highFrequency = high;
		input->Gamepad->SetRumbleState(&rumbleParams);

		input->RumbleLow = low;
		input->RumbleHigh = high;
	}
}

static void Win32InputReset(Input* gameInput)
{
	for(uint8 key = 0; key < KEY_COUNT; ++key)
	{
		gameInput->Keyboard.Keys[key].HalfTransitionCount = 0;
	}

	for(uint8 gamepadButton = 0; gamepadButton < GAMEPAD_BUTTON_COUNT; ++gamepadButton)
	{
		gameInput->Gamepad.Buttons[gamepadButton].HalfTransitionCount = 0;
	}

	for(uint8 mouseButton = 0; mouseButton < MOUSE_BUTTON_COUNT; ++mouseButton)
	{
		gameInput->Mouse.Buttons[mouseButton].HalfTransitionCount = 0;
	}
	gameInput->Mouse.Wheel = 0.0f;
	gameInput->Mouse.Delta = {};
}

static void Win32InputReleaseGamepad(InputGamepad* gamepad)
{
	for(uint8 gamepadButton = 0; gamepadButton < GAMEPAD_BUTTON_COUNT; ++gamepadButton)
	{
		Win32InputProcess(&gamepad->Buttons[gamepadButton], false);
	}

	gamepad->LeftThumbstick = {};
	gamepad->RightThumbstick = {};
	gamepad->LeftTrigger = 0.0f;
	gamepad->RightTrigger = 0.0f;
}

static void Win32InputRelease(Input* gameInput)
{
	for(uint8 key = 0; key < KEY_COUNT; ++key)
	{
		Win32InputProcess(&gameInput->Keyboard.Keys[key], false);
	}

	Win32InputReleaseGamepad(&gameInput->Gamepad);

	for(uint8 mouseButton = 0; mouseButton < MOUSE_BUTTON_COUNT; ++mouseButton)
	{
		Win32InputProcess(&gameInput->Mouse.Buttons[mouseButton], false);
	}
	gameInput->Mouse.Wheel = 0.0f;
	gameInput->Mouse.Delta = {};
	ReleaseCapture();
}

static void Win32InputPollGamepad(Win32Input* input, Input* gameInput)
{
	if(input->GameInput)
	{
		IGameInputReading* reading;
		if(SUCCEEDED(
			   input->GameInput->GetCurrentReading(GameInputKindGamepad, input->Gamepad, &reading)))
		{
			if(!input->Gamepad)
			{
				reading->GetDevice(&input->Gamepad);
			}

			GameInputGamepadState state = {};
			reading->GetGamepadState(&state);
			reading->Release();

			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_DPAD_UP],
							  ((state.buttons & GameInputGamepadDPadUp) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_DPAD_DOWN],
							  ((state.buttons & GameInputGamepadDPadDown) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_DPAD_LEFT],
							  ((state.buttons & GameInputGamepadDPadLeft) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_DPAD_RIGHT],
							  ((state.buttons & GameInputGamepadDPadRight) != 0));

			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_A],
							  ((state.buttons & GameInputGamepadA) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_B],
							  ((state.buttons & GameInputGamepadB) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_X],
							  ((state.buttons & GameInputGamepadX) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_Y],
							  ((state.buttons & GameInputGamepadY) != 0));

			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_MENU],
							  ((state.buttons & GameInputGamepadMenu) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_VIEW],
							  ((state.buttons & GameInputGamepadView) != 0));

			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_LEFT_SHOULDER],
							  ((state.buttons & GameInputGamepadLeftShoulder) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_RIGHT_SHOULDER],
							  ((state.buttons & GameInputGamepadRightShoulder) != 0));

			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_LEFT_THUMBSTICK],
							  ((state.buttons & GameInputGamepadLeftThumbstick) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_RIGHT_THUMBSTICK],
							  ((state.buttons & GameInputGamepadRightThumbstick) != 0));

			gameInput->Gamepad.LeftThumbstick.X = state.leftThumbstickX;
			gameInput->Gamepad.LeftThumbstick.Y = state.leftThumbstickY;
			gameInput->Gamepad.RightThumbstick.X = state.rightThumbstickX;
			gameInput->Gamepad.RightThumbstick.Y = state.rightThumbstickY;
			gameInput->Gamepad.LeftTrigger = state.leftTrigger;
			gameInput->Gamepad.RightTrigger = state.rightTrigger;
		}
		else
		{
			// NOTE(saeb): The gamepad isn't or no longer connected.
			if(input->Gamepad)
			{
				input->Gamepad->Release();
				input->Gamepad = nullptr;

				Win32InputReleaseGamepad(&gameInput->Gamepad);
				input->RumbleLow = 0.0f;
				input->RumbleHigh = 0.0f;
			}
		}
	}
}

static void* Win32GetOpenGLFunction(Win32Renderer* renderer, const char* funcName)
{
	void* func = (void*)wglGetProcAddress(funcName);
	if(!func || ((iaddress)func == 1) || ((iaddress)func == 2) || ((iaddress)func == 3) ||
	   ((iaddress)func == -1))
	{
		if(!renderer->GLModule)
		{
			renderer->GLModule =
				LoadLibraryExA("Opengl32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
			if(!renderer->GLModule)
			{
				return (nullptr);
			}
		}

		func = (void*)GetProcAddress(renderer->GLModule, funcName);
	}

	return (func);
}

#define AG_OPENGL_FUNCTIONS_CHECK(renderer)                                                        \
	(renderer->GLFunctions.glClearBufferfv && renderer->GLFunctions.glClearBufferfi &&             \
	 renderer->GLFunctions.glCreateVertexArrays && renderer->GLFunctions.glDeleteVertexArrays &&   \
	 renderer->GLFunctions.glBindVertexArray && renderer->GLFunctions.glCreateBuffers &&           \
	 renderer->GLFunctions.glDeleteBuffers && renderer->GLFunctions.glNamedBufferStorage &&        \
	 renderer->GLFunctions.glNamedBufferSubData &&                                                 \
	 renderer->GLFunctions.glVertexArrayVertexBuffer &&                                            \
	 renderer->GLFunctions.glVertexArrayAttribFormat &&                                            \
	 renderer->GLFunctions.glVertexArrayAttribBinding &&                                           \
	 renderer->GLFunctions.glEnableVertexArrayAttrib && renderer->GLFunctions.glCreateShader &&    \
	 renderer->GLFunctions.glDeleteShader && renderer->GLFunctions.glShaderSource &&               \
	 renderer->GLFunctions.glCompileShader && renderer->GLFunctions.glAttachShader &&              \
	 renderer->GLFunctions.glGetShaderiv && renderer->GLFunctions.glGetShaderInfoLog &&            \
	 renderer->GLFunctions.glCreateProgram && renderer->GLFunctions.glDeleteProgram &&             \
	 renderer->GLFunctions.glLinkProgram && renderer->GLFunctions.glUseProgram &&                  \
	 renderer->GLFunctions.glGetProgramiv && renderer->GLFunctions.glGetProgramInfoLog &&          \
	 renderer->GLFunctions.glCreateTextures && renderer->GLFunctions.glTextureStorage2D &&         \
	 renderer->GLFunctions.glTextureSubImage2D &&                                                  \
	 renderer->GLFunctions.glProgramUniformMatrix4fv &&                                            \
	 renderer->GLFunctions.glProgramUniform1f && renderer->GLFunctions.glProgramUniform1i &&       \
	 renderer->GLFunctions.glDrawArrays && renderer->GLFunctions.glViewport &&                     \
	 renderer->GLFunctions.glEnable && renderer->GLFunctions.glDebugMessageCallback &&             \
	 renderer->GLFunctions.glBlendFunc && renderer->GLFunctions.glPointSize)

static bool Win32LoadOpenGLFunctions(Win32Renderer* renderer)
{
	renderer->GLFunctions.glClearBufferfv =
		(PFNGLCLEARBUFFERFVPROC)Win32GetOpenGLFunction(renderer, "glClearBufferfv");
	renderer->GLFunctions.glClearBufferfi =
		(PFNGLCLEARBUFFERFIPROC)Win32GetOpenGLFunction(renderer, "glClearBufferfi");
	renderer->GLFunctions.glCreateVertexArrays =
		(PFNGLCREATEVERTEXARRAYSPROC)Win32GetOpenGLFunction(renderer, "glCreateVertexArrays");
	renderer->GLFunctions.glDeleteVertexArrays =
		(PFNGLDELETEVERTEXARRAYSPROC)Win32GetOpenGLFunction(renderer, "glDeleteVertexArrays");
	renderer->GLFunctions.glBindVertexArray =
		(PFNGLBINDVERTEXARRAYPROC)Win32GetOpenGLFunction(renderer, "glBindVertexArray");
	renderer->GLFunctions.glCreateBuffers =
		(PFNGLCREATEBUFFERSPROC)Win32GetOpenGLFunction(renderer, "glCreateBuffers");
	renderer->GLFunctions.glDeleteBuffers =
		(PFNGLDELETEBUFFERSPROC)Win32GetOpenGLFunction(renderer, "glDeleteBuffers");
	renderer->GLFunctions.glNamedBufferStorage =
		(PFNGLNAMEDBUFFERSTORAGEPROC)Win32GetOpenGLFunction(renderer, "glNamedBufferStorage");
	renderer->GLFunctions.glNamedBufferSubData =
		(PFNGLNAMEDBUFFERSUBDATAPROC)Win32GetOpenGLFunction(renderer, "glNamedBufferSubData");
	renderer->GLFunctions.glVertexArrayVertexBuffer =
		(PFNGLVERTEXARRAYVERTEXBUFFERPROC)Win32GetOpenGLFunction(renderer,
																 "glVertexArrayVertexBuffer");
	renderer->GLFunctions.glVertexArrayAttribFormat =
		(PFNGLVERTEXARRAYATTRIBFORMATPROC)Win32GetOpenGLFunction(renderer,
																 "glVertexArrayAttribFormat");
	renderer->GLFunctions.glVertexArrayAttribBinding =
		(PFNGLVERTEXARRAYATTRIBBINDINGPROC)Win32GetOpenGLFunction(renderer,
																  "glVertexArrayAttribBinding");
	renderer->GLFunctions.glEnableVertexArrayAttrib =
		(PFNGLENABLEVERTEXARRAYATTRIBPROC)Win32GetOpenGLFunction(renderer,
																 "glEnableVertexArrayAttrib");
	renderer->GLFunctions.glCreateShader =
		(PFNGLCREATESHADERPROC)Win32GetOpenGLFunction(renderer, "glCreateShader");
	renderer->GLFunctions.glDeleteShader =
		(PFNGLDELETESHADERPROC)Win32GetOpenGLFunction(renderer, "glDeleteShader");
	renderer->GLFunctions.glShaderSource =
		(PFNGLSHADERSOURCEPROC)Win32GetOpenGLFunction(renderer, "glShaderSource");
	renderer->GLFunctions.glCompileShader =
		(PFNGLCOMPILESHADERPROC)Win32GetOpenGLFunction(renderer, "glCompileShader");
	renderer->GLFunctions.glAttachShader =
		(PFNGLATTACHSHADERPROC)Win32GetOpenGLFunction(renderer, "glAttachShader");
	renderer->GLFunctions.glGetShaderiv =
		(PFNGLGETSHADERIVPROC)Win32GetOpenGLFunction(renderer, "glGetShaderiv");
	renderer->GLFunctions.glGetShaderInfoLog =
		(PFNGLGETSHADERINFOLOGPROC)Win32GetOpenGLFunction(renderer, "glGetShaderInfoLog");
	renderer->GLFunctions.glCreateProgram =
		(PFNGLCREATEPROGRAMPROC)Win32GetOpenGLFunction(renderer, "glCreateProgram");
	renderer->GLFunctions.glDeleteProgram =
		(PFNGLDELETEPROGRAMPROC)Win32GetOpenGLFunction(renderer, "glDeleteProgram");
	renderer->GLFunctions.glLinkProgram =
		(PFNGLLINKPROGRAMPROC)Win32GetOpenGLFunction(renderer, "glLinkProgram");
	renderer->GLFunctions.glUseProgram =
		(PFNGLUSEPROGRAMPROC)Win32GetOpenGLFunction(renderer, "glUseProgram");
	renderer->GLFunctions.glGetProgramiv =
		(PFNGLGETPROGRAMIVPROC)Win32GetOpenGLFunction(renderer, "glGetProgramiv");
	renderer->GLFunctions.glGetProgramInfoLog =
		(PFNGLGETPROGRAMINFOLOGPROC)Win32GetOpenGLFunction(renderer, "glGetProgramInfoLog");
	renderer->GLFunctions.glCreateTextures =
		(PFNGLCREATETEXTURESPROC)Win32GetOpenGLFunction(renderer, "glCreateTextures");
	renderer->GLFunctions.glTextureStorage2D =
		(PFNGLTEXTURESTORAGE2DPROC)Win32GetOpenGLFunction(renderer, "glTextureStorage2D");
	renderer->GLFunctions.glTextureSubImage2D =
		(PFNGLTEXTURESUBIMAGE2DPROC)Win32GetOpenGLFunction(renderer, "glTextureSubImage2D");
	renderer->GLFunctions.glProgramUniformMatrix4fv =
		(PFNGLPROGRAMUNIFORMMATRIX4FVPROC)Win32GetOpenGLFunction(renderer,
																 "glProgramUniformMatrix4fv");
	renderer->GLFunctions.glProgramUniform1f =
		(PFNGLPROGRAMUNIFORM1FPROC)Win32GetOpenGLFunction(renderer, "glProgramUniform1f");
	renderer->GLFunctions.glProgramUniform1i =
		(PFNGLPROGRAMUNIFORM1IPROC)Win32GetOpenGLFunction(renderer, "glProgramUniform1i");
	renderer->GLFunctions.glDrawArrays =
		(PFNGLDRAWARRAYSPROC)Win32GetOpenGLFunction(renderer, "glDrawArrays");
	renderer->GLFunctions.glViewport =
		(PFNGLVIEWPORTPROC)Win32GetOpenGLFunction(renderer, "glViewport");
	renderer->GLFunctions.glEnable = (PFNGLENABLEPROC)Win32GetOpenGLFunction(renderer, "glEnable");
	renderer->GLFunctions.glDebugMessageCallback =
		(PFNGLDEBUGMESSAGECALLBACKPROC)Win32GetOpenGLFunction(renderer, "glDebugMessageCallback");
	renderer->GLFunctions.glBlendFunc =
		(PFNGLBLENDFUNCPROC)Win32GetOpenGLFunction(renderer, "glBlendFunc");
	renderer->GLFunctions.glPointSize =
		(PFNGLPOINTSIZEPROC)Win32GetOpenGLFunction(renderer, "glPointSize");

	return (AG_OPENGL_FUNCTIONS_CHECK(renderer));
}

#if AG_DEBUG
static void APIENTRY Win32OpenGLDebugCallback(GLenum, GLenum, GLuint, GLenum severity, GLsizei,
											  const GLchar* message, const void*)
{
	if(severity != GL_DEBUG_SEVERITY_NOTIFICATION)
	{
		OutputDebugStringA("[Afterglow] OpenGL: ");
		OutputDebugStringA(message);
		OutputDebugStringA("\n");
	}
}
#endif

static bool Win32CreateOpenGLContext(Win32Window* window, Win32Renderer* renderer,
									 HWND windowHandle)
{
	PIXELFORMATDESCRIPTOR desiredPixelFormat = {};
	desiredPixelFormat.nSize = sizeof(PIXELFORMATDESCRIPTOR);
	desiredPixelFormat.nVersion = 1;
	desiredPixelFormat.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
	desiredPixelFormat.iPixelType = PFD_TYPE_RGBA;
	desiredPixelFormat.cColorBits = 24;
	desiredPixelFormat.cAlphaBits = 8;
	desiredPixelFormat.cDepthBits = 24;
	desiredPixelFormat.cStencilBits = 8;

	window->DeviceContext = GetDC(windowHandle);
	if(!window->DeviceContext)
	{
		return (false);
	}

	int32 supportedPixelFormatIndex = ChoosePixelFormat(window->DeviceContext, &desiredPixelFormat);

	{
		PIXELFORMATDESCRIPTOR supportedPixelFormat = {};
		DescribePixelFormat(window->DeviceContext, supportedPixelFormatIndex,
							sizeof(supportedPixelFormat), &supportedPixelFormat);
	}

	if(!SetPixelFormat(window->DeviceContext, supportedPixelFormatIndex, &desiredPixelFormat))
	{
		return (false);
	}

	HGLRC dummyOpenGLContext = wglCreateContext(window->DeviceContext);
	if(!wglMakeCurrent(window->DeviceContext, dummyOpenGLContext))
	{
		return (false);
	}

	PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB =
		(PFNWGLCREATECONTEXTATTRIBSARBPROC)Win32GetOpenGLFunction(renderer,
																  "wglCreateContextAttribsARB");

	wglMakeCurrent(window->DeviceContext, nullptr);
	wglDeleteContext(dummyOpenGLContext);

	if(!wglCreateContextAttribsARB)
	{
		return (false);
	}

	// clang-format off
	const int32 contextAttributes[] =
	{
		WGL_CONTEXT_MAJOR_VERSION_ARB, 4,
		WGL_CONTEXT_MINOR_VERSION_ARB, 5,
		WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
#if AG_DEBUG
		WGL_CONTEXT_FLAGS_ARB, (WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB | WGL_CONTEXT_DEBUG_BIT_ARB),
#elif AG_RELEASE
		WGL_CONTEXT_FLAGS_ARB, WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB,
#endif
		0
	};
	// clang-format on

	window->OpenGLContext =
		wglCreateContextAttribsARB(window->DeviceContext, nullptr, contextAttributes);
	if(!wglMakeCurrent(window->DeviceContext, window->OpenGLContext))
	{
		return (false);
	}

	PFNWGLSWAPINTERVALEXTPROC wglSwapIntervalEXT =
		(PFNWGLSWAPINTERVALEXTPROC)Win32GetOpenGLFunction(renderer, "wglSwapIntervalEXT");
	if(wglSwapIntervalEXT)
	{
		wglSwapIntervalEXT(1);
	}

	if(!Win32LoadOpenGLFunctions(renderer))
	{
		return (false);
	}

#if AG_DEBUG
	renderer->GLFunctions.glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
	renderer->GLFunctions.glDebugMessageCallback(Win32OpenGLDebugCallback, nullptr);
#endif

	return (true);
}

static bool Win32ReadFile(const char* path, char* buffer, int32 size)
{
	HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
							  FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
	if(file == INVALID_HANDLE_VALUE)
	{
		return (false);
	}

	LARGE_INTEGER fileSize = {};
	if(!GetFileSizeEx(file, &fileSize))
	{
		CloseHandle(file);
		return (false);
	}

	if(fileSize.QuadPart < 0 || fileSize.QuadPart >= size)
	{
		CloseHandle(file);
		return (false);
	}

	DWORD bytesRead = 0;
	if(!ReadFile(file, buffer, (DWORD)fileSize.QuadPart, &bytesRead, nullptr) ||
	   bytesRead != fileSize.QuadPart)
	{
		CloseHandle(file);
		return (false);
	}

	CloseHandle(file);
	buffer[bytesRead] = '\0';

	return (true);
}

static GLuint Win32OpenGLCompileShader(Win32Renderer* renderer, GLenum type, const char* source)
{
	GLuint shader = renderer->GLFunctions.glCreateShader(type);
	renderer->GLFunctions.glShaderSource(shader, 1, &source, nullptr);
	renderer->GLFunctions.glCompileShader(shader);

	GLint compileStatus = 0;
	renderer->GLFunctions.glGetShaderiv(shader, GL_COMPILE_STATUS, &compileStatus);
	if(!compileStatus)
	{
		char log[1024] = {};
		renderer->GLFunctions.glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
		OutputDebugStringA("[Afterglow] OpenGL: Shader failed to compile:\n");
		OutputDebugStringA(log);

		renderer->GLFunctions.glDeleteShader(shader);
		return (0);
	}

	return (shader);
}

static bool Win32CreateRenderer(Win32Renderer* renderer, Win32Window* window,
								PlatformMemory* platformMemory)
{
	renderer->GLFunctions.glCreateBuffers(1, &renderer->Buffer);
	if(renderer->Buffer == 0)
	{
		return (false);
	}

	renderer->GLFunctions.glNamedBufferStorage(
		renderer->Buffer,
		((AG_RENDERER_POINTS_BUFFER_MAX_VERTICES + AG_RENDERER_LINES_BUFFER_MAX_VERTICES +
		  AG_RENDERER_QUADS_BUFFER_MAX_VERTICES) *
		 sizeof(RendererVertex)),
		nullptr, GL_DYNAMIC_STORAGE_BIT);

	renderer->GLFunctions.glCreateVertexArrays(1, &renderer->VertexArray);
	if(renderer->VertexArray == 0)
	{
		return (false);
	}

	renderer->GLFunctions.glVertexArrayVertexBuffer(renderer->VertexArray, 0, renderer->Buffer, 0,
													sizeof(RendererVertex));

	renderer->GLFunctions.glVertexArrayAttribFormat(renderer->VertexArray, 0, 2, GL_FLOAT, GL_FALSE,
													offsetof(RendererVertex, Position));
	renderer->GLFunctions.glVertexArrayAttribBinding(renderer->VertexArray, 0, 0);
	renderer->GLFunctions.glEnableVertexArrayAttrib(renderer->VertexArray, 0);

	renderer->GLFunctions.glVertexArrayAttribFormat(renderer->VertexArray, 1, 4, GL_FLOAT, GL_FALSE,
													offsetof(RendererVertex, Color));
	renderer->GLFunctions.glVertexArrayAttribBinding(renderer->VertexArray, 1, 0);
	renderer->GLFunctions.glEnableVertexArrayAttrib(renderer->VertexArray, 1);

	MemorySnapshot shadersMemory = SnapshotMemory(platformMemory);
	char* vertexShaderSourceBuffer = (char*)PushMemory(platformMemory, 512, alignof(char));
	char* fragmentShaderSourceBuffer = (char*)PushMemory(platformMemory, 512, alignof(char));

	if(!Win32ReadFile("C:/Dev/Afterglow/Data/Shaders/renderer_vertex.glsl",
					  vertexShaderSourceBuffer, 512) ||
	   !Win32ReadFile("C:/Dev/Afterglow/Data/Shaders/renderer_fragment.glsl",
					  fragmentShaderSourceBuffer, 512))
	{
		OutputDebugStringA(
			"[Afterglow] Failed to read the shader files. They may be missing or too big.\n");
		EndSnapshotMemory(&shadersMemory);
		return (false);
	}

	GLuint vertexShader =
		Win32OpenGLCompileShader(renderer, GL_VERTEX_SHADER, vertexShaderSourceBuffer);
	GLuint fragmentShader =
		Win32OpenGLCompileShader(renderer, GL_FRAGMENT_SHADER, fragmentShaderSourceBuffer);
	EndSnapshotMemory(&shadersMemory);

	if(!vertexShader || !fragmentShader)
	{
		renderer->GLFunctions.glDeleteShader(vertexShader);
		renderer->GLFunctions.glDeleteShader(fragmentShader);

		return (false);
	}

	renderer->ShaderProgram = renderer->GLFunctions.glCreateProgram();
	if(!renderer->ShaderProgram)
	{
		renderer->GLFunctions.glDeleteShader(vertexShader);
		renderer->GLFunctions.glDeleteShader(fragmentShader);

		return (false);
	}

	renderer->GLFunctions.glAttachShader(renderer->ShaderProgram, vertexShader);
	renderer->GLFunctions.glAttachShader(renderer->ShaderProgram, fragmentShader);
	renderer->GLFunctions.glLinkProgram(renderer->ShaderProgram);

	renderer->GLFunctions.glDeleteShader(vertexShader);
	renderer->GLFunctions.glDeleteShader(fragmentShader);

	GLint linkStatus = 0;
	renderer->GLFunctions.glGetProgramiv(renderer->ShaderProgram, GL_LINK_STATUS, &linkStatus);
	if(!linkStatus)
	{
		char log[1024] = {};
		renderer->GLFunctions.glGetProgramInfoLog(renderer->ShaderProgram, sizeof(log), nullptr,
												  log);
		OutputDebugStringA("[Afterglow] OpenGL: Shader program failed to link:\n");
		OutputDebugStringA(log);

		return (false);
	}

	renderer->ClearColor = { { { 0.25f, 0.2f, 0.2f, 1.0f } } };

	renderer->ViewProjectionMatrix = OrthographicMatrix(
		0.0f, 0.0f, (real32)window->ClientAreaHeight, (real32)window->ClientAreaWidth, 0.0f, 1.0f);
	renderer->GLFunctions.glProgramUniformMatrix4fv(renderer->ShaderProgram, 0, 1, GL_FALSE,
													renderer->ViewProjectionMatrix.Data);

	return (true);
}

static void Win32BeginRenderer(Win32Renderer* renderer)
{
	renderer->PointVertexCount = 0;
	renderer->LineVertexCount = 0;
	renderer->QuadVertexCount = 0;
	renderer->DrawCommandList.Count = 0;

	renderer->GLFunctions.glClearBufferfv(GL_COLOR, 0, renderer->ClearColor.Data);
	renderer->GLFunctions.glClearBufferfi(GL_DEPTH_STENCIL, 0, 1.0f, 0);
}

static void Win32EndRenderer(Win32Renderer* renderer, Win32Window* window)
{
	if(renderer->DrawCommandList.Count > 0)
	{
		for(uint16 i = 0; i < renderer->DrawCommandList.Count; ++i)
		{
			DrawCommand& command = renderer->DrawCommandList.Commands[i];
			switch(command.Primitive)
			{
				case DRAW_COMMAND_PRIMITIVE_POINT:
				{
					if(renderer->PointVertexCount + 1 > AG_RENDERER_POINTS_BUFFER_MAX_VERTICES)
					{
						break;
					}

					RendererVertex vertex;
					vertex.Position = command.Data.Point.Position;
					vertex.Color = command.Data.Point.Color;

					renderer->PointVertices[renderer->PointVertexCount++] = vertex;

					break;
				}

				case DRAW_COMMAND_PRIMITIVE_LINE:
				{
					if(renderer->LineVertexCount + 2 > AG_RENDERER_LINES_BUFFER_MAX_VERTICES)
					{
						break;
					}

					RendererVertex vertices[2];
					vertices[0].Position = command.Data.Line.Positions[0];
					vertices[0].Color = command.Data.Line.Color;
					vertices[1].Position = command.Data.Line.Positions[1];
					vertices[1].Color = command.Data.Line.Color;

					for(uint8 j = 0; j < 2; ++j)
					{
						renderer->LineVertices[renderer->LineVertexCount++] = vertices[j];
					}

					break;
				}

				case DRAW_COMMAND_PRIMITIVE_QUAD:
				{
					if(renderer->QuadVertexCount + 6 > AG_RENDERER_QUADS_BUFFER_MAX_VERTICES)
					{
						break;
					}

					RendererVertex vertices[6];
					vertices[0].Position = command.Data.Quad.Positions[0];
					vertices[0].Color = command.Data.Quad.Color;
					vertices[1].Position = command.Data.Quad.Positions[1];
					vertices[1].Color = command.Data.Quad.Color;
					vertices[2].Position = command.Data.Quad.Positions[2];
					vertices[2].Color = command.Data.Quad.Color;
					vertices[3].Position = command.Data.Quad.Positions[3];
					vertices[3].Color = command.Data.Quad.Color;
					vertices[4].Position = command.Data.Quad.Positions[4];
					vertices[4].Color = command.Data.Quad.Color;
					vertices[5].Position = command.Data.Quad.Positions[5];
					vertices[5].Color = command.Data.Quad.Color;

					for(uint8 j = 0; j < 6; ++j)
					{
						renderer->QuadVertices[renderer->QuadVertexCount++] = vertices[j];
					}

					break;
				}
			}
		}

		if(renderer->PointVertexCount > 0)
		{
			renderer->GLFunctions.glNamedBufferSubData(
				renderer->Buffer, 0, renderer->PointVertexCount * sizeof(RendererVertex),
				renderer->PointVertices);
		}

		if(renderer->LineVertexCount > 0)
		{
			renderer->GLFunctions.glNamedBufferSubData(
				renderer->Buffer, renderer->PointVertexCount * sizeof(RendererVertex),
				renderer->LineVertexCount * sizeof(RendererVertex), renderer->LineVertices);
		}

		if(renderer->QuadVertexCount > 0)
		{
			renderer->GLFunctions.glNamedBufferSubData(
				renderer->Buffer,
				(renderer->PointVertexCount + renderer->LineVertexCount) * sizeof(RendererVertex),
				renderer->QuadVertexCount * sizeof(RendererVertex), renderer->QuadVertices);
		}

		renderer->GLFunctions.glBindVertexArray(renderer->VertexArray);
		renderer->GLFunctions.glUseProgram(renderer->ShaderProgram);
		renderer->GLFunctions.glEnable(GL_BLEND);
		renderer->GLFunctions.glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		renderer->GLFunctions.glPointSize(6.0f);

		if(renderer->QuadVertexCount > 0)
		{
			renderer->GLFunctions.glDrawArrays(
				GL_TRIANGLES, renderer->PointVertexCount + renderer->LineVertexCount,
				renderer->QuadVertexCount);
		}

		if(renderer->LineVertexCount > 0)
		{
			renderer->GLFunctions.glDrawArrays(GL_LINES, renderer->PointVertexCount,
											   renderer->LineVertexCount);
		}

		if(renderer->PointVertexCount > 0)
		{
			renderer->GLFunctions.glDrawArrays(GL_POINTS, 0, renderer->PointVertexCount);
		}
	}

	SwapBuffers(window->DeviceContext);
}

static void Win32ToggleFullscreen(Win32Window* window)
{
	DWORD style = (DWORD)GetWindowLongPtrA(window->Handle, GWL_STYLE);
	if(style & WS_OVERLAPPEDWINDOW)
	{
		MONITORINFO monitor = {};
		monitor.cbSize = sizeof(MONITORINFO);
		window->Placement.length = sizeof(WINDOWPLACEMENT);

		if(GetWindowPlacement(window->Handle, &window->Placement) &&
		   GetMonitorInfoA(MonitorFromWindow(window->Handle, MONITOR_DEFAULTTOPRIMARY), &monitor))
		{
			RECT rect = monitor.rcMonitor;
			SetWindowLongPtrA(window->Handle, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
			SetWindowPos(window->Handle, HWND_TOP, rect.left, rect.top, (rect.right - rect.left),
						 (rect.bottom - rect.top), SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
		}
	}
	else
	{
		SetWindowLongPtrA(window->Handle, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
		SetWindowPlacement(window->Handle, &window->Placement);
		SetWindowPos(window->Handle, nullptr, 0, 0, 0, 0,
					 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
	}
}

static void Win32SetCursorLock(Win32Window* window, bool lock)
{
	if(lock)
	{
		RECT rect;
		GetClientRect(window->Handle, &rect);
		MapWindowPoints(window->Handle, nullptr, (POINT*)&rect, 2);
		ClipCursor(&rect);

		if(!window->IsCursorLocked)
		{
			ShowCursor(FALSE);
		}
	}
	else if(window->IsCursorLocked)
	{
		ClipCursor(nullptr);
		ShowCursor(TRUE);
	}

	window->IsCursorLocked = lock;
}

static LRESULT CALLBACK Win32WindowProcedure(HWND windowHandle, UINT message, WPARAM wParam,
											 LPARAM lParam)
{
	switch(message)
	{
		case WM_CREATE:
		{
			if(!Win32CreateOpenGLContext(&Platform->Window, &Platform->Renderer, windowHandle))
			{
				return (-1);
			}

			Platform->Renderer.GLFunctions.glViewport(0, 0, Platform->Window.ClientAreaWidth,
													  Platform->Window.ClientAreaHeight);

			return (0);
		}

		case WM_CLOSE:
		{
			PostQuitMessage(0);

			return (0);
		}

		case WM_SIZE:
		{
			if((wParam != SIZE_MINIMIZED) && (Platform->Window.ClientAreaWidth != LOWORD(lParam) ||
											  Platform->Window.ClientAreaHeight != HIWORD(lParam)))
			{
				Platform->Window.ClientAreaWidth = LOWORD(lParam);
				Platform->Window.ClientAreaHeight = HIWORD(lParam);

				Platform->Renderer.GLFunctions.glViewport(0, 0, Platform->Window.ClientAreaWidth,
														  Platform->Window.ClientAreaHeight);
				Platform->Renderer.ViewProjectionMatrix =
					OrthographicMatrix(0.0f, 0.0f, (real32)Platform->Window.ClientAreaHeight,
									   (real32)Platform->Window.ClientAreaWidth, 0.0f, 1.0f);
				Platform->Renderer.GLFunctions.glProgramUniformMatrix4fv(
					Platform->Renderer.ShaderProgram, 0, 1, GL_FALSE,
					Platform->Renderer.ViewProjectionMatrix.Data);
			}

			return (0);
		}

		case WM_KILLFOCUS:
		case WM_ENTERSIZEMOVE:
		{
			Platform->Window.ReleaseInput = true;
			Win32SetCursorLock(&Platform->Window, false);
			Win32InputSetRumble(&Platform->Input, 0.0f, 0.0f);

			return (0);
		}
	}

	return (DefWindowProcA(windowHandle, message, wParam, lParam));
}

static bool Win32CreateWindow(Win32Window* window, HINSTANCE instance, const char* title,
							  int32 width, int32 height)
{
	window->ClientAreaWidth = width;
	window->ClientAreaHeight = height;

	WNDCLASSEXA windowClass = {};
	windowClass.cbSize = sizeof(WNDCLASSEXA);
	windowClass.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
	windowClass.lpfnWndProc = Win32WindowProcedure;
	windowClass.hInstance = instance;
	windowClass.hCursor = LoadCursorA(nullptr, IDC_ARROW);
	windowClass.lpszClassName = "AfterglowWindowClass";

	if(!RegisterClassExA(&windowClass))
	{
		return (false);
	}

	RECT rect = {};
	rect.right = window->ClientAreaWidth;
	rect.bottom = window->ClientAreaHeight;

	DWORD style = WS_OVERLAPPEDWINDOW;

	AdjustWindowRect(&rect, style, FALSE);

	window->Handle = CreateWindowExA(0, "AfterglowWindowClass", title, style, CW_USEDEFAULT,
									 CW_USEDEFAULT, (rect.right - rect.left),
									 (rect.bottom - rect.top), nullptr, nullptr, instance, nullptr);
	if(!window->Handle)
	{
		return (false);
	}

	return (true);
}

static bool Win32CheckGameDLL(Win32Game* game)
{
	WIN32_FILE_ATTRIBUTE_DATA gameDLLFileData = {};
	if(!GetFileAttributesExA(game->DLLName, GetFileExInfoStandard, &gameDLLFileData))
	{
		return (false);
	}

	return (CompareFileTime(&game->LastWriteTime, &gameDLLFileData.ftLastWriteTime) != 0);
}

static void Win32LoadGame(Win32Game* game)
{
	WIN32_FILE_ATTRIBUTE_DATA gameDLLFileData = {};
	if(!GetFileAttributesExA(game->DLLName, GetFileExInfoStandard, &gameDLLFileData))
	{
		return;
	}
	game->LastWriteTime = gameDLLFileData.ftLastWriteTime;

	CopyFileA(game->DLLName, game->DLLTempName, FALSE);

	game->Module = LoadLibraryA(game->DLLTempName);
	if(game->Module)
	{
		game->GameUpdate = (GameUpdateFunc*)GetProcAddress(game->Module, "GameUpdate");
		game->GameRender = (GameRenderFunc*)GetProcAddress(game->Module, "GameRender");
	}
}

static void Win32UnloadGame(Win32Game* game)
{
	if(game->Module)
	{
		FreeLibrary(game->Module);
		game->Module = nullptr;
	}

	game->GameUpdate = GameUpdateStub;
	game->GameRender = GameRenderStub;
}

static void Win32ProcessPendingMessages(Win32Window* window, Input* gameInput)
{
	MSG message;
	while(PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE))
	{
		switch(message.message)
		{
			case WM_QUIT:
			{
				window->IsRunning = false;
				break;
			}

			case WM_SYSKEYUP:
			case WM_SYSKEYDOWN:
			case WM_KEYDOWN:
			case WM_KEYUP:
			{
				uint32 virtualKey = (uint32)message.wParam;
				Key key = Win32InputTranslateKey(virtualKey);

				if(key != KEY_NONE)
				{
					bool isDown = (message.lParam & (1u << 31)) == 0;
					Win32InputProcess(&gameInput->Keyboard.Keys[key], isDown);
				}

				bool altKeyWasDown = (message.lParam & (1 << 29)) != 0;
				if((virtualKey == VK_F4) && altKeyWasDown)
				{
					window->IsRunning = false;
					break;
				}

				bool wasDown = (message.lParam & (1 << 30)) != 0;
				if(virtualKey == VK_F11 && !wasDown)
				{
					Win32ToggleFullscreen(window);
				}

				break;
			}

			case WM_MOUSEMOVE:
			{
				gameInput->Mouse.Position.X = (real32)(int16)LOWORD(message.lParam);
				gameInput->Mouse.Position.Y = (real32)(int16)HIWORD(message.lParam);

				break;
			}

			case WM_LBUTTONDOWN:
			case WM_LBUTTONUP:
			{
				Win32InputProcessMouseButton(window->Handle, &gameInput->Mouse, MOUSE_BUTTON_LEFT,
											 (message.message == WM_LBUTTONDOWN));

				break;
			}

			case WM_RBUTTONDOWN:
			case WM_RBUTTONUP:
			{
				Win32InputProcessMouseButton(window->Handle, &gameInput->Mouse, MOUSE_BUTTON_RIGHT,
											 (message.message == WM_RBUTTONDOWN));

				break;
			}

			case WM_MBUTTONDOWN:
			case WM_MBUTTONUP:
			{
				Win32InputProcessMouseButton(window->Handle, &gameInput->Mouse, MOUSE_BUTTON_MIDDLE,
											 (message.message == WM_MBUTTONDOWN));

				break;
			}

			case WM_MOUSEWHEEL:
			{
				gameInput->Mouse.Wheel +=
					(real32)GET_WHEEL_DELTA_WPARAM(message.wParam) / (real32)WHEEL_DELTA;

				break;
			}

			case WM_INPUT:
			{
				RAWINPUT raw = {};
				UINT size = sizeof(RAWINPUT);
				if((GetRawInputData((HRAWINPUT)message.lParam, RID_INPUT, &raw, &size,
									sizeof(RAWINPUTHEADER)) != (UINT)-1) &&
				   (raw.header.dwType == RIM_TYPEMOUSE) &&
				   ((raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) == 0))
				{
					gameInput->Mouse.Delta.X += (real32)raw.data.mouse.lLastX;
					gameInput->Mouse.Delta.Y += (real32)raw.data.mouse.lLastY;
				}

				DispatchMessageA(&message);

				break;
			}

			default:
			{
				TranslateMessage(&message);
				DispatchMessageA(&message);

				break;
			}
		}
	}
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, PSTR, int)
{
	LPVOID memoryBaseAddress =
		VirtualAlloc(0, AG_GIGABYTES(1), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	if(!memoryBaseAddress)
	{
		MessageBoxA(nullptr, "You need at least 1GB of RAM to run this game.", "Afterglow",
					MB_TOPMOST | MB_OK | MB_ICONERROR);
		return (-1);
	}

	PlatformMemory platformMemory;
	GameMemory gameMemory;
	InitializeMemory(&platformMemory, memoryBaseAddress, AG_MEGABYTES(16));
	InitializeMemory(&gameMemory, (void*)((uaddress)memoryBaseAddress + platformMemory.Size),
					 AG_MEGABYTES(1008));

	Platform =
		(Win32Platform*)PushMemory(&platformMemory, sizeof(Win32Platform), alignof(Win32Platform));

	Platform->Game.DLLName = "AfterglowGame.dll";
	Platform->Game.DLLTempName = "AfterglowGameTemp.dll";

	Win32InitGameInput(&Platform->Input);

	QueryPerformanceFrequency(&Platform->PerformanceCounter.Frequency);

	if(!Win32CreateWindow(&Platform->Window, instance, "Afterglow", 1280, 720) ||
	   !Win32CreateRenderer(&Platform->Renderer, &Platform->Window, &platformMemory))
	{
		MessageBoxA(nullptr,
					"Failed to start the renderer. Make sure your graphics driver is up to date "
					"and supports OpenGL 4.5.",
					"Afterglow", MB_TOPMOST | MB_OK | MB_ICONERROR);
		return (-1);
	}

	Win32InitRawInput(Platform->Window.Handle);

	Win32ToggleFullscreen(&Platform->Window);
	ShowWindow(Platform->Window.Handle, SW_SHOW);
	Platform->Window.IsRunning = true;

	Input gameInput = {};
	while(Platform->Window.IsRunning)
	{
		Win32InputReset(&gameInput);

		Win32ProcessPendingMessages(&Platform->Window, &gameInput);
		gameInput.WindowClientArea.X = (real32)Platform->Window.ClientAreaWidth;
		gameInput.WindowClientArea.Y = (real32)Platform->Window.ClientAreaHeight;

		if(Platform->Window.ReleaseInput)
		{
			Win32InputRelease(&gameInput);
			Platform->Window.ReleaseInput = false;
		}
		else if(GetFocus() == Platform->Window.Handle)
		{
			Win32InputPollGamepad(&Platform->Input, &gameInput);
		}

		if(Win32CheckGameDLL(&Platform->Game))
		{
			Win32UnloadGame(&Platform->Game);
			Win32LoadGame(&Platform->Game);
		}

		Output output = {};
		Platform->Game.GameUpdate(&gameMemory, &gameInput, &output);

		if(GetFocus() != Platform->Window.Handle)
		{
			output = {};
		}
		Win32SetCursorLock(&Platform->Window, output.LockCursor);
		Win32InputSetRumble(&Platform->Input, output.RumbleLow, output.RumbleHigh);

		Win32BeginRenderer(&Platform->Renderer);
		Platform->Game.GameRender(&gameMemory, &Platform->Renderer.DrawCommandList);
		Win32EndRenderer(&Platform->Renderer, &Platform->Window);
	}

	return (0);
}