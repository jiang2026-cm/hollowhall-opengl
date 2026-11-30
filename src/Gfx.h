#pragma once

#include <string>
#include <glad/glad.h>
#include <glm/glm.hpp>

#include "World.h"

class Shader;

class Gfx
{
public:
    bool init(const std::string& shaderDir);
    void upload(const World& world);
    void refreshMap(const World& world);

    void drawScene(const World& world, const glm::mat4& view, const glm::mat4& proj,
                   const glm::vec3& eye, float time, float figureAlpha);
    void drawOverlay(int fbW, int fbH, const World& world, const glm::vec3& eye, float yawDeg);

private:
    Shader* sceneShader = nullptr;
    Shader* overlayShader = nullptr;

    GLuint vaoScene = 0, vboScene = 0;
    GLuint vaoQuad = 0, vboQuad = 0;
    GLuint vaoArrow = 0, vboArrow = 0;
    GLuint texWall = 0, texFloor = 0, texCeil = 0, texLamp = 0, texExit = 0;
    GLuint texWhite = 0, texMap = 0;

    int firstVert[SLOT_NUM] = { 0 };
    int vertCount[SLOT_NUM] = { 0 };

    GLuint texture(const unsigned char* px, int w, int h, bool mipmap);
};
