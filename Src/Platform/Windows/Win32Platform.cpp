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

typedef void AppUpdateFunc(MemoryArena* appMemory);
typedef void AppRenderFunc(MemoryArena* appMemory, RendererDrawCommandsList* drawCommandsList);

typedef DWORD WINAPI XInputGetStateFunc(DWORD dwUserIndex, XINPUT_STATE* pState);
typedef DWORD WINAPI XInputSetStateFunc(DWORD dwUserIndex, XINPUT_VIBRATION* pVibration);

static void AppUpdateStub(MemoryArena* appMemory)
{
	(void)appMemory;
}

static void AppRenderStub(MemoryArena* appMemory, RendererDrawCommandsList* drawCommandsList)
{
	(void)appMemory;
	(void)drawCommandsList;
}

static DWORD WINAPI XInputGetStateStub(DWORD dwUserIndex, XINPUT_STATE* pState)
{
	(void)dwUserIndex;
	(void)pState;

	return (0);
}

static DWORD WINAPI XInputSetStateStub(DWORD dwUserIndex, XINPUT_VIBRATION* pVibration)
{
	(void)dwUserIndex;
	(void)pVibration;

	return (0);
}

XInputGetStateFunc* XInputGetState_ = XInputGetStateStub;
XInputSetStateFunc* XInputSetState_ = XInputSetStateStub;
#define XInputGetState XInputGetState_
#define XInputSetState XInputSetState_

static struct
{
	MemoryArena Platform;
	MemoryArena App;
} Memory;

struct Win32Window
{
	HWND Handle;
	HDC DeviceContext;
	HGLRC OpenGLContext;
	int32 ClientAreaWidth;
	int32 ClientAreaHeight;
	bool32 IsRunning;
};
static Win32Window* Window;

struct Win32PerformanceCounter
{
	LARGE_INTEGER Frequency;
};
static Win32PerformanceCounter* PerformanceCounter;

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

	RendererVertex PointsVertices[AG_RENDERER_MAX_BUFFER_VERTICES];
	uint32 PointsVertexCount;

	RendererVertex LinesVertices[AG_RENDERER_MAX_BUFFER_VERTICES];
	uint32 LinesVertexCount;

	RendererVertex TrianglesVertices[AG_RENDERER_MAX_BUFFER_VERTICES];
	uint32 TrianglesVertexCount;

	RendererDrawCommandsList DrawCommandsList;

	glm::mat4 ViewProjectionMatrix;
	glm::vec4 ClearColor;
};
static Win32Renderer* Renderer;

struct Win32App
{
	const char* DLLName;
	const char* DLLTempName;
	FILETIME LastWriteTime;
	HMODULE Module;

	AppUpdateFunc* AppUpdate;
	AppRenderFunc* AppRender;
};
static Win32App* App;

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

	Window->DeviceContext = GetDC(windowHandle);
	if(!Window->DeviceContext)
	{
		return (false);
	}

	int32 supportedPixelFormatIndex = ChoosePixelFormat(Window->DeviceContext, &desiredPixelFormat);
	PIXELFORMATDESCRIPTOR supportedPixelFormat = {};
	DescribePixelFormat(Window->DeviceContext, supportedPixelFormatIndex,
						sizeof(supportedPixelFormat), &supportedPixelFormat);

	if(!SetPixelFormat(Window->DeviceContext, supportedPixelFormatIndex, &desiredPixelFormat))
	{
		return (false);
	}

	HGLRC dummyOpenGLContext = wglCreateContext(Window->DeviceContext);
	if(!wglMakeCurrent(Window->DeviceContext, dummyOpenGLContext))
	{
		return (false);
	}

	PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB =
		(PFNWGLCREATECONTEXTATTRIBSARBPROC)Win32GetOpenGLFunction("wglCreateContextAttribsARB");

	wglMakeCurrent(Window->DeviceContext, nullptr);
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

	Window->OpenGLContext =
		wglCreateContextAttribsARB(Window->DeviceContext, nullptr, contextAttributes);
	if(!wglMakeCurrent(Window->DeviceContext, Window->OpenGLContext))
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
	glCreateBuffers(1, &Renderer->Buffer);
	if(Renderer->Buffer == 0)
	{
		return (false);
	}

	glNamedBufferStorage(Renderer->Buffer,
						 (3 * AG_RENDERER_MAX_BUFFER_VERTICES * sizeof(RendererVertex)), nullptr,
						 GL_DYNAMIC_STORAGE_BIT);

	glCreateVertexArrays(1, &Renderer->VertexArray);
	if(Renderer->VertexArray == 0)
	{
		return (false);
	}

	glVertexArrayVertexBuffer(Renderer->VertexArray, 0, Renderer->Buffer, 0,
							  sizeof(RendererVertex));

	glVertexArrayAttribFormat(Renderer->VertexArray, 0, 2, GL_FLOAT, GL_FALSE,
							  offsetof(RendererVertex, Position));
	glVertexArrayAttribBinding(Renderer->VertexArray, 0, 0);
	glEnableVertexArrayAttrib(Renderer->VertexArray, 0);

	glVertexArrayAttribFormat(Renderer->VertexArray, 1, 4, GL_FLOAT, GL_FALSE,
							  offsetof(RendererVertex, Color));
	glVertexArrayAttribBinding(Renderer->VertexArray, 1, 0);
	glEnableVertexArrayAttrib(Renderer->VertexArray, 1);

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

	Renderer->ShaderProgram = glCreateProgram();
	if(!Renderer->ShaderProgram)
	{
		glDeleteShader(vertexShader);
		glDeleteShader(fragmentShader);

		return (false);
	}

	glAttachShader(Renderer->ShaderProgram, vertexShader);
	glAttachShader(Renderer->ShaderProgram, fragmentShader);
	glLinkProgram(Renderer->ShaderProgram);

	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);

	Renderer->ViewProjectionMatrix = glm::ortho(0.0f, (real32)Window->ClientAreaWidth,
												(real32)Window->ClientAreaHeight, 0.0f, 0.0f, 1.0f);
	glProgramUniformMatrix4fv(Renderer->ShaderProgram, 0, 1, GL_FALSE,
							  glm::value_ptr(Renderer->ViewProjectionMatrix));

	Renderer->ClearColor = glm::vec4(0.25f, 0.2f, 0.2f, 1.0f);

	return (true);
};

