#include "Renderer.h"

#include "Core/Log.h"
#include "Platform/Platform.h"
#include "RHI/OpenGL/GLRHI.h"

#include "GLM/ext/matrix_float4x4.hpp"
#include "GLM/gtc/matrix_transform.hpp"

#define AG_RENDERER_MAX_VERTICES 16384
#define AG_RENDERER_MAX_COMMANDS 1024

struct RendererVertex
{
	glm::vec2 Position;
	glm::vec4 Color;
};

struct RendererDrawCommand
{
	GLRHIPrimitive Primitive;

	uint32 FirstVertex;
	uint32 VertexCount;
};

static struct
{
	GLRHIVertexArray VertexArray;
	GLRHIBuffer VertexBuffer;
	GLRHIShaderProgram ShaderProgram;

	RendererVertex Vertices[AG_RENDERER_MAX_VERTICES];
	uint32 VertexCount;

	RendererDrawCommand Commands[AG_RENDERER_MAX_COMMANDS];
	uint32 CommandCount;

	glm::mat4 ViewProjectionMatrix;
} RendererState;

static void RendererSubmit(GLRHIPrimitive primitive, const RendererVertex* vertices,
						   uint32 vertexCount)
{
	if(((RendererState.VertexCount + vertexCount) > AG_RENDERER_MAX_VERTICES) ||
	   (RendererState.CommandCount >= AG_RENDERER_MAX_COMMANDS))
	{
		AG_LOG_WARNING("Renderer: Couldn't submit more (buffer full or commands maxed).");
		return;
	}

	uint32 firstVertex = RendererState.VertexCount;
	for(usize i = 0; i < vertexCount; i++)
	{
		RendererState.Vertices[RendererState.VertexCount++] = vertices[i];
	}

	if(RendererState.CommandCount > 0)
	{
		RendererDrawCommand& previousDrawCommand =
			RendererState.Commands[RendererState.CommandCount - 1];

		if(previousDrawCommand.Primitive == primitive &&
		   ((previousDrawCommand.FirstVertex + previousDrawCommand.VertexCount) == firstVertex))
		{
			previousDrawCommand.VertexCount += vertexCount;
			return;
		}
	}

	RendererState.Commands[RendererState.CommandCount++] = { primitive, firstVertex, vertexCount };
}

bool RendererInit()
{
	GLRHIBufferDescription bufferDescription = {};
	bufferDescription.Usage = GLRHI_BUFFER_USAGE_MUTABLE;
	bufferDescription.Size = AG_RENDERER_MAX_VERTICES * sizeof(RendererVertex);
	bufferDescription.InitialData = nullptr;

	RendererState.VertexBuffer = GLRHICreateBuffer(bufferDescription);
	if(!RendererState.VertexBuffer)
	{
		return (false);
	}

	GLRHIVertexArrayDescription vertexArrayDescription = {};

	// clang-format off
	const GLRHIVertexAttribute attributes[] = {
		{
			0,
			0,
			2,
			GLRHI_VERTEX_ATTRIBUTE_TYPE_FLOAT,
			false,
			offsetof(RendererVertex, Position)
		},
		{
			1,
			0,
			4,
			GLRHI_VERTEX_ATTRIBUTE_TYPE_FLOAT,
			false,
			offsetof(RendererVertex, Color)
		}
	};

	const GLRHIVertexBufferBinding bindings[] = {
		{
			0,
			RendererState.VertexBuffer,
			0,
			sizeof(RendererVertex)
		}
	};
	// clang-format on

	vertexArrayDescription.Attributes = attributes;
	vertexArrayDescription.AttributeCount = 2;
	vertexArrayDescription.Bindings = bindings;
	vertexArrayDescription.BindingCount = 1;

	RendererState.VertexArray = GLRHICreateVertexArray(vertexArrayDescription);
	if(!RendererState.VertexArray)
	{
		return (false);
	}

	char vertexShaderSource[512] = {};
	char fragmentShaderSource[512] = {};

	if(!PlatformReadFile(vertexShaderSource, sizeof(vertexShaderSource),
						 "C:/Dev/Afterglow/Data/Shaders/renderer_vertex.glsl") ||
	   !PlatformReadFile(fragmentShaderSource, sizeof(fragmentShaderSource),
						 "C:/Dev/Afterglow/Data/Shaders/renderer_fragment.glsl"))
	{
		RendererShutdown();
		return (false);
	}

	GLRHIShaderProgramDescription shaderProgramDescription = {};
	shaderProgramDescription.VertexShaderSource = vertexShaderSource;
	shaderProgramDescription.FragmentShaderSource = fragmentShaderSource;

	RendererState.ShaderProgram = GLRHICreateShaderProgram(shaderProgramDescription);
	if(!RendererState.ShaderProgram)
	{
		return (false);
	}

	return (true);
}

