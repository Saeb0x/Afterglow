#if !defined(AG_GLRHI_H)
#define AG_GLRHI_H

#include "Core/Types.h"
#include "GLM/ext/matrix_float4x4.hpp"

enum GLRHIProfile
{
	GLRHI_PROFILE_CORE,
	GLRHI_PROFILE_COMPATIBILITY
};

enum GLRHIFlags
{
	GLRHI_FLAGS_NONE,
	GLRHI_FLAGS_FORWARD_COMPATIBLE = 1 << 0,
	GLRHI_FLAGS_DEBUG = 1 << 1,
	GLRHI_FLAGS_VSYNC = 1 << 2
};

struct GLRHIContextConfig
{
	uint8 MajorVersion;
	uint8 MinorVersion;
	GLRHIProfile Profile;
	GLRHIFlags Flags;
};

struct GLRHIViewport
{
	uint16 Width;
	uint16 Height;
};

typedef uint32 GLRHIVertexArray;
typedef uint32 GLRHIBuffer;
typedef uint32 GLRHIShaderProgram;

enum GLRHIBufferType
{
	GLRHI_BUFFER_TYPE_VERTEX
};

enum GLRHIBufferUsage
{
	GLRHI_BUFFER_USAGE_IMMUTABLE,
	GLRHI_BUFFER_USAGE_MUTABLE
};

struct GLRHIBufferDescription
{
	GLRHIBufferType Type;
	GLRHIBufferUsage Usage;
	usize Size;
	const void* InitialData;
};

enum GLRHIVertexAttributeType
{
	GLRHI_VERTEX_ATTRIBUTE_TYPE_FLOAT
};

struct GLRHIVertexAttribute
{
	uint8 Location;
	uint8 Binding;
	uint8 ComponentCount;
	GLRHIVertexAttributeType Type;
	bool Normalize;
	uint32 Offset;
};

struct GLRHIVertexBufferBinding
{
	uint8 Binding;
	GLRHIBuffer Buffer;
	uint32 Offset;
	uint32 Stride;
};

struct GLRHIVertexArrayDescription
{
	const GLRHIVertexAttribute* Attributes;
	uint32 AttributeCount;

	const GLRHIVertexBufferBinding* Bindings;
	uint32 BindingCount;
};

struct GLRHIShaderProgramDescription
{
	const char* VertexShaderSource;
	const char* FragmentShaderSource;
};

enum GLRHIPrimitive
{
	GLRHI_PRIMITIVE_POINT,
	GLRHI_PRIMITIVE_LINE,
	GLRHI_PRIMITIVE_TRIANGLE
};

enum GLRHIUniformType
{
	GLRHI_UNIFORM_TYPE_MAT4,
	GLRHI_UNIFORM_TYPE_FLOAT
};

struct GLRHIUniformDescription
{
	GLRHIShaderProgram ShaderProgram;
	uint8 Location;

	GLRHIUniformType Type;

	union
	{
		glm::mat4 Matrix4;
		float Float;
	} Data;
};

bool GLRHIInit(const GLRHIContextConfig& contextConfig, void* windowHandle, uint16 windowWidth,
			   uint16 windowHeight);
bool GLRHIShutdown();
void GLRHIResize(uint16 windowWidth, uint16 windowHeight);
void GLRHIGetViewport(GLRHIViewport* viewport);
void GLRHIClear(real32 r, real32 g, real32 b, real32 a);
void GLRHIPresent();
void GLRHISetVSync(bool enable);
bool GLRHIGetVSync();

GLRHIVertexArray GLRHICreateVertexArray(const GLRHIVertexArrayDescription& description);
void GLRHIBindVertexArray(GLRHIVertexArray vertexArray);
void GLRHIDeleteVertexArray(GLRHIVertexArray& vertexArray);

GLRHIBuffer GLRHICreateBuffer(const GLRHIBufferDescription& description);
void GLRHIUpdateBuffer(GLRHIBuffer buffer, uint32 offset, usize size, const void* data);
void GLRHIDeleteBuffer(GLRHIBuffer& buffer);

GLRHIShaderProgram GLRHICreateShaderProgram(const GLRHIShaderProgramDescription& description);
void GLRHIBindShaderProgram(GLRHIShaderProgram shaderProgram);
void GLRHIDeleteShaderProgram(GLRHIShaderProgram& shaderProgram);

void GLRHISetUniform(const GLRHIUniformDescription& description);

void GLRHIDraw(GLRHIPrimitive primitive, uint32 firstVertex, uint32 vertexCount);

#endif