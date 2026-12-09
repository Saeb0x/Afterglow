#include "GLRHI.h"

#include "Core/Config.h"
#include "Core/Log.h"

#if AG_PLATFORM_WINDOWS
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <gl/GL.h>
#include "GL/wglext.h"
#else
#error "Afterglow: Unsupported platform for this OpenGL RHI."
#endif
#include "GL/glext.h"

#include "GLM/gtc/type_ptr.hpp"

struct GLRHIContext
{
#if AG_PLATFORM_WINDOWS
	HWND WindowHandle;
	HDC WindowDeviceContext;
	HGLRC Context;
#endif
	GLRHIViewport Viewport;
	bool IsVSyncOn;
};

static struct
{
	GLRHIContext Context;
} GLRHIState;

#if AG_PLATFORM_WINDOWS
PFNWGLSWAPINTERVALEXTPROC wglSwapIntervalEXT = nullptr;
#endif

PFNGLCLEARBUFFERFVPROC glClearBufferfv = nullptr;

PFNGLCREATEVERTEXARRAYSPROC glCreateVertexArrays = nullptr;
PFNGLDELETEVERTEXARRAYSPROC glDeleteVertexArrays = nullptr;
PFNGLBINDVERTEXARRAYPROC glBindVertexArray = nullptr;

PFNGLCREATEBUFFERSPROC glCreateBuffers = nullptr;
PFNGLDELETEBUFFERSPROC glDeleteBuffers = nullptr;
PFNGLNAMEDBUFFERSTORAGEPROC glNamedBufferStorage = nullptr;
PFNGLNAMEDBUFFERSUBDATAPROC glNamedBufferSubData = nullptr;
PFNGLMAPNAMEDBUFFERRANGEPROC glMapNamedBufferRange = nullptr;
PFNGLUNMAPNAMEDBUFFERPROC glUnmapNamedBuffer = nullptr;
PFNGLVERTEXARRAYVERTEXBUFFERPROC glVertexArrayVertexBuffer = nullptr;
PFNGLVERTEXARRAYATTRIBFORMATPROC glVertexArrayAttribFormat = nullptr;
PFNGLVERTEXARRAYATTRIBBINDINGPROC glVertexArrayAttribBinding = nullptr;
PFNGLENABLEVERTEXARRAYATTRIBPROC glEnableVertexArrayAttrib = nullptr;

PFNGLPROGRAMUNIFORMMATRIX4FVPROC glProgramUniformMatrix4fv = nullptr;
PFNGLPROGRAMUNIFORM1FPROC glProgramUniform1f = nullptr;

PFNGLCREATESHADERPROC glCreateShader = nullptr;
PFNGLDELETESHADERPROC glDeleteShader = nullptr;
PFNGLSHADERSOURCEPROC glShaderSource = nullptr;
PFNGLCOMPILESHADERPROC glCompileShader = nullptr;
PFNGLATTACHSHADERPROC glAttachShader = nullptr;
PFNGLGETSHADERIVPROC glGetShaderiv = nullptr;
PFNGLGETSHADERINFOLOGPROC glGetShaderInfoLog = nullptr;

PFNGLCREATEPROGRAMPROC glCreateProgram = nullptr;
PFNGLDELETEPROGRAMPROC glDeleteProgram = nullptr;
PFNGLLINKPROGRAMPROC glLinkProgram = nullptr;
PFNGLUSEPROGRAMPROC glUseProgram = nullptr;

static void* GLRHIGetOpenGLFunction(const char* name)
{
#if AG_PLATFORM_WINDOWS
	void* funcAddress = (void*)wglGetProcAddress(name);
	if(funcAddress == 0 || (funcAddress == (void*)0x1) || (funcAddress == (void*)0x2) ||
	   (funcAddress == (void*)0x3) || (funcAddress == (void*)-1))
	{
		HMODULE glModule = LoadLibraryA("Opengl32.dll");
		if(glModule)
		{
			funcAddress = (void*)GetProcAddress(glModule, name);
		}
	}

	if(!funcAddress)
	{
		AG_LOG_WARNING("Couldn't get the OpenGL function \"%s\".", name);
	}

	return (funcAddress);
#else
	(void)name;
	return (nullptr);
#endif
}