bool RendererShutdown()
{
	if(RendererState.ShaderProgram)
	{
		GLRHIDeleteShaderProgram(RendererState.ShaderProgram);
	}

	if(RendererState.VertexArray)
	{
		GLRHIDeleteVertexArray(RendererState.VertexArray);
	}

	if(RendererState.VertexBuffer)
	{
		GLRHIDeleteBuffer(RendererState.VertexBuffer);
	}

	RendererState.VertexCount = 0;
	RendererState.CommandCount = 0;

	return (true);
}

void RendererBegin()
{
	GLRHIViewport viewport = {};
	GLRHIGetViewport(&viewport);
	RendererState.ViewProjectionMatrix =
		glm::ortho(0.0f, (real32)viewport.Width, (real32)viewport.Height, 0.0f);

	GLRHIUniformDescription uniformDescription = {};
	uniformDescription.ShaderProgram = RendererState.ShaderProgram;
	uniformDescription.Location = 2;
	uniformDescription.Type = GLRHI_UNIFORM_TYPE_MAT4;
	uniformDescription.Data.Matrix4 = RendererState.ViewProjectionMatrix;
	GLRHISetUniform(uniformDescription);

	RendererState.VertexCount = 0;
	RendererState.CommandCount = 0;
}

void RendererEnd()
{
	if(RendererState.VertexCount == 0 || RendererState.CommandCount == 0)
	{
		return;
	}

	GLRHIUpdateBuffer(RendererState.VertexBuffer, 0,
					  RendererState.VertexCount * sizeof(RendererVertex), RendererState.Vertices);

	GLRHIBindVertexArray(RendererState.VertexArray);
	GLRHIBindShaderProgram(RendererState.ShaderProgram);

	for(uint32 i = 0; i < RendererState.CommandCount; ++i)
	{
		const RendererDrawCommand& command = RendererState.Commands[i];
		GLRHIDraw(command.Primitive, command.FirstVertex, command.VertexCount);
	}
}

void RendererDrawPoint(const glm::vec2& position, const glm::vec4& color)
{
	const RendererVertex vertices[] = { { position, color } };
	RendererSubmit(GLRHI_PRIMITIVE_POINT, vertices, 1);
}

void RendererDrawLine(const glm::vec2& start, const glm::vec2& end, const glm::vec4& color)
{
	const RendererVertex vertices[] = { { start, color }, { end, color } };
	RendererSubmit(GLRHI_PRIMITIVE_LINE, vertices, 2);
}

void RendererDrawTriangle(const glm::vec2& a, const glm::vec2& b, const glm::vec2& c,
						  const glm::vec4& color)
{
	const RendererVertex vertices[] = { { a, color }, { b, color }, { c, color } };
	RendererSubmit(GLRHI_PRIMITIVE_TRIANGLE, vertices, 3);
}

void RendererDrawQuad(const glm::vec2& position, const glm::vec2& size, const glm::vec4& color)
{
	const glm::vec2 topLeft = position;
	const glm::vec2 topRight = position + glm::vec2(size.x, 0.0f);
	const glm::vec2 bottomLeft = position + glm::vec2(0.0f, size.y);
	const glm::vec2 bottomRight = position + size;

	// clang-format off
	const RendererVertex vertices[] = {
		{ topLeft, color },
		{ topRight, color },
		{ bottomLeft, color },
		{ topRight, color },
		{ bottomRight, color },
		{ bottomLeft, color }
	};
	// clang-format on

	RendererSubmit(GLRHI_PRIMITIVE_TRIANGLE, vertices, 6);
}