static void Win32BeginRenderer()
{
	Renderer->PointsVertexCount = 0;
	Renderer->LinesVertexCount = 0;
	Renderer->TrianglesVertexCount = 0;
	Renderer->DrawCommandsList.Count = 0;

	glClearBufferfv(GL_COLOR, 0, glm::value_ptr(Renderer->ClearColor));
	glClearBufferfi(GL_DEPTH_STENCIL, 0, 1.0f, 0);
}

static void Win32EndRenderer()
{
	if(Renderer->DrawCommandsList.Count > 0)
	{
		for(uint32 i = 0; i < Renderer->DrawCommandsList.Count; i++)
		{
			RendererDrawCommand& command = Renderer->DrawCommandsList.Commands[i];
			switch(command.Primitive)
			{
				case RENDERER_DRAW_PRIMITIVE_POINT:
				{
					RendererVertex vertex = {};
					vertex.Position = command.Data.Point.Position;
					vertex.Color = command.Data.Point.Color;

					Renderer->PointsVertices[Renderer->PointsVertexCount++] = vertex;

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
						Renderer->LinesVertices[Renderer->LinesVertexCount++] = vertices[j];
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
						Renderer->TrianglesVertices[Renderer->TrianglesVertexCount++] = vertices[j];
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
						Renderer->TrianglesVertices[Renderer->TrianglesVertexCount++] = vertices[j];
					}

					break;
				}
			}
		}

		if(Renderer->PointsVertexCount > 0)
		{
			glNamedBufferSubData(Renderer->Buffer, 0,
								 Renderer->PointsVertexCount * sizeof(RendererVertex),
								 Renderer->PointsVertices);
		}

		if(Renderer->LinesVertexCount > 0)
		{
			glNamedBufferSubData(
				Renderer->Buffer, Renderer->PointsVertexCount * sizeof(RendererVertex),
				Renderer->LinesVertexCount * sizeof(RendererVertex), Renderer->LinesVertices);
		}

		if(Renderer->TrianglesVertexCount > 0)
		{
			glNamedBufferSubData(Renderer->Buffer,
								 (Renderer->PointsVertexCount + Renderer->LinesVertexCount) *
									 sizeof(RendererVertex),
								 Renderer->TrianglesVertexCount * sizeof(RendererVertex),
								 Renderer->TrianglesVertices);
		}

		glBindVertexArray(Renderer->VertexArray);
		glUseProgram(Renderer->ShaderProgram);

		if(Renderer->PointsVertexCount > 0)
		{
			glPointSize(20.0f);
			glDrawArrays(GL_POINTS, 0, Renderer->PointsVertexCount);
		}

		if(Renderer->LinesVertexCount > 0)
		{
			glDrawArrays(GL_LINES, Renderer->PointsVertexCount, Renderer->LinesVertexCount);
		}

		if(Renderer->TrianglesVertexCount > 0)
		{
			glDrawArrays(GL_TRIANGLES, Renderer->PointsVertexCount + Renderer->LinesVertexCount,
						 Renderer->TrianglesVertexCount);
		}
	}

	SwapBuffers(Window->DeviceContext);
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

			glViewport(0, 0, Window->ClientAreaWidth, Window->ClientAreaHeight);
			ShowWindow(handle, SW_SHOW);
			Window->IsRunning = true;

			return (0);
		}

		case WM_CLOSE:
		{
			PostQuitMessage(0);
			return (0);
		}

		case WM_SIZE:
		{
			if(Window->ClientAreaWidth != LOWORD(lParam) ||
			   Window->ClientAreaHeight != HIWORD(lParam))
			{
				Window->ClientAreaWidth = LOWORD(lParam);
				Window->ClientAreaHeight = HIWORD(lParam);
				glViewport(0, 0, Window->ClientAreaWidth, Window->ClientAreaHeight);

				if(Renderer)
				{
					Renderer->ViewProjectionMatrix =
						glm::ortho(0.0f, (real32)Window->ClientAreaWidth,
								   (real32)Window->ClientAreaHeight, 0.0f, 0.0f, 1.0f);
					glProgramUniformMatrix4fv(Renderer->ShaderProgram, 0, 1, GL_FALSE,
											  glm::value_ptr(Renderer->ViewProjectionMatrix));
				}
			}

			return (0);
		}
	}

	return (DefWindowProcA(handle, message, wParam, lParam));
}

