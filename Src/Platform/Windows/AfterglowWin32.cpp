#include "Afterglow.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <Xinput.h>
#include <gl/GL.h>
#include "GL/wglext.h"
#include "GL/glext.h"

#include "GLM/ext/matrix_float4x4.hpp"
#include "GLM/ext/matrix_transform.hpp"
#include "GLM/gtc/type_ptr.hpp"

#define AG_ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))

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

typedef void GameUpdateFunc(GameMemory* memory, GameInput* input);
typedef void GameRenderFunc(GameMemory* memory, RendererDrawCommandList* drawCommandList);

typedef DWORD WINAPI XInputGetStateFunc(DWORD userIndex, XINPUT_STATE* state);
typedef DWORD WINAPI XInputSetStateFunc(DWORD userIndex, XINPUT_VIBRATION* vibration);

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

static DWORD WINAPI XInputGetStateStub(DWORD userIndex, XINPUT_STATE* state)
{
	(void)userIndex;
	(void)state;

	return (0);
}

static DWORD WINAPI XInputSetStateStub(DWORD userIndex, XINPUT_VIBRATION* vibration)
{
	(void)userIndex;
	(void)vibration;

	return (0);
}

XInputGetStateFunc* XInputGetStateDynamic = XInputGetStateStub;
XInputSetStateFunc* XInputSetStateDynamic = XInputSetStateStub;
#define XInputGetState XInputGetStateDynamic
#define XInputSetState XInputSetStateDynamic

struct Win32Window
{
	HWND Handle;
	HDC DeviceContext;
	HGLRC OpenGLContext;
	int32 ClientAreaWidth;
	int32 ClientAreaHeight;
	bool32 IsRunning;
};

struct RendererVertex
{
	glm::vec2 Position;
	glm::vec4 Color;
};

#define AG_RENDERER_MAX_BUFFER_VERTICES 16384
struct Win32Renderer
{
	GLuint VertexArray;
	GLuint Buffer;
	GLuint ShaderProgram;
	glm::vec4 ClearColor;
	glm::mat4 ViewProjectionMatrix;

	RendererVertex PointVertices[AG_RENDERER_MAX_BUFFER_VERTICES];
	uint32 PointVertexCount;

	RendererVertex LineVertices[AG_RENDERER_MAX_BUFFER_VERTICES];
	uint32 LineVertexCount;

	RendererVertex TriangleVertices[AG_RENDERER_MAX_BUFFER_VERTICES];
	uint32 TriangleVertexCount;

	RendererDrawCommandList DrawCommandList;
};

struct Win32Game
{
	const char* DLLName;
	const char* DLLTempName;
	FILETIME LastWriteTime;
	HMODULE Module;
	GameUpdateFunc* GameUpdate;
	GameRenderFunc* GameRender;
};

struct Win32PerformanceCounter
{
	LARGE_INTEGER Frequency;
};

struct Win32Platform
{
	Win32Window Window;
	Win32Renderer Renderer;
	Win32PerformanceCounter PerformanceCounter;
	Win32Game Game;
};
static Win32Platform* Platform;

static void Win32LoadXInput()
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
						return;
					}
				}
			}
		}
	}

	XInputGetState = (XInputGetStateFunc*)GetProcAddress(xinputModule, "XInputGetState");
	XInputSetState = (XInputSetStateFunc*)GetProcAddress(xinputModule, "XInputSetState");
}

static void* Win32GetOpenGLFunction(const char* name)
{
	void* funcAddress = (void*)wglGetProcAddress(name);
	if(!funcAddress || (funcAddress == (void*)0x1) || (funcAddress == (void*)0x2) ||
	   (funcAddress == (void*)0x3) || (funcAddress == (void*)-1))
	{
		HMODULE openglModule = LoadLibraryA("Opengl32.dll");
		if(openglModule)
		{
			funcAddress = (void*)GetProcAddress(openglModule, name);
		}
	}

	return (funcAddress);
}

