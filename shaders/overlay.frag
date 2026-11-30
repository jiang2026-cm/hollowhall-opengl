#version 330 core

in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uTex;
uniform vec4 uTint;
uniform int  uMode;   // 0=贴图 1=纯色 2=暗角 3=边框

void main()
{
    if (uMode == 0)
    {
        vec4 t = texture(uTex, vUV);
        FragColor = vec4(t.rgb * uTint.rgb, t.a * uTint.a);
    }
    else if (uMode == 1)
    {
        FragColor = uTint;
    }
    else if (uMode == 2)
    {
        // 四角压暗：中心完全透明，边缘才慢慢变暗
        vec2 p = vUV * 2.0 - 1.0;
        float r = length(p * vec2(1.0, 0.86));
        float a = smoothstep(0.55, 1.35, r) * 0.45;
        FragColor = vec4(0.0, 0.0, 0.0, a);
    }
    else
    {
        // 细边框：只有靠边的一圈不透明
        vec2 q = min(vUV, 1.0 - vUV);
        float edge = min(q.x, q.y);
        float a = (edge < 0.035) ? uTint.a : 0.0;
        FragColor = vec4(uTint.rgb, a);
    }
}