static void GLRHILoadFunctions()
{
	glClearBufferfv = (PFNGLCLEARBUFFERFVPROC)GLRHIGetOpenGLFunction("glClearBufferfv");

	glCreateVertexArrays =
		(PFNGLCREATEVERTEXARRAYSPROC)GLRHIGetOpenGLFunction("glCreateVertexArrays");
	glDeleteVertexArrays =
		(PFNGLDELETEVERTEXARRAYSPROC)GLRHIGetOpenGLFunction("glDeleteVertexArrays");
	glBindVertexArray = (PFNGLBINDVERTEXARRAYPROC)GLRHIGetOpenGLFunction("glBindVertexArray");

	glCreateBuffers = (PFNGLCREATEBUFFERSPROC)GLRHIGetOpenGLFunction("glCreateBuffers");
	glDeleteBuffers = (PFNGLDELETEBUFFERSPROC)GLRHIGetOpenGLFunction("glDeleteBuffers");
	glNamedBufferStorage =
		(PFNGLNAMEDBUFFERSTORAGEPROC)GLRHIGetOpenGLFunction("glNamedBufferStorage");
	glNamedBufferSubData =
		(PFNGLNAMEDBUFFERSUBDATAPROC)GLRHIGetOpenGLFunction("glNamedBufferSubData");
	glMapNamedBufferRange =
		(PFNGLMAPNAMEDBUFFERRANGEPROC)GLRHIGetOpenGLFunction("glMapNamedBufferRange");
	glUnmapNamedBuffer = (PFNGLUNMAPNAMEDBUFFERPROC)GLRHIGetOpenGLFunction("glUnmapNamedBuffer");
	glVertexArrayVertexBuffer =
		(PFNGLVERTEXARRAYVERTEXBUFFERPROC)GLRHIGetOpenGLFunction("glVertexArrayVertexBuffer");
	glVertexArrayAttribFormat =
		(PFNGLVERTEXARRAYATTRIBFORMATPROC)GLRHIGetOpenGLFunction("glVertexArrayAttribFormat");
	glVertexArrayAttribBinding =
		(PFNGLVERTEXARRAYATTRIBBINDINGPROC)GLRHIGetOpenGLFunction("glVertexArrayAttribBinding");
	glEnableVertexArrayAttrib =
		(PFNGLENABLEVERTEXARRAYATTRIBPROC)GLRHIGetOpenGLFunction("glEnableVertexArrayAttrib");

	glProgramUniformMatrix4fv =
		(PFNGLPROGRAMUNIFORMMATRIX4FVPROC)GLRHIGetOpenGLFunction("glProgramUniformMatrix4fv");
	glProgramUniform1f = (PFNGLPROGRAMUNIFORM1FPROC)GLRHIGetOpenGLFunction("glProgramUniform1f");

	glCreateShader = (PFNGLCREATESHADERPROC)GLRHIGetOpenGLFunction("glCreateShader");
	glDeleteShader = (PFNGLDELETESHADERPROC)GLRHIGetOpenGLFunction("glDeleteShader");
	glShaderSource = (PFNGLSHADERSOURCEPROC)GLRHIGetOpenGLFunction("glShaderSource");
	glCompileShader = (PFNGLCOMPILESHADERPROC)GLRHIGetOpenGLFunction("glCompileShader");
	glAttachShader = (PFNGLATTACHSHADERPROC)GLRHIGetOpenGLFunction("glAttachShader");
	glGetShaderiv = (PFNGLGETSHADERIVPROC)GLRHIGetOpenGLFunction("glGetShaderiv");
	glGetShaderInfoLog = (PFNGLGETSHADERINFOLOGPROC)GLRHIGetOpenGLFunction("glGetShaderInfoLog");

	glCreateProgram = (PFNGLCREATEPROGRAMPROC)GLRHIGetOpenGLFunction("glCreateProgram");
	glDeleteProgram = (PFNGLDELETEPROGRAMPROC)GLRHIGetOpenGLFunction("glDeleteProgram");
	glLinkProgram = (PFNGLLINKPROGRAMPROC)GLRHIGetOpenGLFunction("glLinkProgram");
	glUseProgram = (PFNGLUSEPROGRAMPROC)GLRHIGetOpenGLFunction("glUseProgram");
}

