#include "Gfx.h"

#include "Shader.h"
#include "Surface.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <utility>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

GLuint Gfx::texture(const unsigned char* px, int w, int h, bool mipmap)
{
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    if (mipmap)
    {
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    }
    else
    {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glBindTexture(GL_TEXTURE_2D, 0);
    return id;
}

bool Gfx::init(const std::string& dir)
{
    GLint linked = 0;

    sceneShader = new Shader((dir + "/scene.vert").c_str(), (dir + "/scene.frag").c_str());
    glGetProgramiv(sceneShader->ID, GL_LINK_STATUS, &linked);
    if (!linked) { std::cout << "[Gfx] scene 着色器链接失败" << std::endl; return false; }

    overlayShader = new Shader((dir + "/overlay.vert").c_str(), (dir + "/overlay.frag").c_str());
    glGetProgramiv(overlayShader->ID, GL_LINK_STATUS, &linked);
    if (!linked) { std::cout << "[Gfx] overlay 着色器链接失败" << std::endl; return false; }

    // 所有表面花纹都在这里由算法生成，工程中不存在图片文件
    Bitmap wall = surface::wallpaper(512, 11u);
    Bitmap floorTex = surface::carpet(512, 23u);
    Bitmap ceilTex = surface::ceiling(512, 37u);
    Bitmap lampTex = surface::lampPanel(128);
    Bitmap exitTex = surface::exitPlate(160, 64);

    texWall = texture(wall.px.data(), wall.w, wall.h, true);
    texFloor = texture(floorTex.px.data(), floorTex.w, floorTex.h, true);
    texCeil = texture(ceilTex.px.data(), ceilTex.w, ceilTex.h, true);
    texLamp = texture(lampTex.px.data(), lampTex.w, lampTex.h, true);
    texExit = texture(exitTex.px.data(), exitTex.w, exitTex.h, true);

    unsigned char whitePx[4] = { 255, 255, 255, 255 };
    texWhite = texture(whitePx, 1, 1, false);

    // 场景 VAO：位置 / 法线 / UV / 环境光遮蔽 / 材质槽
    glGenVertexArrays(1, &vaoScene);
    glGenBuffers(1, &vboScene);
    glBindVertexArray(vaoScene);
    glBindBuffer(GL_ARRAY_BUFFER, vboScene);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, p));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, n));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, uv));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, occ));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, slot));
    glBindVertexArray(0);

    // 覆盖层用的单位四边形
    float quadData[] = {
        0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 1.0f, 0.0f,
        1.0f, 1.0f, 1.0f, 1.0f,
        0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 1.0f, 1.0f, 1.0f,
        0.0f, 1.0f, 0.0f, 1.0f
    };
    glGenVertexArrays(1, &vaoQuad);
    glGenBuffers(1, &vboQuad);
    glBindVertexArray(vaoQuad);
    glBindBuffer(GL_ARRAY_BUFFER, vboQuad);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadData), quadData, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glBindVertexArray(0);

    // 动态三角形（玩家朝向标记）
    glGenVertexArrays(1, &vaoArrow);
    glGenBuffers(1, &vboArrow);
    glBindVertexArray(vaoArrow);
    glBindBuffer(GL_ARRAY_BUFFER, vboArrow);
    glBufferData(GL_ARRAY_BUFFER, 3 * 4 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glBindVertexArray(0);

    // 小地图贴图
    glGenTextures(1, &texMap);
    glBindTexture(GL_TEXTURE_2D, texMap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    return true;
}

void Gfx::upload(const World& world)
{
    std::vector<MeshVertex> packed;
    int cursor = 0;
    for (int s = 0; s < SLOT_NUM; ++s)
    {
        firstVert[s] = cursor;
        vertCount[s] = (int)world.slotVerts[s].size();
        cursor += vertCount[s];
        packed.insert(packed.end(), world.slotVerts[s].begin(), world.slotVerts[s].end());
    }
    glBindBuffer(GL_ARRAY_BUFFER, vboScene);
    glBufferData(GL_ARRAY_BUFFER, packed.size() * sizeof(MeshVertex), packed.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Gfx::refreshMap(const World& world)
{
    std::vector<unsigned char> px;
    world.mapPixels(px);
    glBindTexture(GL_TEXTURE_2D, texMap);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, world.gx, world.gy, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Gfx::drawScene(const World& world, const glm::mat4& view, const glm::mat4& proj,
                    const glm::vec3& eye, float time, float figureAlpha)
{
    // 每帧只上传离眼睛最近的 12 盏灯
    std::vector<std::pair<float, int>> sorted;
    sorted.reserve(world.lamps.size());
    for (int i = 0; i < (int)world.lamps.size(); ++i)
        sorted.push_back({ glm::length(world.lamps[i].pos - eye), i });

    const int MAXL = 12;
    int n = (int)std::min<size_t>(MAXL, sorted.size());
    if (n > 0) std::partial_sort(sorted.begin(), sorted.begin() + n, sorted.end());

    std::vector<glm::vec3> lp, lc;
    std::vector<float> lw;
    for (int i = 0; i < n; ++i)
    {
        const Lamp& L = world.lamps[sorted[i].second];
        // 缓慢的呼吸，偶尔一次短促的暗降（不做全屏强闪）
        float breath = 1.0f - L.wobble * (0.5f + 0.5f * std::sin(time * L.rate + L.phase));
        float dip = std::pow(std::max(0.0f, std::sin(time * L.rate * 6.1f + L.phase * 3.0f)), 8.0f);
        float power = L.power * breath * (1.0f - 0.25f * L.wobble * dip);
        lp.push_back(L.pos);
        lc.push_back(L.tint);
        lw.push_back(power);
    }

    sceneShader->use();
    sceneShader->setMat4("uModel", glm::mat4(1.0f));
    sceneShader->setMat4("uView", view);
    sceneShader->setMat4("uProj", proj);
    sceneShader->setVec3("uEye", eye);
    sceneShader->setFloat("uAmbient", 0.15f);
    sceneShader->setVec3("uFogColor", glm::vec3(0.10f, 0.092f, 0.070f));
    sceneShader->setFloat("uFogNear", 3.0f);
    sceneShader->setFloat("uFogFar", 27.0f);
    sceneShader->setFloat("uTime", time);
    sceneShader->setInt("uLampCount", n);

    if (n > 0)
    {
        GLuint prog = sceneShader->ID;
        glUniform3fv(glGetUniformLocation(prog, "uLampPos"), n, &lp[0][0]);
        glUniform3fv(glGetUniformLocation(prog, "uLampTint"), n, &lc[0][0]);
        glUniform1fv(glGetUniformLocation(prog, "uLampPower"), n, lw.data());
    }

    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, texWall);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, texFloor);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, texCeil);
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, texLamp);
    glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, texExit);
    sceneShader->setInt("uWallMap", 0);
    sceneShader->setInt("uFloorMap", 1);
    sceneShader->setInt("uCeilMap", 2);
    sceneShader->setInt("uLampMap", 3);
    sceneShader->setInt("uExitMap", 4);

    glBindVertexArray(vaoScene);
    for (int s = 0; s < SLOT_NUM; ++s)
    {
        if (vertCount[s] == 0) continue;
        sceneShader->setFloat("uAlpha", 1.0f);
        glDrawArrays(GL_TRIANGLES, firstVert[s], vertCount[s]);
    }
    glBindVertexArray(0);
}

