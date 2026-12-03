#version 330 core
out vec4 FragColor;
uniform vec2 uResolution;            // image width, height in pixels
void main()
{
	vec2 ij = floor(gl_FragCoord.xy);            // integer pixel index, the book's i and j
	ij.y = uResolution.y - 1.0 - ij.y;           // the book counts rows from the top, OpenGL from the bottom
	float r = ij.x / (uResolution.x - 1.0);
	float g = ij.y / (uResolution.y - 1.0);
	FragColor = vec4(r, g, 0.0, 1.0);
}