bool GLRHIInit(const GLRHIContextConfig& contextConfig, void* windowHandle, uint16 windowWidth,
			   uint16 windowHeight)
{
#if AG_PLATFORM_WINDOWS
	PIXELFORMATDESCRIPTOR desiredPixelFormat = {};
	desiredPixelFormat.nSize = sizeof(PIXELFORMATDESCRIPTOR);
	desiredPixelFormat.nVersion = 1;
	desiredPixelFormat.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
	desiredPixelFormat.iPixelType = PFD_TYPE_RGBA;
	desiredPixelFormat.cColorBits = 24;
	desiredPixelFormat.cAlphaBits = 8;

	GLRHIState.Context.WindowHandle = (HWND)windowHandle;
	GLRHIState.Context.WindowDeviceContext = GetDC(GLRHIState.Context.WindowHandle);

	int32 supportedPixelFormatIndex =
		ChoosePixelFormat(GLRHIState.Context.WindowDeviceContext, &desiredPixelFormat);
	PIXELFORMATDESCRIPTOR supportedPixelFormat = {};
	DescribePixelFormat(GLRHIState.Context.WindowDeviceContext, supportedPixelFormatIndex,
						sizeof(supportedPixelFormat), &supportedPixelFormat);

	if(!SetPixelFormat(GLRHIState.Context.WindowDeviceContext, supportedPixelFormatIndex,
					   &desiredPixelFormat))
	{
		return (false);
	}

	HGLRC dummyContext = wglCreateContext(GLRHIState.Context.WindowDeviceContext);
	if(!wglMakeCurrent(GLRHIState.Context.WindowDeviceContext, dummyContext))
	{
		return (false);
	}

	PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB =
		(PFNWGLCREATECONTEXTATTRIBSARBPROC)GLRHIGetOpenGLFunction("wglCreateContextAttribsARB");

	wglMakeCurrent(GLRHIState.Context.WindowDeviceContext, nullptr);
	wglDeleteContext(dummyContext);

	int32 contextFlags = 0;
	if(contextConfig.Flags & GLRHI_FLAGS_FORWARD_COMPATIBLE)
	{
		contextFlags |= WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB;
	}
	if(contextConfig.Flags & GLRHI_FLAGS_DEBUG)
	{
		contextFlags |= WGL_CONTEXT_DEBUG_BIT_ARB;
	}

	// clang-format off
	const int32 contextAttributes[] =
	{
		WGL_CONTEXT_MAJOR_VERSION_ARB, contextConfig.MajorVersion,
		WGL_CONTEXT_MINOR_VERSION_ARB, contextConfig.MinorVersion,
		WGL_CONTEXT_PROFILE_MASK_ARB, (contextConfig.Profile == GLRHI_PROFILE_CORE) ? WGL_CONTEXT_CORE_PROFILE_BIT_ARB : WGL_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB,
		WGL_CONTEXT_FLAGS_ARB, contextFlags,
		0
	};
	// clang-format on

	GLRHIState.Context.Context = wglCreateContextAttribsARB(GLRHIState.Context.WindowDeviceContext,
															nullptr, contextAttributes);

	if(!wglMakeCurrent(GLRHIState.Context.WindowDeviceContext, GLRHIState.Context.Context))
	{
		return (false);
	}

	wglSwapIntervalEXT = (PFNWGLSWAPINTERVALEXTPROC)GLRHIGetOpenGLFunction("wglSwapIntervalEXT");

	GLRHISetVSync((contextConfig.Flags & GLRHI_FLAGS_VSYNC) != 0);

	GLRHIState.Context.Viewport.Width = windowWidth;
	GLRHIState.Context.Viewport.Height = windowHeight;
	GLRHIResize(GLRHIState.Context.Viewport.Width, GLRHIState.Context.Viewport.Height);
#else
	(void)contextConfig;
	(void)windowHandle;
	(void)windowWidth;
	(void)windowHeight;
	return (false);
#endif
	GLRHILoadFunctions();

	GLint majorVersion = 0, minorVersion = 0;
	glGetIntegerv(GL_MAJOR_VERSION, &majorVersion);
	glGetIntegerv(GL_MINOR_VERSION, &minorVersion);

	GLint profileMask = 0;
	glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profileMask);
	const char* profileUsed = "";
	if(profileMask & GL_CONTEXT_CORE_PROFILE_BIT)
	{
		profileUsed = "Core";
	}
	else if(profileMask & GL_CONTEXT_COMPATIBILITY_PROFILE_BIT)
	{
		profileUsed = "Compatibility";
	}

	GLint flagsMask = 0;
	glGetIntegerv(GL_CONTEXT_FLAGS, &flagsMask);
	bool IsForwardCompatible = false;
	bool IsDebug = false;
	if(flagsMask & GL_CONTEXT_FLAG_FORWARD_COMPATIBLE_BIT)
	{
		IsForwardCompatible = true;
	}
	if(flagsMask & GL_CONTEXT_FLAG_DEBUG_BIT)
	{
		IsDebug = true;
	}

	AG_LOG_DEBUG("GLRHI: Created an OpenGL context (%d.%d, %s Profile%s%s).", majorVersion,
				 minorVersion, profileUsed, (IsForwardCompatible) ? ", Forward Compatible" : "",
				 (IsDebug) ? ", Debug" : "");

	return (true);
}

