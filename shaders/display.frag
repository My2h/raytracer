#version 330 core

// Shows the ray-traced image, which the CPU uploads to a texture.

in vec2 TexCoord;
out vec4 FragColor;

uniform sampler2D renderedImage;

void main()
{
    // The ray tracer writes rows top to bottom, but OpenGL textures start at
    // the bottom, so flip vertically.
    FragColor = vec4(texture(renderedImage, vec2(TexCoord.x, 1.0 - TexCoord.y)).rgb, 1.0);
}
