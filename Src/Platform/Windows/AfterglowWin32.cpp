#include "Afterglow.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <Xinput.h>
#include "GL/glcorearb.h"
#include "GL/wglext.h"
#include "GL/glext.h"

#define AG_ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))

typedef void GameUpdateFunc(GameMemory*, GameInput*);
typedef void GameRenderFunc(GameMemory*, RendererDrawCommandList*);

static void GameUpdateStub(GameMemory* memory, GameInput* input)
{
	(void)memory;
	(void)input;
}

static void GameRenderStub(GameMemory* memory, RendererDrawCommandList* drawCommandList)
{
	(void)memory;
	(void)drawCommandList;
}

struct Win32Game
{
	const char* DLLName;
	const char* DLLTempName;
	FILETIME LastWriteTime;
	HMODULE Module;
	GameUpdateFunc* GameUpdate;
	GameRenderFunc* GameRender;
};

struct Win32Window
{
	HWND Handle;
	HDC DeviceContext;
	HGLRC OpenGLContext;
	int32 ClientAreaWidth;
	int32 ClientAreaHeight;
	bool32 IsRunning;
};

struct Win32PerformanceCounter
{
	LARGE_INTEGER Frequency;
};

typedef DWORD WINAPI XInputGetStateFunc(DWORD, XINPUT_STATE*);
typedef DWORD WINAPI XInputSetStateFunc(DWORD, XINPUT_VIBRATION*);

static DWORD WINAPI XInputGetStateStub(DWORD userIndex, XINPUT_STATE* state)
{
	(void)userIndex;
	(void)state;

	return (ERROR_DEVICE_NOT_CONNECTED);
}

static DWORD WINAPI XInputSetStateStub(DWORD userIndex, XINPUT_VIBRATION* vibration)
{
	(void)userIndex;
	(void)vibration;

	return (ERROR_DEVICE_NOT_CONNECTED);
}

static void Win32ProcessXInputButton(GameInputButtonState* oldButtonState,
									 GameInputButtonState* newButtonState, bool32 isDown)
{
	newButtonState->EndedDown = isDown;
	newButtonState->HalfTransitionCount = (oldButtonState->EndedDown != isDown) ? 1 : 0;
};

struct Win32Input
{
	XInputGetStateFunc* XInputGetStateDynamic;
	XInputSetStateFunc* XInputSetStateDynamic;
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
	PFNGLDELETEPROGRAMPROC glDeleteProgram;
	PFNGLCREATETEXTURESPROC glCreateTextures;
	PFNGLTEXTURESTORAGE2DPROC glTextureStorage2D;
	PFNGLTEXTURESUBIMAGE2DPROC glTextureSubImage2D;
	PFNGLPROGRAMUNIFORMMATRIX4FVPROC glProgramUniformMatrix4fv;
	PFNGLPROGRAMUNIFORM1FPROC glProgramUniform1f;
	PFNGLPROGRAMUNIFORM1IPROC glProgramUniform1i;
	PFNGLDRAWARRAYSPROC glDrawArrays;
	PFNGLVIEWPORTPROC glViewport;
};

struct RendererVertex
{
	Vector2 Position;
	Vector4 Color;
};

#define AG_RENDERER_MAX_BUFFER_VERTICES 16384
struct Win32Renderer
{
	HMODULE GLModule;
	OpenGLFunctions GLFunctions;

	GLuint VertexArray;
	GLuint Buffer;
	GLuint ShaderProgram;
	Vector4 ClearColor;
	Matrix4 ViewProjectionMatrix;

	RendererVertex PointVertices[AG_RENDERER_MAX_BUFFER_VERTICES];
	uint32 PointVertexCount;

	RendererVertex LineVertices[AG_RENDERER_MAX_BUFFER_VERTICES];
	uint32 LineVertexCount;

	RendererVertex TriangleVertices[AG_RENDERER_MAX_BUFFER_VERTICES];
	uint32 TriangleVertexCount;

	RendererDrawCommandList DrawCommandList;
};

struct Win32Platform
{
	Win32Game Game;
	Win32Window Window;
	Win32PerformanceCounter PerformanceCounter;
	Win32Input Input;
	Win32Renderer Renderer;
};
static Win32Platform* Platform;

