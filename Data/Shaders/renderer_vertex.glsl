#version 450 core

layout (location = 0) in vec2 position;
layout (location = 1) in vec4 color;

out vec4 vertex_color;

void main(void)
{
	gl_Position = vec4(position, 0.0, 1.0);
	vertex_color = color;
}