bool GLRHIShutdown()
{
#if AG_PLATFORM_WINDOWS
	if(!wglMakeCurrent(GLRHIState.Context.WindowDeviceContext, nullptr) ||
	   !wglDeleteContext(GLRHIState.Context.Context))
	{
		return (false);
	}

	GLRHIState.Context.Context = nullptr;
#else
	return (false);
#endif

	return (true);
}

void GLRHIResize(uint16 windowWidth, uint16 windowHeight)
{
	GLRHIState.Context.Viewport.Width = windowWidth;
	GLRHIState.Context.Viewport.Height = windowHeight;
	glViewport(0, 0, GLRHIState.Context.Viewport.Width, GLRHIState.Context.Viewport.Height);
}

void GLRHIGetViewport(GLRHIViewport* viewport)
{
	*viewport = GLRHIState.Context.Viewport;
}

void GLRHIClear(real32 r, real32 g, real32 b, real32 a)
{
	const real32 clearColor[4] = { r, g, b, a };
	glClearBufferfv(GL_COLOR, 0, clearColor);
}

void GLRHIPresent()
{
#if AG_PLATFORM_WINDOWS
	SwapBuffers(GLRHIState.Context.WindowDeviceContext);
#endif
}

void GLRHISetVSync(bool enable)
{
#if AG_PLATFORM_WINDOWS
	if(wglSwapIntervalEXT && enable && !GLRHIState.Context.IsVSyncOn)
	{
		GLRHIState.Context.IsVSyncOn = true;
		wglSwapIntervalEXT(1);
	}
	else if(wglSwapIntervalEXT)
	{
		GLRHIState.Context.IsVSyncOn = false;
		wglSwapIntervalEXT(0);
	}
#else
	(void)enable;
#endif
}

bool GLRHIGetVSync()
{
	return (GLRHIState.Context.IsVSyncOn);
}

GLRHIVertexArray GLRHICreateVertexArray(const GLRHIVertexArrayDescription& description)
{
	GLuint vertexArray = 0;
	glCreateVertexArrays(1, &vertexArray);

	if(vertexArray == 0)
	{
		return (0);
	}

	for(usize i = 0; i < description.BindingCount; i++)
	{
		const GLRHIVertexBufferBinding& binding = description.Bindings[i];
		glVertexArrayVertexBuffer(vertexArray, binding.Binding, binding.Buffer, binding.Offset,
								  binding.Stride);
	};

	for(usize i = 0; i < description.AttributeCount; i++)
	{
		const GLRHIVertexAttribute& attribute = description.Attributes[i];

		GLenum type = GL_FLOAT;
		switch(attribute.Type)
		{
			case GLRHI_VERTEX_ATTRIBUTE_TYPE_FLOAT:
			{
				type = GL_FLOAT;
				break;
			}
		}

		glVertexArrayAttribFormat(vertexArray, attribute.Location, attribute.ComponentCount, type,
								  (attribute.Normalize) ? GL_TRUE : GL_FALSE, attribute.Offset);
		glVertexArrayAttribBinding(vertexArray, attribute.Location, attribute.Binding);
		glEnableVertexArrayAttrib(vertexArray, attribute.Location);
	}

	return (vertexArray);
}

void GLRHIBindVertexArray(GLRHIVertexArray vertexArray)
{
	glBindVertexArray(vertexArray);
}

void GLRHIDeleteVertexArray(GLRHIVertexArray& vertexArray)
{
	if(vertexArray != 0)
	{
		glDeleteVertexArrays(1, &vertexArray);
		vertexArray = 0;
	}
}

