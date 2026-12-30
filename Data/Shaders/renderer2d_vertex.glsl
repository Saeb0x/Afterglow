#version 450 core

layout (location = 0) in vec2 position;
layout (location = 1) in vec4 color;
layout (location = 2) in vec2 texture_coordinates;
layout (location = 0) uniform mat4 projection_matrix;

out vec4 vertex_color;
out vec2 vertex_texture_coordinates;

void main(void)
{
	gl_Position = projection_matrix * vec4(position, 0.0, 1.0);

	vertex_color = color;
	vertex_texture_coordinates = texture_coordinates;
}