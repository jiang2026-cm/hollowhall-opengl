#version 330 core

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in float vOcc;
in float vSlot;

out vec4 FragColor;

uniform sampler2D uWallMap;
uniform sampler2D uFloorMap;
uniform sampler2D uCeilMap;
uniform sampler2D uLampMap;
uniform sampler2D uExitMap;

uniform vec3  uEye;
uniform float uAmbient;
uniform vec3  uFogColor;
uniform float uFogNear;
uniform float uFogFar;
uniform float uAlpha;
uniform float uTime;

const int MAX_LAMP = 12;
uniform int   uLampCount;
uniform vec3  uLampPos[MAX_LAMP];
uniform vec3  uLampTint[MAX_LAMP];
uniform float uLampPower[MAX_LAMP];

void main()
{
    int slot = int(vSlot + 0.5);

    // ---- 取表面颜色：不同材质取不同贴图 ----
    vec3 albedo;
    if (slot == 0)      albedo = texture(uWallMap,  vUV).rgb;
    else if (slot == 1) albedo = texture(uFloorMap, vUV).rgb;
    else if (slot == 2) albedo = texture(uCeilMap,  vUV).rgb;
    else if (slot == 3) albedo = texture(uLampMap,  vUV).rgb;
    else if (slot == 5) albedo = texture(uExitMap,  vUV).rgb;
    else                albedo = vec3(0.012, 0.012, 0.014);

    if (slot == 4)
    {
        // 人形：纯黑剪影，只有一点点边缘反光，避免像贴纸
        FragColor = vec4(vec3(0.012, 0.012, 0.015), 1.0);
        return;
    }

    vec3 N = normalize(vNormal);
    vec3 V = normalize(uEye - vWorldPos);

    // ---- 逐盏灯累加：漫反射 + 少量高光，按距离衰减 ----
    vec3 diffuse = vec3(0.0);
    float spec = 0.0;
    for (int i = 0; i < uLampCount; ++i)
    {
        vec3 toLamp = uLampPos[i] - vWorldPos;
        float d = length(toLamp);
        vec3 L = toLamp / max(d, 0.001);
        float atten = 1.0 / (1.0 + 0.30 * d + 0.07 * d * d);

        float ndl = max(dot(N, L), 0.0);
        diffuse += uLampTint[i] * uLampPower[i] * atten * ndl;

        vec3 H = normalize(L + V);
        spec += pow(max(dot(N, H), 0.0), 24.0) * atten * uLampPower[i];
    }

    // 地面有点油光，墙面几乎不反光
    float specGain = (slot == 1) ? 0.16 : 0.035;
    vec3 ambientTerm = vec3(uAmbient * vOcc);
    if (slot == 2) ambientTerm += vec3(0.30 * vOcc);   // 天花背光，单独补一点，避免整片发黑
    vec3 lit = albedo * (diffuse + ambientTerm) + vec3(1.0, 0.95, 0.85) * spec * specGain;

    // 灯板与指示牌自发光
    if (slot == 3) lit = albedo * 0.95;
    if (slot == 5)
    {
        float pulse = 0.78 + 0.22 * sin(uTime * 0.9);
        lit = albedo * (1.1 + 0.6 * pulse);
    }

    // ---- 线性雾：远处融进偏黄的背景，地图边界自然看不见 ----
    float dist = length(uEye - vWorldPos);
    float fog = clamp((dist - uFogNear) / (uFogFar - uFogNear), 0.0, 1.0);
    vec3 finalColor = mix(lit, uFogColor, fog);

    FragColor = vec4(finalColor, uAlpha);
}