static void Win32LoadOpenGLFunctions()
{
	glClearBufferfv = (PFNGLCLEARBUFFERFVPROC)Win32GetOpenGLFunction("glClearBufferfv");
	glClearBufferfi = (PFNGLCLEARBUFFERFIPROC)Win32GetOpenGLFunction("glClearBufferfi");

	glCreateVertexArrays =
		(PFNGLCREATEVERTEXARRAYSPROC)Win32GetOpenGLFunction("glCreateVertexArrays");
	glDeleteVertexArrays =
		(PFNGLDELETEVERTEXARRAYSPROC)Win32GetOpenGLFunction("glDeleteVertexArrays");
	glBindVertexArray = (PFNGLBINDVERTEXARRAYPROC)Win32GetOpenGLFunction("glBindVertexArray");

	glCreateBuffers = (PFNGLCREATEBUFFERSPROC)Win32GetOpenGLFunction("glCreateBuffers");
	glDeleteBuffers = (PFNGLDELETEBUFFERSPROC)Win32GetOpenGLFunction("glDeleteBuffers");
	glNamedBufferStorage =
		(PFNGLNAMEDBUFFERSTORAGEPROC)Win32GetOpenGLFunction("glNamedBufferStorage");
	glNamedBufferSubData =
		(PFNGLNAMEDBUFFERSUBDATAPROC)Win32GetOpenGLFunction("glNamedBufferSubData");
	glVertexArrayVertexBuffer =
		(PFNGLVERTEXARRAYVERTEXBUFFERPROC)Win32GetOpenGLFunction("glVertexArrayVertexBuffer");
	glVertexArrayAttribFormat =
		(PFNGLVERTEXARRAYATTRIBFORMATPROC)Win32GetOpenGLFunction("glVertexArrayAttribFormat");
	glVertexArrayAttribBinding =
		(PFNGLVERTEXARRAYATTRIBBINDINGPROC)Win32GetOpenGLFunction("glVertexArrayAttribBinding");
	glEnableVertexArrayAttrib =
		(PFNGLENABLEVERTEXARRAYATTRIBPROC)Win32GetOpenGLFunction("glEnableVertexArrayAttrib");

	glCreateShader = (PFNGLCREATESHADERPROC)Win32GetOpenGLFunction("glCreateShader");
	glDeleteShader = (PFNGLDELETESHADERPROC)Win32GetOpenGLFunction("glDeleteShader");
	glShaderSource = (PFNGLSHADERSOURCEPROC)Win32GetOpenGLFunction("glShaderSource");
	glCompileShader = (PFNGLCOMPILESHADERPROC)Win32GetOpenGLFunction("glCompileShader");
	glAttachShader = (PFNGLATTACHSHADERPROC)Win32GetOpenGLFunction("glAttachShader");
	glGetShaderiv = (PFNGLGETSHADERIVPROC)Win32GetOpenGLFunction("glGetShaderiv");
	glGetShaderInfoLog = (PFNGLGETSHADERINFOLOGPROC)Win32GetOpenGLFunction("glGetShaderInfoLog");

	glCreateProgram = (PFNGLCREATEPROGRAMPROC)Win32GetOpenGLFunction("glCreateProgram");
	glDeleteProgram = (PFNGLDELETEPROGRAMPROC)Win32GetOpenGLFunction("glDeleteProgram");
	glLinkProgram = (PFNGLLINKPROGRAMPROC)Win32GetOpenGLFunction("glLinkProgram");
	glUseProgram = (PFNGLUSEPROGRAMPROC)Win32GetOpenGLFunction("glUseProgram");

	glCreateTextures = (PFNGLCREATETEXTURESPROC)Win32GetOpenGLFunction("glCreateTextures");
	glTextureStorage2D = (PFNGLTEXTURESTORAGE2DPROC)Win32GetOpenGLFunction("glTextureStorage2D");
	glTextureSubImage2D = (PFNGLTEXTURESUBIMAGE2DPROC)Win32GetOpenGLFunction("glTextureSubImage2D");

	glProgramUniformMatrix4fv =
		(PFNGLPROGRAMUNIFORMMATRIX4FVPROC)Win32GetOpenGLFunction("glProgramUniformMatrix4fv");
	glProgramUniform1f = (PFNGLPROGRAMUNIFORM1FPROC)Win32GetOpenGLFunction("glProgramUniform1f");
	glProgramUniform1i = (PFNGLPROGRAMUNIFORM1IPROC)Win32GetOpenGLFunction("glProgramUniform1i");
}

