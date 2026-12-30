#version 450 core

layout (binding = 0) uniform sampler2D quad_texture;

in vec4 vertex_color;
in vec2 vertex_texture_coordinates;

out vec4 fragment_color;

void main(void)
{
	fragment_color = texture(quad_texture, vertex_texture_coordinates) * vertex_color;
}