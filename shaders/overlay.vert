#version 330 core

layout (location = 0) in vec2 aPos;
layout (location = 1) in vec2 aUV;

uniform mat4 uProj;
uniform vec4 uRect;

out vec2 vUV;

void main()
{
    vec2 p = vec2(aPos.x * uRect.z + uRect.x, aPos.y * uRect.w + uRect.y);
    vUV = aUV;
    gl_Position = uProj * vec4(p, 0.0, 1.0);
}