static bool32 Win32CreateOpenGLContext(HWND windowHandle)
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

	Platform->Window.DeviceContext = GetDC(windowHandle);
	if(!Platform->Window.DeviceContext)
	{
		return (false);
	}

	int32 supportedPixelFormatIndex =
		ChoosePixelFormat(Platform->Window.DeviceContext, &desiredPixelFormat);

	{
		PIXELFORMATDESCRIPTOR supportedPixelFormat = {};
		DescribePixelFormat(Platform->Window.DeviceContext, supportedPixelFormatIndex,
							sizeof(supportedPixelFormat), &supportedPixelFormat);
	}

	if(!SetPixelFormat(Platform->Window.DeviceContext, supportedPixelFormatIndex,
					   &desiredPixelFormat))
	{
		return (false);
	}

	HGLRC dummyOpenGLContext = wglCreateContext(Platform->Window.DeviceContext);
	if(!wglMakeCurrent(Platform->Window.DeviceContext, dummyOpenGLContext))
	{
		return (false);
	}

	PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB =
		(PFNWGLCREATECONTEXTATTRIBSARBPROC)Win32GetOpenGLFunction("wglCreateContextAttribsARB");

	wglMakeCurrent(Platform->Window.DeviceContext, nullptr);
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

	Platform->Window.OpenGLContext =
		wglCreateContextAttribsARB(Platform->Window.DeviceContext, nullptr, contextAttributes);
	if(!wglMakeCurrent(Platform->Window.DeviceContext, Platform->Window.OpenGLContext))
	{
		return (false);
	}

	PFNWGLSWAPINTERVALEXTPROC wglSwapIntervalEXT =
		(PFNWGLSWAPINTERVALEXTPROC)Win32GetOpenGLFunction("wglSwapIntervalEXT");

	if(wglSwapIntervalEXT)
	{
		wglSwapIntervalEXT(1);
	}

	Win32LoadOpenGLFunctions();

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

static bool32 Win32CreateRenderer()
{
	glCreateBuffers(1, &Platform->Renderer.Buffer);
	if(Platform->Renderer.Buffer == 0)
	{
		return (false);
	}

	glNamedBufferStorage(Platform->Renderer.Buffer,
						 (3 * AG_RENDERER_MAX_BUFFER_VERTICES * sizeof(RendererVertex)), nullptr,
						 GL_DYNAMIC_STORAGE_BIT);

	glCreateVertexArrays(1, &Platform->Renderer.VertexArray);
	if(Platform->Renderer.VertexArray == 0)
	{
		return (false);
	}

	glVertexArrayVertexBuffer(Platform->Renderer.VertexArray, 0, Platform->Renderer.Buffer, 0,
							  sizeof(RendererVertex));

	glVertexArrayAttribFormat(Platform->Renderer.VertexArray, 0, 2, GL_FLOAT, GL_FALSE,
							  offsetof(RendererVertex, Position));
	glVertexArrayAttribBinding(Platform->Renderer.VertexArray, 0, 0);
	glEnableVertexArrayAttrib(Platform->Renderer.VertexArray, 0);

	glVertexArrayAttribFormat(Platform->Renderer.VertexArray, 1, 4, GL_FLOAT, GL_FALSE,
							  offsetof(RendererVertex, Color));
	glVertexArrayAttribBinding(Platform->Renderer.VertexArray, 1, 0);
	glEnableVertexArrayAttrib(Platform->Renderer.VertexArray, 1);

	// TODO(saeb): Need some transient general-purpose allocation handling.
	char vertexShaderSourceBuffer[512] = {};
	char fragmentShaderSourceBuffer[512] = {};

	if(!Win32ReadFile("C:/Dev/Afterglow/Data/Shaders/renderer_vertex.glsl",
					  vertexShaderSourceBuffer, sizeof(vertexShaderSourceBuffer)) ||
	   !Win32ReadFile("C:/Dev/Afterglow/Data/Shaders/renderer_fragment.glsl",
					  fragmentShaderSourceBuffer, sizeof(fragmentShaderSourceBuffer)))
	{
		return (false);
	}

	GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
	const char* vertexShaderSource = vertexShaderSourceBuffer;
	glShaderSource(vertexShader, 1, &vertexShaderSource, nullptr);
	glCompileShader(vertexShader);

	GLint compileStatus = 0;
	glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &compileStatus);
	if(!compileStatus)
	{
		char infoLog[512];
		glGetShaderInfoLog(vertexShader, sizeof(infoLog), nullptr, infoLog);
		glDeleteShader(vertexShader);

		return (false);
	}

	GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
	const char* fragmentShaderSource = fragmentShaderSourceBuffer;
	glShaderSource(fragmentShader, 1, &fragmentShaderSource, nullptr);
	glCompileShader(fragmentShader);

	glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &compileStatus);
	if(!compileStatus)
	{
		char infoLog[512];
		glGetShaderInfoLog(fragmentShader, sizeof(infoLog), nullptr, infoLog);
		glDeleteShader(vertexShader);
		glDeleteShader(fragmentShader);

		return (false);
	}

	Platform->Renderer.ShaderProgram = glCreateProgram();
	if(!Platform->Renderer.ShaderProgram)
	{
		glDeleteShader(vertexShader);
		glDeleteShader(fragmentShader);

		return (false);
	}

	glAttachShader(Platform->Renderer.ShaderProgram, vertexShader);
	glAttachShader(Platform->Renderer.ShaderProgram, fragmentShader);
	glLinkProgram(Platform->Renderer.ShaderProgram);

	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);

	Platform->Renderer.ClearColor = glm::vec4(0.25f, 0.2f, 0.2f, 1.0f);

	Platform->Renderer.ViewProjectionMatrix =
		glm::ortho(0.0f, (real32)Platform->Window.ClientAreaWidth,
				   (real32)Platform->Window.ClientAreaHeight, 0.0f, 0.0f, 1.0f);
	glProgramUniformMatrix4fv(Platform->Renderer.ShaderProgram, 0, 1, GL_FALSE,
							  glm::value_ptr(Platform->Renderer.ViewProjectionMatrix));

	return (true);
};