GLRHIBuffer GLRHICreateBuffer(const GLRHIBufferDescription& description)
{
	if(description.Size == 0)
	{
		return (0);
	}

	GLuint buffer = 0;
	glCreateBuffers(1, &buffer);

	if(buffer == 0)
	{
		return (0);
	}

	GLbitfield flags = 0;

	switch(description.Usage)
	{
		case GLRHI_BUFFER_USAGE_IMMUTABLE:
		{
			break;
		}

		case GLRHI_BUFFER_USAGE_MUTABLE:
		{
			flags |= GL_DYNAMIC_STORAGE_BIT;
			break;
		}
	}

	glNamedBufferStorage(buffer, description.Size, description.InitialData, flags);

	return (buffer);
}

void GLRHIUpdateBuffer(GLRHIBuffer buffer, uint32 offset, usize size, const void* data)
{
	glNamedBufferSubData(buffer, offset, size, data);
}

void GLRHIDeleteBuffer(GLRHIBuffer& buffer)
{
	if(buffer != 0)
	{
		glDeleteBuffers(1, &buffer);
		buffer = 0;
	}
}

GLRHIShaderProgram GLRHICreateShaderProgram(const GLRHIShaderProgramDescription& description)
{
	GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
	glShaderSource(vertexShader, 1, &description.VertexShaderSource, nullptr);
	glCompileShader(vertexShader);

	GLint compileStatus = 0;
	glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &compileStatus);
	if(!compileStatus)
	{
		char infoLog[512];
		glGetShaderInfoLog(vertexShader, sizeof(infoLog), nullptr, infoLog);
		AG_LOG_WARNING("GLRHI: Vertex shader compilation failed: %s.", infoLog);

		glDeleteShader(vertexShader);

		return (0);
	}

	GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
	glShaderSource(fragmentShader, 1, &description.FragmentShaderSource, nullptr);
	glCompileShader(fragmentShader);

	glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &compileStatus);
	if(!compileStatus)
	{
		char infoLog[512];
		glGetShaderInfoLog(fragmentShader, sizeof(infoLog), nullptr, infoLog);
		AG_LOG_WARNING("GLRHI: Fragment shader compilation failed: %s.", infoLog);

		glDeleteShader(vertexShader);
		glDeleteShader(fragmentShader);

		return (0);
	}

	GLuint shaderProgram = glCreateProgram();
	if(shaderProgram == 0)
	{
		glDeleteShader(vertexShader);
		glDeleteShader(fragmentShader);

		return (0);
	}

	glAttachShader(shaderProgram, vertexShader);
	glAttachShader(shaderProgram, fragmentShader);
	glLinkProgram(shaderProgram);

	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);

	return (shaderProgram);
}

void GLRHIBindShaderProgram(GLRHIShaderProgram shaderProgram)
{
	glUseProgram(shaderProgram);
}

void GLRHIDeleteShaderProgram(GLRHIShaderProgram& shaderProgram)
{
	if(shaderProgram != 0)
	{
		glDeleteProgram(shaderProgram);
		shaderProgram = 0;
	}
}

void GLRHISetUniform(const GLRHIUniformDescription& description)
{
	switch(description.Type)
	{
		case GLRHI_UNIFORM_TYPE_MAT4:
		{
			glProgramUniformMatrix4fv(description.ShaderProgram, description.Location, 1, GL_FALSE,
									  glm::value_ptr(description.Data.Matrix4));

			break;
		};
		case GLRHI_UNIFORM_TYPE_FLOAT:
		{
			glProgramUniform1f(description.ShaderProgram, description.Location,
							   description.Data.Float);
			break;
		};
	}
}

void GLRHIDraw(GLRHIPrimitive primitive, uint32 firstVertex, uint32 vertexCount)
{
	switch(primitive)
	{
		case GLRHI_PRIMITIVE_POINT:
		{
			glDrawArrays(GL_POINTS, firstVertex, vertexCount);
			break;
		}
		case GLRHI_PRIMITIVE_LINE:
		{
			glDrawArrays(GL_LINES, firstVertex, vertexCount);
			break;
		}
		case GLRHI_PRIMITIVE_TRIANGLE:
		{
			glDrawArrays(GL_TRIANGLES, firstVertex, vertexCount);
			break;
		}
	}
}