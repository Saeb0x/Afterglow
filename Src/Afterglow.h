#if !defined(AG_AFTERGLOW_H)
#define AG_AFTERGLOW_H

#include "Core/Types.h"
#include "Core/Utility.h"

#include "GLM/ext/vector_float2.hpp"
#include "GLM/ext/vector_float4.hpp"

struct MemoryArena
{
	void* Base;
	uint64 Size;
	uint64 Used;
};

inline void InitializeMemoryArena(MemoryArena* arena, void* base, uint64 size)
{
	arena->Base = base;
	arena->Size = size;
	arena->Used = 0;
}

#define AG_POPULATE_MEMORY_ARENA(arena, struct)                                                    \
	(struct*)PopulateMemoryArena(arena, sizeof(struct), alignof(struct))
inline void* PopulateMemoryArena(MemoryArena* arena, uint64 size, uint64 alignment)
{
	if((alignment == 0) || ((alignment & (alignment - 1)) != 0))
	{
		// TODO(saeb): Handle.
		return (nullptr);
	}

	void* currentAddress = (void*)((uaddress)arena->Base + arena->Used);
	uint64 alignmentOffset =
		(alignment - ((uaddress)currentAddress & (alignment - 1))) & (alignment - 1);
	uint64 totalSize = alignmentOffset + size;

	if(totalSize > (arena->Size - arena->Used))
	{
		return (nullptr);
	}

	void* result = (void*)((uaddress)currentAddress + alignmentOffset);
	arena->Used += totalSize;

	return (result);
}

enum RendererDrawPrimitive
{
	RENDERER_DRAW_PRIMITIVE_POINT,
	RENDERER_DRAW_PRIMITIVE_LINE,
	RENDERER_DRAW_PRIMITIVE_TRIANGLE,
	RENDERER_DRAW_PRIMITIVE_QUAD
};

struct RendererDrawCommand
{
	RendererDrawPrimitive Primitive;

	union
	{
		struct
		{
			glm::vec2 Position;
			glm::vec4 Color;
		} Point;

		struct
		{
			glm::vec2 Positions[2];
			glm::vec4 Color;
		} Line;

		struct
		{
			glm::vec2 Positions[3];
			glm::vec4 Color;
		} Triangle;

		struct
		{
			glm::vec2 Positions[6];
			glm::vec4 Color;
		} Quad;

	} Data;
};

#define AG_RENDERER_MAX_DRAW_COMMANDS 1024
struct RendererDrawCommandsList
{
	RendererDrawCommand Commands[AG_RENDERER_MAX_DRAW_COMMANDS];
	uint32 Count;
};

#define AG_DRAW_SPRITE(drawCommandsList, position, size, color)                                    \
	RendererDrawCommand drawCommand = {};                                                          \
	drawCommand.Primitive = RENDERER_DRAW_PRIMITIVE_QUAD;                                          \
	drawCommand.Data.Quad.Positions[0] = position;                                                 \
	drawCommand.Data.Quad.Positions[1] = glm::vec2((position.x + size.x), position.y);             \
	drawCommand.Data.Quad.Positions[2] = glm::vec2(position.x, (position.y + size.y));             \
	drawCommand.Data.Quad.Positions[3] = glm::vec2((position.x + size.x), position.y);             \
	drawCommand.Data.Quad.Positions[4] = glm::vec2((position.x + size.x), (position.y + size.y));  \
	drawCommand.Data.Quad.Positions[5] = glm::vec2(position.x, (position.y + size.y));             \
	drawCommand.Data.Quad.Color = color;                                                           \
	PopulateDrawCommandsList(drawCommandsList, drawCommand);

inline void PopulateDrawCommandsList(RendererDrawCommandsList* drawCommandsList,
									 const RendererDrawCommand& drawCommand)
{
	if(drawCommandsList->Count >= AG_RENDERER_MAX_DRAW_COMMANDS)
	{
		AG_ASSERT(false);

		// TODO(saeb): Handle.
		return;
	}

	drawCommandsList->Commands[drawCommandsList->Count++] = drawCommand;
}

#endif