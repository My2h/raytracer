#version 330 core
void main() 
{ 
	// id 0 -> (0,0), id 1 -> (2,0), id 2 -> (0,2) 
	vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); 
	gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}