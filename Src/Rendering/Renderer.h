#if !defined(AG_RENDERER_H)
#define AG_RENDERER_H

#include "GLM/ext/vector_float2.hpp"
#include "GLM/ext/vector_float4.hpp"

bool RendererInit();
bool RendererShutdown();

void RendererBegin();
void RendererEnd();

void RendererDrawPoint(const glm::vec2& position, const glm::vec4& color);
void RendererDrawLine(const glm::vec2& start, const glm::vec2& end, const glm::vec4& color);
void RendererDrawTriangle(const glm::vec2& a, const glm::vec2& b, const glm::vec2& c,
						  const glm::vec4& color);
void RendererDrawQuad(const glm::vec2& position, const glm::vec2& size, const glm::vec4& color);

#endif