static void Win32BeginRenderer()
{
	Platform->Renderer.PointVertexCount = 0;
	Platform->Renderer.LineVertexCount = 0;
	Platform->Renderer.TriangleVertexCount = 0;
	Platform->Renderer.DrawCommandList.Count = 0;

	glClearBufferfv(GL_COLOR, 0, glm::value_ptr(Platform->Renderer.ClearColor));
	glClearBufferfi(GL_DEPTH_STENCIL, 0, 1.0f, 0);
}

static void Win32EndRenderer()
{
	if(Platform->Renderer.DrawCommandList.Count > 0)
	{
		for(uint32 i = 0; i < Platform->Renderer.DrawCommandList.Count; i++)
		{
			RendererDrawCommand& command = Platform->Renderer.DrawCommandList.Commands[i];
			switch(command.Primitive)
			{
				case RENDERER_DRAW_PRIMITIVE_POINT:
				{
					RendererVertex vertex = {};
					vertex.Position = command.Data.Point.Position;
					vertex.Color = command.Data.Point.Color;

					Platform->Renderer.PointVertices[Platform->Renderer.PointVertexCount++] =
						vertex;

					break;
				}
				case RENDERER_DRAW_PRIMITIVE_LINE:
				{
					RendererVertex vertices[2] = {};
					vertices[0].Position = command.Data.Line.Positions[0];
					vertices[0].Color = command.Data.Line.Color;
					vertices[1].Position = command.Data.Line.Positions[1];
					vertices[1].Color = command.Data.Line.Color;

					for(uint32 j = 0; j < 2; j++)
					{
						Platform->Renderer.LineVertices[Platform->Renderer.LineVertexCount++] =
							vertices[j];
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

					for(uint32 j = 0; j < 3; j++)
					{
						Platform->Renderer
							.TriangleVertices[Platform->Renderer.TriangleVertexCount++] =
							vertices[j];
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

					for(uint32 j = 0; j < 6; j++)
					{
						Platform->Renderer
							.TriangleVertices[Platform->Renderer.TriangleVertexCount++] =
							vertices[j];
					}

					break;
				}
			}
		}

		if(Platform->Renderer.PointVertexCount > 0)
		{
			glNamedBufferSubData(Platform->Renderer.Buffer, 0,
								 Platform->Renderer.PointVertexCount * sizeof(RendererVertex),
								 Platform->Renderer.PointVertices);
		}

		if(Platform->Renderer.LineVertexCount > 0)
		{
			glNamedBufferSubData(Platform->Renderer.Buffer,
								 Platform->Renderer.PointVertexCount * sizeof(RendererVertex),
								 Platform->Renderer.LineVertexCount * sizeof(RendererVertex),
								 Platform->Renderer.LineVertices);
		}

		if(Platform->Renderer.TriangleVertexCount > 0)
		{
			glNamedBufferSubData(
				Platform->Renderer.Buffer,
				(Platform->Renderer.PointVertexCount + Platform->Renderer.LineVertexCount) *
					sizeof(RendererVertex),
				Platform->Renderer.TriangleVertexCount * sizeof(RendererVertex),
				Platform->Renderer.TriangleVertices);
		}

		glBindVertexArray(Platform->Renderer.VertexArray);
		glUseProgram(Platform->Renderer.ShaderProgram);

		if(Platform->Renderer.PointVertexCount > 0)
		{
			glDrawArrays(GL_POINTS, 0, Platform->Renderer.PointVertexCount);
		}

		if(Platform->Renderer.LineVertexCount > 0)
		{
			glDrawArrays(GL_LINES, Platform->Renderer.PointVertexCount,
						 Platform->Renderer.LineVertexCount);
		}

		if(Platform->Renderer.TriangleVertexCount > 0)
		{
			glDrawArrays(GL_TRIANGLES,
						 Platform->Renderer.PointVertexCount + Platform->Renderer.LineVertexCount,
						 Platform->Renderer.TriangleVertexCount);
		}
	}

	SwapBuffers(Platform->Window.DeviceContext);
}

static LRESULT CALLBACK Win32WindowProcedure(HWND handle, UINT message, WPARAM wParam,
											 LPARAM lParam)
{
	switch(message)
	{
		case WM_CREATE:
		{
			if(!Win32CreateOpenGLContext(handle))
			{
				return (-1);
			}

			glViewport(0, 0, Platform->Window.ClientAreaWidth, Platform->Window.ClientAreaHeight);
			ShowWindow(handle, SW_SHOW);
			Platform->Window.IsRunning = true;

			return (0);
		}

		case WM_CLOSE:
		{
			DestroyWindow(Platform->Window.Handle);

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

				glViewport(0, 0, Platform->Window.ClientAreaWidth,
						   Platform->Window.ClientAreaHeight);
				Platform->Renderer.ViewProjectionMatrix =
					glm::ortho(0.0f, (real32)Platform->Window.ClientAreaWidth,
							   (real32)Platform->Window.ClientAreaHeight, 0.0f, 0.0f, 1.0f);
				glProgramUniformMatrix4fv(Platform->Renderer.ShaderProgram, 0, 1, GL_FALSE,
										  glm::value_ptr(Platform->Renderer.ViewProjectionMatrix));
			}

			return (0);
		}
	}

	return (DefWindowProcA(handle, message, wParam, lParam));
}

static bool32 Win32CreateWindow(HINSTANCE instance, const char* title, int32 width, int32 height)
{
	Platform->Window.ClientAreaWidth = width;
	Platform->Window.ClientAreaHeight = height;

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
	rect.right = Platform->Window.ClientAreaWidth;
	rect.bottom = Platform->Window.ClientAreaHeight;
	DWORD style = WS_OVERLAPPEDWINDOW;
	AdjustWindowRect(&rect, style, FALSE);

	Platform->Window.Handle = CreateWindowExA(
		0, "AfterglowWindowClass", title, style, CW_USEDEFAULT, CW_USEDEFAULT,
		(rect.right - rect.left), (rect.bottom - rect.top), nullptr, nullptr, instance, nullptr);
	if(!Platform->Window.Handle)
	{
		return (false);
	}

	return (true);
}

static bool32 Win32GameDLLChanged()
{
	WIN32_FILE_ATTRIBUTE_DATA gameDLLFileData = {};
	if(!GetFileAttributesExA(Platform->Game.DLLName, GetFileExInfoStandard, &gameDLLFileData))
	{
		return (false);
	}

	return (CompareFileTime(&Platform->Game.LastWriteTime, &gameDLLFileData.ftLastWriteTime) != 0);
}

static void Win32LoadGame()
{
	WIN32_FILE_ATTRIBUTE_DATA gameDLLFileData = {};
	if(!GetFileAttributesExA(Platform->Game.DLLName, GetFileExInfoStandard, &gameDLLFileData))
	{
		return;
	}
	Platform->Game.LastWriteTime = gameDLLFileData.ftLastWriteTime;

	CopyFileA(Platform->Game.DLLName, Platform->Game.DLLTempName, FALSE);
	Platform->Game.Module = LoadLibraryA(Platform->Game.DLLTempName);

	if(Platform->Game.Module)
	{
		Platform->Game.GameUpdate =
			(GameUpdateFunc*)GetProcAddress(Platform->Game.Module, "GameUpdate");
		Platform->Game.GameRender =
			(GameRenderFunc*)GetProcAddress(Platform->Game.Module, "GameRender");
	}
}

static void Win32UnloadGame()
{
	if(Platform->Game.Module)
	{
		FreeLibrary(Platform->Game.Module);
		Platform->Game.Module = nullptr;
	}

	Platform->Game.GameUpdate = GameUpdateStub;
	Platform->Game.GameRender = GameRenderStub;
}

static void Win32ProcessXInputButton(GameInputButtonState* oldButtonState,
									 GameInputButtonState* newButtonState, bool32 isDown)
{
	newButtonState->EndedDown = isDown;
	newButtonState->HalfTransitionCount = (oldButtonState->EndedDown != isDown) ? 1 : 0;
};

static void Win32ProcessPendingMessages(GameInput* input)
{
	MSG message;
	while(PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE))
	{
		switch(message.message)
		{
			case WM_QUIT:
			{
				Platform->Window.IsRunning = false;
				break;
			};

			case WM_SYSKEYDOWN:
			case WM_SYSKEYUP:
			case WM_KEYDOWN:
			case WM_KEYUP:
			{
				uint32 virtualKey = (uint32)message.wParam;
				bool wasDown = (message.lParam & (1u << 30)) != 0;
				bool isDown = (message.lParam & (1u << 31)) == 0;

				switch(virtualKey)
				{
					case 'W':
					{
						if(isDown != wasDown)
						{
							input->Controllers[0].MoveUp.EndedDown = isDown;
							input->Controllers[0].MoveUp.HalfTransitionCount++;
						}

						break;
					};

					case 'S':
					{
						if(isDown != wasDown)
						{
							input->Controllers[0].MoveDown.EndedDown = isDown;
							input->Controllers[0].MoveDown.HalfTransitionCount++;
						}

						break;
					};

					case 'A':
					{
						if(isDown != wasDown)
						{
							input->Controllers[0].MoveLeft.EndedDown = isDown;
							input->Controllers[0].MoveLeft.HalfTransitionCount++;
						}

						break;
					};

					case 'D':
					{
						if(isDown != wasDown)
						{
							input->Controllers[0].MoveRight.EndedDown = isDown;
							input->Controllers[0].MoveRight.HalfTransitionCount++;
						}

						break;
					};
				}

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

	if(!Win32CreateWindow(instance, "Afterglow", 1280, 720) ||
	   !QueryPerformanceFrequency(&Platform->PerformanceCounter.Frequency) ||
	   !Win32CreateRenderer())
	{
		return (-1);
	}

	Platform->Game.DLLName = "AfterglowGame.dll";
	Platform->Game.DLLTempName = "AfterglowGameTemp.dll";
	Platform->Game.GameUpdate = GameUpdateStub;
	Platform->Game.GameRender = GameRenderStub;

	Win32LoadXInput();

	GameInput oldGameInput = {};
	while(Platform->Window.IsRunning)
	{
		GameInput newGameInput = oldGameInput;
		Win32ProcessPendingMessages(&newGameInput);

		if(!Platform->Window.IsRunning)
		{
			break;
		}

		if(Win32GameDLLChanged())
		{
			Win32UnloadGame();
			Win32LoadGame();
		}

		uint32 controllerCount = XUSER_MAX_COUNT;
		uint32 supportedControllerCount = (AG_ARRAY_COUNT(newGameInput.Controllers) - 1);
		if(controllerCount > supportedControllerCount)
		{
			controllerCount = supportedControllerCount;
		}

		for(DWORD controllerIndex = 0; controllerIndex < controllerCount; controllerIndex++)
		{
			XINPUT_STATE controllerState;
			if(XInputGetState(controllerIndex, &controllerState) == ERROR_SUCCESS)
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

		Win32BeginRenderer();
		Platform->Game.GameRender(&gameMemory, &Platform->Renderer.DrawCommandList);
		Win32EndRenderer();

		oldGameInput = newGameInput;
	}

	return (0);
}