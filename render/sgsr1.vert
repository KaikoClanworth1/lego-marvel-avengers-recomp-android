#version 310 es
// Own shader: one triangle that covers the picture
layout(location=0) out highp vec4 uv;
void main() { highp vec2 p = vec2(gl_VertexIndex == 1 ? 2.0 : 0.0, gl_VertexIndex == 2 ? 2.0 : 0.0); uv = vec4(p, 0.0, 0.0); gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0); }
