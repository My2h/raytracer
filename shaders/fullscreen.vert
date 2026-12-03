#version 330 core

// Draws one triangle that covers the whole screen, with no vertex buffer.
// Bind an empty VAO and call: glDrawArrays(GL_TRIANGLES, 0, 3);

out vec2 TexCoord;

void main()
{
    // gl_VertexID 0, 1, 2 -> (0,0), (2,0), (0,2) in texture space
    vec2 uv = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    TexCoord = uv;
    gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0);
}