static bool32 Win32CreateWindow(HINSTANCE instance, const char* title, int32 width, int32 height)
{
	if(width <= 0 || height <= 0)
	{
		return (false);
	}

	Window->ClientAreaWidth = width;
	Window->ClientAreaHeight = height;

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
	rect.right = Window->ClientAreaWidth;
	rect.bottom = Window->ClientAreaHeight;
	DWORD style = WS_OVERLAPPEDWINDOW;
	AdjustWindowRect(&rect, style, FALSE);

	Window->Handle = CreateWindowExA(0, "AfterglowWindowClass", title, style, CW_USEDEFAULT,
									 CW_USEDEFAULT, (rect.right - rect.left),
									 (rect.bottom - rect.top), nullptr, nullptr, instance, nullptr);
	if(!Window->Handle)
	{
		return (false);
	}

	return (true);
}

static void Win32ProcessMessages()
{
	MSG message;
	while(PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE))
	{
		if(message.message == WM_QUIT)
		{
			Window->IsRunning = false;
		}

		TranslateMessage(&message);
		DispatchMessageA(&message);
	}
}

static bool32 Win32AppDLLChanged()
{
	WIN32_FILE_ATTRIBUTE_DATA dllFileData = {};
	if(!GetFileAttributesExA(App->DLLName, GetFileExInfoStandard, &dllFileData))
	{
		return (false);
	}

	return (CompareFileTime(&App->LastWriteTime, &dllFileData.ftLastWriteTime) != 0);
}

static void Win32LoadApp()
{
	WIN32_FILE_ATTRIBUTE_DATA dllFileData = {};
	if(!GetFileAttributesExA(App->DLLName, GetFileExInfoStandard, &dllFileData))
	{
		return;
	}
	App->LastWriteTime = dllFileData.ftLastWriteTime;

	CopyFileA(App->DLLName, App->DLLTempName, FALSE);
	App->Module = LoadLibraryA(App->DLLTempName);

	if(App->Module)
	{
		App->AppUpdate = (AppUpdateFunc*)GetProcAddress(App->Module, "AppUpdate");
		App->AppRender = (AppRenderFunc*)GetProcAddress(App->Module, "AppRender");
	}
}

