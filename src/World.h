#pragma once

#include <vector>
#include <glm/glm.hpp>

// 顶点：位置 / 法线 / 贴图坐标 / 接触阴影强度 / 材质槽
struct MeshVertex
{
    glm::vec3 p;
    glm::vec3 n;
    glm::vec2 uv;
    float occ;
    float slot;
};

// 灯：荧光灯管与它的光源是同一个位置
struct Lamp
{
    glm::vec3 pos;
    glm::vec3 tint;
    float power;
    float wobble;   // 亮度起伏幅度
    float phase;
    float rate;     // 起伏速度
};

// 房间矩形（用于房间-走廊式布局）
struct Chamber
{
    int x0, y0, x1, y1;   // 闭区间，含端点
    glm::ivec2 mid() const { return glm::ivec2((x0 + x1) / 2, (y0 + y1) / 2); }
};

enum Slot
{
    SLOT_WALL = 0,
    SLOT_FLOOR = 1,
    SLOT_CEIL = 2,
    SLOT_LAMP = 3,
    SLOT_FIGURE = 4,
    SLOT_EXIT = 5,
    SLOT_NUM = 6
};

class World
{
public:
    // 尺寸：27×27 格，单格 3 米，约 81 米见方
    int gx = 27;
    int gy = 27;
    float cell = 3.0f;
    float wallH = 2.9f;
    float stepH = 0.65f;

    std::vector<unsigned char> blocked;   // 1 表示墙体
    std::vector<int> tier;                     // 每格的地面层级（-2..2）
    std::vector<float> cornerH;                // (gx+1)*(gy+1) 顶点高度
    std::vector<MeshVertex> slotVerts[SLOT_NUM];
    std::vector<Lamp> lamps;
    std::vector<Chamber> chambers;

    glm::ivec2 spawn{ 1, 1 };
    glm::ivec2 exitCell{ -1, -1 };
    glm::ivec2 figureCell{ -1, -1 };
    glm::vec3 figureFace{ 0.0f, 0.0f, 1.0f };
    glm::vec3 figurePos{ 0.0f };

    int straightRuns = 0;
    int forkCells = 0;
    bool hasRise = false;
    bool hasFall = false;
    bool hasLevel = false;

    void build(unsigned seed);

    bool open(int i, int j) const;
    int tierAt(int i, int j) const;
    int openSides(int i, int j) const;
    glm::vec2 mid(int i, int j) const;
    float ground(float x, float z) const;
    bool canOccupy(float x, float z, float radius) const;
    void mapPixels(std::vector<unsigned char>& out) const;

private:
    void carve(int i, int j);
    void carveLine(int x0, int y0, int x1, int y1);
    void recountStats();
    void buildCorners();
    void buildMeshes();
};