static void Win32LoadXInput(Win32Input* input)
{
	HMODULE xinputModule = LoadLibraryA("XInput1_4.dll");
	if(!xinputModule)
	{
		xinputModule = LoadLibraryA("XInput1_3.dll");
		if(!xinputModule)
		{
			xinputModule = LoadLibraryA("XInput1_2.dll");
			if(!xinputModule)
			{
				xinputModule = LoadLibraryA("XInput1_1.dll");
				if(!xinputModule)
				{
					xinputModule = LoadLibraryA("XInput9_1_0.dll");
					if(!xinputModule)
					{
						input->XInputGetStateDynamic = XInputGetStateStub;
						input->XInputSetStateDynamic = XInputSetStateStub;
					}
				}
			}
		}
	}

	input->XInputGetStateDynamic =
		(XInputGetStateFunc*)GetProcAddress(xinputModule, "XInputGetState");
	input->XInputSetStateDynamic =
		(XInputSetStateFunc*)GetProcAddress(xinputModule, "XInputSetState");
}

static void* Win32GetOpenGLFunction(Win32Renderer* renderer, const char* name)
{
	void* funcAddress = (void*)wglGetProcAddress(name);
	if(!funcAddress || ((iaddress)funcAddress == 1) || ((iaddress)funcAddress == 2) ||
	   ((iaddress)funcAddress == 3) || ((iaddress)funcAddress == -1))
	{
		if(!renderer->GLModule)
		{
			renderer->GLModule = LoadLibraryA("Opengl32.dll");
			if(!renderer->GLModule)
			{
				// TODO(saeb): Handle.
				return (nullptr);
			}
		}

		funcAddress = (void*)GetProcAddress(renderer->GLModule, name);
	}

	return (funcAddress);
}

static void Win32LoadOpenGLFunctions(Win32Renderer* renderer)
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
}

static bool32 Win32CreateOpenGLContext(Win32Window* window, Win32Renderer* renderer,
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

	// clang-format off
	const int32 contextAttributes[] =
	{
		WGL_CONTEXT_MAJOR_VERSION_ARB, 4,
		WGL_CONTEXT_MINOR_VERSION_ARB, 5,
		WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
#if AG_DEBUG
		WGL_CONTEXT_FLAGS_ARB, (WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB | WGL_CONTEXT_DEBUG_BIT_ARB),
#elif AG_RELEASE
		WGL_CONTEXT_FLAGS_ARB, (WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB),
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

	Win32LoadOpenGLFunctions(renderer);

	return (true);
}

static bool32 Win32ReadFile(const char* path, char* buffer, int32 size)
{
	HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
							  FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
	if(!file)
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
		return (false);
	}

	CloseHandle(file);
	buffer[bytesRead] = '\0';

	return (true);
}

static bool32 Win32CreateRenderer(Win32Renderer* renderer, Win32Window* window,
								  PlatformMemory* platformMemory)
{
	renderer->GLFunctions.glCreateBuffers(1, &renderer->Buffer);
	if(renderer->Buffer == 0)
	{
		return (false);
	}

	renderer->GLFunctions.glNamedBufferStorage(
		renderer->Buffer, (3 * AG_RENDERER_MAX_BUFFER_VERTICES * sizeof(RendererVertex)), nullptr,
		GL_DYNAMIC_STORAGE_BIT);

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
		EndSnapshotMemory(&shadersMemory);
		return (false);
	}

	GLuint vertexShader = renderer->GLFunctions.glCreateShader(GL_VERTEX_SHADER);
	const char* vertexShaderSource = vertexShaderSourceBuffer;
	renderer->GLFunctions.glShaderSource(vertexShader, 1, &vertexShaderSource, nullptr);
	renderer->GLFunctions.glCompileShader(vertexShader);

	GLint compileStatus = 0;
	renderer->GLFunctions.glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &compileStatus);
	if(!compileStatus)
	{
		renderer->GLFunctions.glDeleteShader(vertexShader);
		EndSnapshotMemory(&shadersMemory);

		return (false);
	}

	GLuint fragmentShader = renderer->GLFunctions.glCreateShader(GL_FRAGMENT_SHADER);
	const char* fragmentShaderSource = fragmentShaderSourceBuffer;
	renderer->GLFunctions.glShaderSource(fragmentShader, 1, &fragmentShaderSource, nullptr);
	renderer->GLFunctions.glCompileShader(fragmentShader);

	renderer->GLFunctions.glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &compileStatus);
	if(!compileStatus)
	{
		renderer->GLFunctions.glDeleteShader(vertexShader);
		renderer->GLFunctions.glDeleteShader(fragmentShader);

		EndSnapshotMemory(&shadersMemory);
		return (false);
	}

	EndSnapshotMemory(&shadersMemory);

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

	renderer->ClearColor = { { { 0.25f, 0.2f, 0.2f, 1.0f } } };

	renderer->ViewProjectionMatrix = OrthographicMatrix(
		0.0f, (real32)window->ClientAreaWidth, (real32)window->ClientAreaHeight, 0.0f, 0.0f, 1.0f);
	renderer->GLFunctions.glProgramUniformMatrix4fv(renderer->ShaderProgram, 0, 1, GL_FALSE,
													renderer->ViewProjectionMatrix.Data);

	return (true);
};

