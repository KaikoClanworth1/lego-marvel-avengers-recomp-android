#version 310 es
// Own shader: hands the world's depth on to a bigger depth picture, pixel for pixel (nearest), so the game's displays are hidden by the world exactly where they were before
precision highp float;
layout(set = 0, binding = 0) uniform highp sampler2D d;
layout(location = 0) in highp vec4 uv;
void main() { gl_FragDepth = texture(d, uv.xy).r; }