void Gfx::drawOverlay(int fbW, int fbH, const World& world, const glm::vec3& eye, float yawDeg)
{
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    overlayShader->use();
    overlayShader->setMat4("uProj", glm::ortho(0.0f, (float)fbW, (float)fbH, 0.0f, -1.0f, 1.0f));

    auto blit = [&](float x, float y, float w, float h, glm::vec4 tint, int mode, GLuint tex)
    {
        overlayShader->setVec4("uRect", x, y, w, h);
        overlayShader->setVec4("uTint", tint);
        overlayShader->setInt("uMode", mode);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        overlayShader->setInt("uTex", 0);
        glBindVertexArray(vaoQuad);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    };

    // 屏幕四角压暗
    blit(0.0f, 0.0f, (float)fbW, (float)fbH, glm::vec4(1.0f), 2, texWhite);

    // 右上角小地图：180 像素，外加一圈细边
    float scale = (float)fbH / 720.0f;
    float s = 180.0f * scale;
    float pad = 18.0f * scale;
    float mx = (float)fbW - s - pad;
    float my = pad;

    blit(mx - 5.0f, my - 5.0f, s + 10.0f, s + 10.0f, glm::vec4(0.0f, 0.0f, 0.0f, 0.55f), 3, texWhite);
    blit(mx, my, s, s, glm::vec4(1.0f, 1.0f, 1.0f, 0.94f), 0, texMap);

    // 朝向三角
    float wx = (float)world.gx * world.cell;
    float wz = (float)world.gy * world.cell;
    float px = mx + eye.x / wx * s;
    float py = my + eye.z / wz * s;
    float yaw = glm::radians(yawDeg);
    float dx = std::cos(yaw), dy = std::sin(yaw);
    float nx = -dy, ny = dx;
    float tip = 7.5f * scale, base = 4.2f * scale;

    float tri[12] = {
        px + dx * tip,           py + dy * tip,           0.0f, 0.0f,
        px - dx * base + nx * base, py - dy * base + ny * base, 0.0f, 0.0f,
        px - dx * base - nx * base, py - dy * base - ny * base, 0.0f, 0.0f
    };
    overlayShader->setVec4("uRect", 0.0f, 0.0f, 1.0f, 1.0f);
    overlayShader->setVec4("uTint", glm::vec4(0.93f, 0.22f, 0.18f, 1.0f));
    overlayShader->setInt("uMode", 1);
    glBindVertexArray(vaoArrow);
    glBindBuffer(GL_ARRAY_BUFFER, vboArrow);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(tri), tri);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // 准星：中心一个半透明小方块
    float c = 4.0f * scale;
    blit((float)fbW * 0.5f - c * 0.5f, (float)fbH * 0.5f - c * 0.5f, c, c,
         glm::vec4(1.0f, 1.0f, 1.0f, 0.20f), 1, texWhite);

    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}