static void Win32UnloadApp()
{
	if(App->Module)
	{
		FreeLibrary(App->Module);
		App->Module = nullptr;
	}

	App->AppUpdate = AppUpdateStub;
	App->AppRender = AppRenderStub;
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previousInstance, PSTR commandLine,
				   int showCommand)
{
	(void)previousInstance;
	(void)commandLine;
	(void)showCommand;

#if AG_DEBUG
	LPVOID memoryBaseAddress = (LPVOID)AG_TERABYTES(1);
#else
	LPVOID memoryBaseAddress = 0;
#endif

	LPVOID memory =
		VirtualAlloc(memoryBaseAddress, AG_GIGABYTES(1), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	if(!memory)
	{
		MessageBoxA(nullptr, "You need at least 1GB of RAM to run the app.", "Afterglow",
					MB_OK | MB_ICONERROR | MB_TOPMOST);
		return (-1);
	}

	InitializeMemoryArena(&Memory.Platform, memory, AG_MEGABYTES(16));
	InitializeMemoryArena(&Memory.App, (void*)((uaddress)memory + Memory.Platform.Size),
						  AG_MEGABYTES(1008));

	Window = (Win32Window*)AG_POPULATE_MEMORY_ARENA(&Memory.Platform, Win32Window);
	PerformanceCounter = (Win32PerformanceCounter*)AG_POPULATE_MEMORY_ARENA(
		&Memory.Platform, Win32PerformanceCounter);
	Renderer = (Win32Renderer*)AG_POPULATE_MEMORY_ARENA(&Memory.Platform, Win32Renderer);
	App = (Win32App*)AG_POPULATE_MEMORY_ARENA(&Memory.Platform, Win32App);

	if(!Window || !PerformanceCounter || !Renderer || !App)
	{
		return (-1);
	}

	if(!Win32CreateWindow(instance, "Afterglow", 1280, 720) ||
	   !QueryPerformanceFrequency(&PerformanceCounter->Frequency))
	{
		return (-1);
	}

	if(!Win32CreateRenderer())
	{
		return (-1);
	}

	Win32LoadXInput();

	App->DLLName = "AfterglowApp.dll";
	App->DLLTempName = "AfterglowAppTemp.dll";
	App->AppUpdate = AppUpdateStub;
	App->AppRender = AppRenderStub;

	while(Window->IsRunning)
	{
		Win32ProcessMessages();
		if(!Window->IsRunning)
		{
			break;
		}

		for(DWORD controllerIndex = 0; controllerIndex < XUSER_MAX_COUNT; controllerIndex++)
		{
			XINPUT_STATE controllerState;
			if(XInputGetState(controllerIndex, &controllerState) == ERROR_SUCCESS)
			{
				XINPUT_GAMEPAD* gamepad = &controllerState.Gamepad;

				bool DPadUp = (gamepad->wButtons & XINPUT_GAMEPAD_DPAD_UP);
				bool DPadDown = (gamepad->wButtons & XINPUT_GAMEPAD_DPAD_DOWN);
				bool DPadLeft = (gamepad->wButtons & XINPUT_GAMEPAD_DPAD_LEFT);
				bool DPadRight = (gamepad->wButtons & XINPUT_GAMEPAD_DPAD_RIGHT);
				bool Start = (gamepad->wButtons & XINPUT_GAMEPAD_START);
				bool Back = (gamepad->wButtons & XINPUT_GAMEPAD_BACK);
				bool LeftThumbButton = (gamepad->wButtons & XINPUT_GAMEPAD_LEFT_THUMB);
				bool RightThumbButton = (gamepad->wButtons & XINPUT_GAMEPAD_RIGHT_THUMB);
				bool LeftShoulder = (gamepad->wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER);
				bool RightShoulder = (gamepad->wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER);
				bool AButton = (gamepad->wButtons & XINPUT_GAMEPAD_A);
				bool BButton = (gamepad->wButtons & XINPUT_GAMEPAD_B);
				bool XButton = (gamepad->wButtons & XINPUT_GAMEPAD_X);
				bool YButton = (gamepad->wButtons & XINPUT_GAMEPAD_Y);

				(void)DPadUp;
				(void)DPadDown;
				(void)DPadLeft;
				(void)DPadRight;
				(void)Back;
				(void)LeftThumbButton;
				(void)RightThumbButton;
				(void)AButton;
				(void)BButton;

				if(XButton)
				{
					Renderer->ClearColor = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);
				}

				if(YButton)
				{
					Renderer->ClearColor = glm::vec4(0.25f, 0.2f, 0.2f, 1.0f);
				}

				if(RightShoulder)
				{
					XINPUT_VIBRATION vibration = {};
					vibration.wLeftMotorSpeed = 65535;
					vibration.wRightMotorSpeed = 0;

					XInputSetState(controllerIndex, &vibration);
				}

				if(LeftShoulder)
				{
					XINPUT_VIBRATION vibration = {};
					vibration.wLeftMotorSpeed = 0;
					vibration.wRightMotorSpeed = 65535;

					XInputSetState(controllerIndex, &vibration);
				}

				if(Start)
				{
					XINPUT_VIBRATION vibration = {};
					vibration.wLeftMotorSpeed = 0;
					vibration.wRightMotorSpeed = 0;

					XInputSetState(controllerIndex, &vibration);
				}
			}
			else
			{
				// NOTE(saeb): Controller is not connected.
			}
		}

		if(Win32AppDLLChanged())
		{
			Win32UnloadApp();
			Win32LoadApp();
		}

		App->AppUpdate(&Memory.App);

		Win32BeginRenderer();
		App->AppRender(&Memory.App, &Renderer->DrawCommandsList);
		Win32EndRenderer();
	}

	return (0);
}