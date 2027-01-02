#version 450 core

layout (binding = 0) uniform sampler2D textures[16];

in vec4 vertex_color;
in vec2 vertex_texture_coordinates;
flat in int vertex_texture_slot;

out vec4 fragment_color;

void main(void)
{
	vec4 texture_color = vec4(1.0);
	switch(vertex_texture_slot)
	{
		case 0:
		{
			texture_color = texture(textures[0], vertex_texture_coordinates);
			break;
		}

		case 1:
		{
			texture_color = texture(textures[1], vertex_texture_coordinates);
			break;
		}

		case 2:
		{
			texture_color = texture(textures[2], vertex_texture_coordinates);
			break;
		}

		case 3:
		{
			texture_color = texture(textures[3], vertex_texture_coordinates);
			break;
		}

		case 4:
		{
			texture_color = texture(textures[4], vertex_texture_coordinates);
			break;
		}

		case 5:
		{
			texture_color = texture(textures[5], vertex_texture_coordinates);
			break;
		}

		case 6:
		{
			texture_color = texture(textures[6], vertex_texture_coordinates);
			break;
		}

		case 7:
		{
			texture_color = texture(textures[7], vertex_texture_coordinates);
			break;
		}

		case 8:
		{
			texture_color = texture(textures[8], vertex_texture_coordinates);
			break;
		}

		case 9:
		{
			texture_color = texture(textures[9], vertex_texture_coordinates);
			break;
		}

		case 10:
		{
			texture_color = texture(textures[10], vertex_texture_coordinates);
			break;
		}

		case 11:
		{
			texture_color = texture(textures[11], vertex_texture_coordinates);
			break;
		}

		case 12:
		{
			texture_color = texture(textures[12], vertex_texture_coordinates);
			break;
		}

		case 13:
		{
			texture_color = texture(textures[13], vertex_texture_coordinates);
			break;
		}

		case 14:
		{
			texture_color = texture(textures[14], vertex_texture_coordinates);
			break;
		}

		case 15:
		{
			texture_color = texture(textures[15], vertex_texture_coordinates);
			break;
		}
	}

	fragment_color = texture_color * vertex_color;
}