static void Win32BeginRenderer(Win32Renderer* renderer)
{
	renderer->PointVertexCount = 0;
	renderer->LineVertexCount = 0;
	renderer->TriangleVertexCount = 0;
	renderer->DrawCommandList.Count = 0;

	renderer->GLFunctions.glClearBufferfv(GL_COLOR, 0, renderer->ClearColor.Data);
	renderer->GLFunctions.glClearBufferfi(GL_DEPTH_STENCIL, 0, 1.0f, 0);
}

static void Win32EndRenderer(Win32Renderer* renderer, Win32Window* window)
{
	if(renderer->DrawCommandList.Count > 0)
	{
		for(uint32 i = 0; i < renderer->DrawCommandList.Count; ++i)
		{
			RendererDrawCommand& command = renderer->DrawCommandList.Commands[i];
			switch(command.Primitive)
			{
				case RENDERER_DRAW_PRIMITIVE_POINT:
				{
					RendererVertex vertex = {};
					vertex.Position = command.Data.Point.Position;
					vertex.Color = command.Data.Point.Color;

					renderer->PointVertices[renderer->PointVertexCount++] = vertex;

					break;
				}
				case RENDERER_DRAW_PRIMITIVE_LINE:
				{
					RendererVertex vertices[2] = {};
					vertices[0].Position = command.Data.Line.Positions[0];
					vertices[0].Color = command.Data.Line.Color;
					vertices[1].Position = command.Data.Line.Positions[1];
					vertices[1].Color = command.Data.Line.Color;

					for(uint32 j = 0; j < 2; ++j)
					{
						renderer->LineVertices[renderer->LineVertexCount++] = vertices[j];
					}

					break;
				}
				case RENDERER_DRAW_PRIMITIVE_TRIANGLE:
				{
					RendererVertex vertices[3] = {};
					vertices[0].Position = command.Data.Triangle.Positions[0];
					vertices[0].Color = command.Data.Triangle.Color;
					vertices[1].Position = command.Data.Triangle.Positions[1];
					vertices[1].Color = command.Data.Triangle.Color;
					vertices[2].Position = command.Data.Triangle.Positions[2];
					vertices[2].Color = command.Data.Triangle.Color;

					for(uint32 j = 0; j < 3; ++j)
					{
						renderer->TriangleVertices[renderer->TriangleVertexCount++] = vertices[j];
					}

					break;
				}
				case RENDERER_DRAW_PRIMITIVE_QUAD:
				{
					RendererVertex vertices[6] = {};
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

					for(uint32 j = 0; j < 6; ++j)
					{
						renderer->TriangleVertices[renderer->TriangleVertexCount++] = vertices[j];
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

		if(renderer->TriangleVertexCount > 0)
		{
			renderer->GLFunctions.glNamedBufferSubData(
				renderer->Buffer,
				(renderer->PointVertexCount + renderer->LineVertexCount) * sizeof(RendererVertex),
				renderer->TriangleVertexCount * sizeof(RendererVertex), renderer->TriangleVertices);
		}

		renderer->GLFunctions.glBindVertexArray(renderer->VertexArray);
		renderer->GLFunctions.glUseProgram(renderer->ShaderProgram);

		if(renderer->PointVertexCount > 0)
		{
			renderer->GLFunctions.glDrawArrays(GL_POINTS, 0, renderer->PointVertexCount);
		}

		if(renderer->LineVertexCount > 0)
		{
			renderer->GLFunctions.glDrawArrays(GL_LINES, renderer->PointVertexCount,
											   renderer->LineVertexCount);
		}

		if(renderer->TriangleVertexCount > 0)
		{
			renderer->GLFunctions.glDrawArrays(
				GL_TRIANGLES, renderer->PointVertexCount + renderer->LineVertexCount,
				renderer->TriangleVertexCount);
		}
	}

	SwapBuffers(window->DeviceContext);
}

static LRESULT CALLBACK Win32WindowProcedure(HWND handle, UINT message, WPARAM wParam,
											 LPARAM lParam)
{
	switch(message)
	{
		case WM_CREATE:
		{
			if(!Win32CreateOpenGLContext(&Platform->Window, &Platform->Renderer, handle))
			{
				return (-1);
			}

			Platform->Renderer.GLFunctions.glViewport(0, 0, Platform->Window.ClientAreaWidth,
													  Platform->Window.ClientAreaHeight);
			ShowWindow(handle, SW_SHOW);
			Platform->Window.IsRunning = true;

			return (0);
		}

		case WM_CLOSE:
		{
			PostQuitMessage(0);
			return (0);
		}

		case WM_DESTROY:
		{
			PostQuitMessage(0);
			return (0);
		}

		case WM_SIZE:
		{
			if(Platform->Window.ClientAreaWidth != LOWORD(lParam) ||
			   Platform->Window.ClientAreaHeight != HIWORD(lParam))
			{
				Platform->Window.ClientAreaWidth = LOWORD(lParam);
				Platform->Window.ClientAreaHeight = HIWORD(lParam);

				Platform->Renderer.GLFunctions.glViewport(0, 0, Platform->Window.ClientAreaWidth,
														  Platform->Window.ClientAreaHeight);
				Platform->Renderer.ViewProjectionMatrix =
					OrthographicMatrix(0.0f, (real32)Platform->Window.ClientAreaWidth,
									   (real32)Platform->Window.ClientAreaHeight, 0.0f, 0.0f, 1.0f);
				Platform->Renderer.GLFunctions.glProgramUniformMatrix4fv(
					Platform->Renderer.ShaderProgram, 0, 1, GL_FALSE,
					Platform->Renderer.ViewProjectionMatrix.Data);
			}

			return (0);
		}
	}

	return (DefWindowProcA(handle, message, wParam, lParam));
}

static bool32 Win32CreateWindow(Win32Window* window, HINSTANCE instance, const char* title,
								int32 width, int32 height)
{
	window->ClientAreaWidth = width;
	window->ClientAreaHeight = height;

	WNDCLASSA windowClass = {};
	windowClass.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
	windowClass.lpfnWndProc = Win32WindowProcedure;
	windowClass.hInstance = instance;
	windowClass.hCursor = LoadCursorA(nullptr, IDC_ARROW);
	windowClass.lpszClassName = "AfterglowWindowClass";

	if(!RegisterClassA(&windowClass))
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

static bool32 Win32GameDLLChanged(Win32Game* game)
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

static void Win32ProcessPendingMessages(Win32Window* window, GameInput* input)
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
			};

			case WM_SYSKEYUP:
			case WM_SYSKEYDOWN:
			case WM_KEYDOWN:
			case WM_KEYUP:
			{
				uint32 virtualKey = (uint32)message.wParam;
				bool wasDown = (message.lParam & (1u << 30)) != 0;
				bool isDown = (message.lParam & (1u << 31)) == 0;

				if(isDown != wasDown)
				{
					switch(virtualKey)
					{
						case 'W':
						case VK_UP:
						{
							input->Controllers[0].MoveUp.EndedDown = isDown;
							++input->Controllers[0].MoveUp.HalfTransitionCount;

							break;
						};

						case 'S':
						case VK_DOWN:
						{
							input->Controllers[0].MoveDown.EndedDown = isDown;
							++input->Controllers[0].MoveDown.HalfTransitionCount;

							break;
						};

						case 'A':
						case VK_LEFT:
						{
							input->Controllers[0].MoveLeft.EndedDown = isDown;
							++input->Controllers[0].MoveLeft.HalfTransitionCount;

							break;
						};

						case 'D':
						case VK_RIGHT:
						{
							input->Controllers[0].MoveRight.EndedDown = isDown;
							++input->Controllers[0].MoveRight.HalfTransitionCount;

							break;
						};
					}
				}

				bool altKeyWasDown = (message.lParam & (1 << 29)) != 0;
				if(((virtualKey == VK_F4) && altKeyWasDown))
				{
					window->IsRunning = false;

					break;
				}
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

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previousInstance, PSTR commandLine,
				   int showCommand)
{
	(void)previousInstance;
	(void)commandLine;
	(void)showCommand;

	LPVOID memoryDesiredBaseAddress = 0;
#if AG_DEBUG
	memoryDesiredBaseAddress = (LPVOID)AG_TERABYTES(1);
#endif

	LPVOID memoryBaseAddress = VirtualAlloc(memoryDesiredBaseAddress, AG_GIGABYTES(1),
											MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	if(!memoryBaseAddress)
	{
		MessageBoxA(nullptr, "You need at least 1GB of RAM to run this game.", "Afterglow",
					MB_OK | MB_ICONERROR | MB_TOPMOST);
		return (-1);
	}

	PlatformMemory platformMemory;
	GameMemory gameMemory;
	InitializeMemory(&platformMemory, memoryBaseAddress, AG_MEGABYTES(16));
	InitializeMemory(&gameMemory, (void*)((uaddress)memoryBaseAddress + platformMemory.Size),
					 AG_MEGABYTES(1008));

	Platform =
		(Win32Platform*)PushMemory(&platformMemory, sizeof(Win32Platform), alignof(Win32Platform));
	if(!Platform)
	{
		return (-1);
	}

	if(!Win32CreateWindow(&Platform->Window, instance, "Afterglow", 1280, 720) ||
	   !QueryPerformanceFrequency(&Platform->PerformanceCounter.Frequency) ||
	   !Win32CreateRenderer(&Platform->Renderer, &Platform->Window, &platformMemory))
	{
		return (-1);
	}

	Platform->Game.DLLName = "AfterglowGame.dll";
	Platform->Game.DLLTempName = "AfterglowGameTemp.dll";
	Platform->Game.GameUpdate = GameUpdateStub;
	Platform->Game.GameRender = GameRenderStub;

	Win32LoadXInput(&Platform->Input);

	GameInput oldGameInput = {};

	while(Platform->Window.IsRunning)
	{
		GameInput newGameInput = oldGameInput;
		Win32ProcessPendingMessages(&Platform->Window, &newGameInput);

		if(!Platform->Window.IsRunning)
		{
			break;
		}

		if(Win32GameDLLChanged(&Platform->Game))
		{
			Win32UnloadGame(&Platform->Game);
			Win32LoadGame(&Platform->Game);
		}

		uint32 controllerCount = XUSER_MAX_COUNT;
		uint32 supportedControllerCount = (AG_ARRAY_COUNT(newGameInput.Controllers) - 1);
		if(controllerCount > supportedControllerCount)
		{
			controllerCount = supportedControllerCount;
		}

		for(DWORD controllerIndex = 0; controllerIndex < controllerCount; ++controllerIndex)
		{
			XINPUT_STATE controllerState;
			if(Platform->Input.XInputGetStateDynamic(controllerIndex, &controllerState) ==
			   ERROR_SUCCESS)
			{
				XINPUT_GAMEPAD* gamepad = &controllerState.Gamepad;
				GameInputController* oldController = &oldGameInput.Controllers[controllerIndex + 1];
				GameInputController* newController = &newGameInput.Controllers[controllerIndex + 1];

				Win32ProcessXInputButton(&oldController->MoveUp, &newController->MoveUp,
										 (gamepad->wButtons & XINPUT_GAMEPAD_DPAD_UP));
				Win32ProcessXInputButton(&oldController->MoveDown, &newController->MoveDown,
										 (gamepad->wButtons & XINPUT_GAMEPAD_DPAD_DOWN));
				Win32ProcessXInputButton(&oldController->MoveLeft, &newController->MoveLeft,
										 (gamepad->wButtons & XINPUT_GAMEPAD_DPAD_LEFT));
				Win32ProcessXInputButton(&oldController->MoveRight, &newController->MoveRight,
										 (gamepad->wButtons & XINPUT_GAMEPAD_DPAD_RIGHT));
			}
			else
			{
				// NOTE(saeb): Controller is not connected.
			}
		}

		Platform->Game.GameUpdate(&gameMemory, &newGameInput);

		Win32BeginRenderer(&Platform->Renderer);
		Platform->Game.GameRender(&gameMemory, &Platform->Renderer.DrawCommandList);
		Win32EndRenderer(&Platform->Renderer, &Platform->Window);

		oldGameInput = newGameInput;
	}

	return (0);
}