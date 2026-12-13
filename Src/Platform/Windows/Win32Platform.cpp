#include "Afterglow.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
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

typedef void AppUpdateFunc(MemoryArena* appMemory, real32 deltaTime);
typedef void AppRenderFunc(MemoryArena* appMemory, RendererDrawCommandsList* drawCommandsList);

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

#define AG_RENDERER_MAX_BUFFER_VERTICES 16384
struct RendererVertex
{
	glm::vec2 Position;
	glm::vec4 Color;
};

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

static void* Win32GetOpenGLFunction(const char* name)
{
	void* funcAddress = (void*)wglGetProcAddress(name);
	if(!funcAddress || (funcAddress == (void*)0x1) || (funcAddress == (void*)0x2) ||
	   (funcAddress == (void*)0x3) || (funcAddress == (void*)-1))
	{
		HMODULE glModule = LoadLibraryA("Opengl32.dll");
		if(glModule)
		{
			funcAddress = (void*)GetProcAddress(glModule, name);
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
		wglSwapIntervalEXT(0);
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

static bool32 Win32CreateRenderer(Win32Renderer* renderer)
{
	glCreateBuffers(1, &renderer->Buffer);
	if(renderer->Buffer == 0)
	{
		return (false);
	}

	glNamedBufferStorage(renderer->Buffer,
						 (3 * AG_RENDERER_MAX_BUFFER_VERTICES * sizeof(RendererVertex)), nullptr,
						 GL_DYNAMIC_STORAGE_BIT);

	glCreateVertexArrays(1, &renderer->VertexArray);
	if(renderer->VertexArray == 0)
	{
		return (false);
	}

	glVertexArrayVertexBuffer(renderer->VertexArray, 0, renderer->Buffer, 0,
							  sizeof(RendererVertex));

	glVertexArrayAttribFormat(renderer->VertexArray, 0, 2, GL_FLOAT, GL_FALSE,
							  offsetof(RendererVertex, Position));
	glVertexArrayAttribBinding(renderer->VertexArray, 0, 0);
	glEnableVertexArrayAttrib(renderer->VertexArray, 0);

	glVertexArrayAttribFormat(renderer->VertexArray, 1, 4, GL_FLOAT, GL_FALSE,
							  offsetof(RendererVertex, Color));
	glVertexArrayAttribBinding(renderer->VertexArray, 1, 0);
	glEnableVertexArrayAttrib(renderer->VertexArray, 1);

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

	renderer->ShaderProgram = glCreateProgram();
	if(!renderer->ShaderProgram)
	{
		glDeleteShader(vertexShader);
		glDeleteShader(fragmentShader);

		return (false);
	}

	glAttachShader(renderer->ShaderProgram, vertexShader);
	glAttachShader(renderer->ShaderProgram, fragmentShader);
	glLinkProgram(renderer->ShaderProgram);

	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);

	renderer->ViewProjectionMatrix = glm::ortho(0.0f, (real32)Window->ClientAreaWidth,
												(real32)Window->ClientAreaHeight, 0.0f, 0.0f, 1.0f);
	glProgramUniformMatrix4fv(renderer->ShaderProgram, 0, 1, GL_FALSE,
							  glm::value_ptr(renderer->ViewProjectionMatrix));

	return (true);
};

static void Win32BeginRenderer(Win32Renderer* renderer)
{
	renderer->PointsVertexCount = 0;
	renderer->LinesVertexCount = 0;
	renderer->TrianglesVertexCount = 0;
	renderer->DrawCommandsList.Count = 0;

	const real32 clearColor[4] = { 0.25f, 0.2f, 0.2f, 1.0f };
	glClearBufferfv(GL_COLOR, 0, clearColor);
	glClearBufferfi(GL_DEPTH_STENCIL, 0, 1.0f, 0);
}

static void Win32EndRenderer(Win32Renderer* renderer)
{
	if(renderer->DrawCommandsList.Count > 0)
	{
		for(uint32 i = 0; i < renderer->DrawCommandsList.Count; i++)
		{
			RendererDrawCommand& command = renderer->DrawCommandsList.Commands[i];
			switch(command.Primitive)
			{
				case RENDERER_DRAW_PRIMITIVE_POINT:
				{
					RendererVertex vertex = {};
					vertex.Position = command.Data.Point.Position;
					vertex.Color = command.Data.Point.Color;

					renderer->PointsVertices[renderer->PointsVertexCount++] = vertex;

					break;
				}
				case RENDERER_DRAW_PRIMITIVE_LINE:
				{
					RendererVertex vertices[2] = {};
					vertices[0].Position = command.Data.Line.Positions[0];
					vertices[0].Color = command.Data.Line.Color;
					vertices[1].Position = command.Data.Line.Positions[1];
					vertices[1].Color = command.Data.Line.Color;

					renderer->LinesVertices[renderer->LinesVertexCount++] = vertices[0];
					renderer->LinesVertices[renderer->LinesVertexCount++] = vertices[1];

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

					renderer->TrianglesVertices[renderer->TrianglesVertexCount++] = vertices[0];
					renderer->TrianglesVertices[renderer->TrianglesVertexCount++] = vertices[1];
					renderer->TrianglesVertices[renderer->TrianglesVertexCount++] = vertices[2];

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

					renderer->TrianglesVertices[renderer->TrianglesVertexCount++] = vertices[0];
					renderer->TrianglesVertices[renderer->TrianglesVertexCount++] = vertices[1];
					renderer->TrianglesVertices[renderer->TrianglesVertexCount++] = vertices[2];
					renderer->TrianglesVertices[renderer->TrianglesVertexCount++] = vertices[3];
					renderer->TrianglesVertices[renderer->TrianglesVertexCount++] = vertices[4];
					renderer->TrianglesVertices[renderer->TrianglesVertexCount++] = vertices[5];

					break;
				}
			}
		}

		if(renderer->PointsVertexCount > 0)
		{
			glNamedBufferSubData(renderer->Buffer, 0,
								 renderer->PointsVertexCount * sizeof(RendererVertex),
								 renderer->PointsVertices);
		}

		if(renderer->LinesVertexCount > 0)
		{
			glNamedBufferSubData(
				renderer->Buffer, renderer->PointsVertexCount * sizeof(RendererVertex),
				renderer->LinesVertexCount * sizeof(RendererVertex), renderer->LinesVertices);
		}

		if(renderer->TrianglesVertexCount > 0)
		{
			glNamedBufferSubData(renderer->Buffer,
								 (renderer->PointsVertexCount + renderer->LinesVertexCount) *
									 sizeof(RendererVertex),
								 renderer->TrianglesVertexCount * sizeof(RendererVertex),
								 renderer->TrianglesVertices);
		}

		glBindVertexArray(renderer->VertexArray);
		glUseProgram(renderer->ShaderProgram);

		if(renderer->PointsVertexCount > 0)
		{
			glPointSize(40.0f);
			glDrawArrays(GL_POINTS, 0, renderer->PointsVertexCount);
		}

		if(renderer->LinesVertexCount > 0)
		{
			glDrawArrays(GL_LINES, renderer->PointsVertexCount, renderer->LinesVertexCount);
		}

		if(renderer->TrianglesVertexCount > 0)
		{
			glDrawArrays(GL_TRIANGLES, renderer->PointsVertexCount + renderer->LinesVertexCount,
						 renderer->TrianglesVertexCount);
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

static bool32 Win32CreateWindow(Win32Window* window, HINSTANCE instance, const char* title,
								int32 width, int32 height)
{
	if(width <= 0 || height <= 0)
	{
		return (false);
	}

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

static bool32 Win32AppDLLChanged(Win32App* app)
{
	WIN32_FILE_ATTRIBUTE_DATA dllFileData = {};
	if(!GetFileAttributesExA(app->DLLName, GetFileExInfoStandard, &dllFileData))
	{
		// TODO(saeb): Handle.
		return (false);
	}

	return (CompareFileTime(&app->LastWriteTime, &dllFileData.ftLastWriteTime) != 0);
}

static void Win32LoadApp(Win32App* app)
{
	WIN32_FILE_ATTRIBUTE_DATA dllFileData = {};
	if(!GetFileAttributesExA(app->DLLName, GetFileExInfoStandard, &dllFileData))
	{
		// TODO(saeb): Handle.
		return;
	}
	app->LastWriteTime = dllFileData.ftLastWriteTime;

	CopyFileA(app->DLLName, "AfterglowAppTemp.dll", FALSE);
	app->Module = LoadLibraryA("AfterglowAppTemp.dll");

	if(app->Module)
	{
		app->AppUpdate = (AppUpdateFunc*)GetProcAddress(app->Module, "AppUpdate");
		app->AppRender = (AppRenderFunc*)GetProcAddress(app->Module, "AppRender");
		if(!app->AppUpdate || !app->AppRender)
		{
			// TODO(saeb): Handle.
		}
	}
}

static void Win32UnloadApp(Win32App* app)
{
	if(app->Module)
	{
		FreeLibrary(app->Module);
		app->Module = nullptr;
	}

	app->AppUpdate = nullptr;
	app->AppRender = nullptr;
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
		// TODO(saeb): Handle.
		return (-1);
	}

	InitializeMemoryArena(&Memory.Platform, memory, AG_MEGABYTES(16));
	InitializeMemoryArena(&Memory.App, (void*)((uaddress)memory + Memory.Platform.Size),
						  AG_MEGABYTES(1008));

	Window = (Win32Window*)AG_POPULATE_MEMORY_ARENA(&Memory.Platform, Win32Window);
	PerformanceCounter = (Win32PerformanceCounter*)AG_POPULATE_MEMORY_ARENA(
		&Memory.Platform, Win32PerformanceCounter);
	Renderer = (Win32Renderer*)AG_POPULATE_MEMORY_ARENA(&Memory.Platform, Win32Renderer);
	Win32App* App = (Win32App*)AG_POPULATE_MEMORY_ARENA(&Memory.Platform, Win32App);

	if(!Window || !PerformanceCounter || !Renderer || !App)
	{
		// TODO(saeb): Handle.
		return (-1);
	}

	if(!Win32CreateWindow(Window, instance, "Afterglow", 1280, 720) ||
	   !QueryPerformanceFrequency(&PerformanceCounter->Frequency))
	{
		// TODO(saeb): Handle.
		return (-1);
	}

	if(!Win32CreateRenderer(Renderer))
	{
		// TODO(saeb): Handle.
		return (-1);
	}

	App->DLLName = "AfterglowApp.dll";
	App->DLLTempName = "AfterglowAppTemp.dll";

	const real64 fixedDeltaTime = 1.0 / 120.0;
	const real64 maxFrameTime = 0.25;
	real64 accumulator = 0.0;

	LARGE_INTEGER previousPerformanceCounter = {};
	uint64 previousCyclesCounter = 0;
	bool32 timingInitialized = false;

	while(Window->IsRunning)
	{
		if(Win32AppDLLChanged(App))
		{
			Win32UnloadApp(App);
			Win32LoadApp(App);
		}

		Win32ProcessMessages();
		if(!Window->IsRunning)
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
				(real64)PerformanceCounter->Frequency.QuadPart;
			elapsedCycles = currentCyclesCounter - previousCyclesCounter;
		}
		else
		{
			timingInitialized = true;
		}

		previousPerformanceCounter = currentPerformanceCounter;
		previousCyclesCounter = currentCyclesCounter;

		real64 fps = elapsedTime > 0.0 ? 1.0 / elapsedTime : 0.0;
		(void)fps;

		elapsedTime = (elapsedTime <= maxFrameTime) ? elapsedTime : maxFrameTime;
		accumulator += elapsedTime;

		while(accumulator >= fixedDeltaTime)
		{
			App->AppUpdate(&Memory.App, (real32)fixedDeltaTime);
			accumulator -= fixedDeltaTime;
		}

		Win32BeginRenderer(Renderer);
		App->AppRender(&Memory.App, &Renderer->DrawCommandsList);
		Win32EndRenderer(Renderer);
	}

	return (0);
}