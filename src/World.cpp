#include "World.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <queue>
#include <random>

namespace
{
    const int DIRS[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    const float WALL_TILE = 2.0f;   // 墙纸在世界中每 2 米重复
    const float FLOOR_TILE = 1.6f;  // 地毯每 1.6 米重复
    const float CEIL_TILE = 2.4f;   // 天花每 2.4 米重复（正好两块板）

    // 一次压入一个四边面（顺时针给点），法线与贴图坐标由调用者决定
    void quad(std::vector<MeshVertex>& out,
              const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d,
              const glm::vec3& n,
              const glm::vec2& ta, const glm::vec2& tb, const glm::vec2& tc, const glm::vec2& td,
              float oa, float ob, float oc, float od,
              float slot)
    {
        out.push_back({ a, n, ta, oa, slot });
        out.push_back({ b, n, tb, ob, slot });
        out.push_back({ c, n, tc, oc, slot });
        out.push_back({ a, n, ta, oa, slot });
        out.push_back({ c, n, tc, oc, slot });
        out.push_back({ d, n, td, od, slot });
    }
}

bool World::open(int i, int j) const
{
    if (i < 0 || j < 0 || i >= gx || j >= gy) return false;
    return blocked[(size_t)j * gx + i] == 0;
}

int World::tierAt(int i, int j) const
{
    if (i < 0 || j < 0 || i >= gx || j >= gy) return 0;
    return tier[(size_t)j * gx + i];
}

int World::openSides(int i, int j) const
{
    int n = 0;
    for (int d = 0; d < 4; ++d)
        if (open(i + DIRS[d][0], j + DIRS[d][1])) ++n;
    return n;
}

glm::vec2 World::mid(int i, int j) const
{
    return glm::vec2((i + 0.5f) * cell, (j + 0.5f) * cell);
}

void World::carve(int i, int j)
{
    if (i < 0 || j < 0 || i >= gx || j >= gy) return;
    blocked[(size_t)j * gx + i] = 0;
}

void World::carveLine(int x0, int y0, int x1, int y1)
{
    int x = x0, y = y0;
    carve(x, y);
    while (x != x1) { x += (x1 > x) ? 1 : -1; carve(x, y); }
    while (y != y1) { y += (y1 > y) ? 1 : -1; carve(x, y); }
}

float World::ground(float x, float z) const
{
    float fx = std::min(std::max(x / cell, 0.0f), (float)gx - 0.001f);
    float fz = std::min(std::max(z / cell, 0.0f), (float)gy - 0.001f);
    int i = (int)fx, j = (int)fz;
    float u = fx - i, v = fz - j;
    auto H = [&](int a, int b) { return cornerH[(size_t)b * (gx + 1) + a]; };
    float h0 = H(i, j) + (H(i + 1, j) - H(i, j)) * u;
    float h1 = H(i, j + 1) + (H(i + 1, j + 1) - H(i, j + 1)) * u;
    return h0 + (h1 - h0) * v;
}

bool World::canOccupy(float x, float z, float radius) const
{
    int i = (int)std::floor(x / cell);
    int j = (int)std::floor(z / cell);
    if (!open(i, j)) return false;

    float lx = x - i * cell;
    float lz = z - j * cell;

    if (!open(i - 1, j) && lx < radius) return false;
    if (!open(i + 1, j) && lx > cell - radius) return false;
    if (!open(i, j - 1) && lz < radius) return false;
    if (!open(i, j + 1) && lz > cell - radius) return false;
    return true;
}

void World::recountStats()
{
    straightRuns = 0;
    forkCells = 0;

    for (int j = 0; j < gy; ++j)
    {
        int run = 0;
        for (int i = 0; i <= gx; ++i)
        {
            if (i < gx && open(i, j)) ++run;
            else { if (run >= 6) ++straightRuns; run = 0; }
        }
    }
    for (int i = 0; i < gx; ++i)
    {
        int run = 0;
        for (int j = 0; j <= gy; ++j)
        {
            if (j < gy && open(i, j)) ++run;
            else { if (run >= 6) ++straightRuns; run = 0; }
        }
    }
    for (int j = 0; j < gy; ++j)
        for (int i = 0; i < gx; ++i)
            if (open(i, j) && openSides(i, j) >= 3) ++forkCells;
}

void World::buildCorners()
{
    cornerH.assign((size_t)(gx + 1) * (gy + 1), 0.0f);
    for (int j = 0; j <= gy; ++j)
    {
        for (int i = 0; i <= gx; ++i)
        {
            float sum = 0.0f;
            int n = 0;
            for (int dj = -1; dj <= 0; ++dj)
            {
                for (int di = -1; di <= 0; ++di)
                {
                    int ci = i + di, cj = j + dj;
                    if (!open(ci, cj)) continue;
                    sum += tierAt(ci, cj) * stepH;
                    ++n;
                }
            }
            cornerH[(size_t)j * (gx + 1) + i] = n ? sum / (float)n : 0.0f;
        }
    }
}

// 角点阴影：四周可通行格越少，越靠近墙角，就越暗
static float cornerOcc(int openCount)
{
    return 0.50f + 0.50f * (float)openCount / 4.0f;
}

void World::buildMeshes()
{
    for (int m = 0; m < SLOT_NUM; ++m) slotVerts[m].clear();

    auto cornerOpenCount = [&](int i, int j)
    {
        int n = 0;
        for (int dj = -1; dj <= 0; ++dj)
            for (int di = -1; di <= 0; ++di)
                if (open(i + di, j + dj)) ++n;
        return n;
    };
    auto H = [&](int i, int j) { return cornerH[(size_t)j * (gx + 1) + i]; };
    auto O = [&](int i, int j) { return cornerOcc(cornerOpenCount(i, j)); };

    for (int j = 0; j < gy; ++j)
    {
        for (int i = 0; i < gx; ++i)
        {
            if (!open(i, j)) continue;

            float x0 = i * cell, x1 = (i + 1) * cell;
            float z0 = j * cell, z1 = (j + 1) * cell;
            float h00 = H(i, j), h10 = H(i + 1, j), h01 = H(i, j + 1), h11 = H(i + 1, j + 1);

            // 地面
            quad(slotVerts[SLOT_FLOOR],
                 { x0, h00, z0 }, { x1, h10, z0 }, { x1, h11, z1 }, { x0, h01, z1 },
                 { 0, 1, 0 },
                 { x0 / FLOOR_TILE, z0 / FLOOR_TILE }, { x1 / FLOOR_TILE, z0 / FLOOR_TILE },
                 { x1 / FLOOR_TILE, z1 / FLOOR_TILE }, { x0 / FLOOR_TILE, z1 / FLOOR_TILE },
                 O(i, j), O(i + 1, j), O(i + 1, j + 1), O(i, j + 1), SLOT_FLOOR);

            // 天花
            quad(slotVerts[SLOT_CEIL],
                 { x0, h00 + wallH, z0 }, { x1, h10 + wallH, z0 },
                 { x1, h11 + wallH, z1 }, { x0, h01 + wallH, z1 },
                 { 0, -1, 0 },
                 { x0 / CEIL_TILE, z0 / CEIL_TILE }, { x1 / CEIL_TILE, z0 / CEIL_TILE },
                 { x1 / CEIL_TILE, z1 / CEIL_TILE }, { x0 / CEIL_TILE, z1 / CEIL_TILE },
                 O(i, j), O(i + 1, j), O(i + 1, j + 1), O(i, j + 1), SLOT_CEIL);

            // 四面的墙（只朝可通行的一侧立）
            auto wall = [&](glm::vec3 a, glm::vec3 b, glm::vec3 n, float len)
            {
                quad(slotVerts[SLOT_WALL],
                     a, b, b + glm::vec3(0, wallH, 0), a + glm::vec3(0, wallH, 0), n,
                     { 0.0f, 0.0f }, { len / WALL_TILE, 0.0f },
                     { len / WALL_TILE, wallH / WALL_TILE }, { 0.0f, wallH / WALL_TILE },
                     0.46f, 0.46f, 0.96f, 0.96f, SLOT_WALL);
            };

            if (!open(i - 1, j)) wall({ x0, h00, z0 }, { x0, h01, z1 }, { 1, 0, 0 }, cell);
            if (!open(i + 1, j)) wall({ x1, h11, z1 }, { x1, h10, z0 }, { -1, 0, 0 }, cell);
            if (!open(i, j - 1)) wall({ x0, h00, z0 }, { x1, h10, z0 }, { 0, 0, 1 }, cell);
            if (!open(i, j + 1)) wall({ x1, h11, z1 }, { x0, h01, z1 }, { 0, 0, -1 }, cell);
        }
    }

    // 灯板：与灯的位置重合，朝向向下
    for (const Lamp& L : lamps)
    {
        if (L.tint.r < 0.6f) continue;   // 出口牌的红光不画灯板
        float px = L.pos.x, pz = L.pos.z;
        float py = L.pos.y + 0.10f;
        int i = (int)(px / cell), j = (int)(pz / cell);
        bool alongX = open(i - 1, j) && open(i + 1, j);
        float hx = alongX ? 0.92f : 0.30f;
        float hz = alongX ? 0.30f : 0.92f;
        quad(slotVerts[SLOT_LAMP],
             { px - hx, py, pz - hz }, { px + hx, py, pz - hz },
             { px + hx, py, pz + hz }, { px - hx, py, pz + hz },
             { 0, -1, 0 }, { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 },
             1.0f, 1.0f, 1.0f, 1.0f, SLOT_LAMP);
    }

    // 出口牌：贴在封闭墙上，牌面朝向通道
    if (exitCell.x >= 0)
    {
        int i = exitCell.x, j = exitCell.y;
        float cx = (i + 0.5f) * cell;
        float cz = (j + 0.5f) * cell;
        float fy = H(i, j);
        float sy = fy + 2.0f;
        glm::vec3 n(0, 0, 1);
        glm::vec3 c(cx, sy, cz);
        bool ok = false;

        if (!open(i, j - 1)) { c = { cx, sy, j * cell + 0.015f }; n = { 0, 0, 1 }; ok = true; }
        else if (!open(i, j + 1)) { c = { cx, sy, (j + 1) * cell - 0.015f }; n = { 0, 0, -1 }; ok = true; }
        else if (!open(i - 1, j)) { c = { i * cell + 0.015f, sy, cz }; n = { 1, 0, 0 }; ok = true; }
        else if (!open(i + 1, j)) { c = { (i + 1) * cell - 0.015f, sy, cz }; n = { -1, 0, 0 }; ok = true; }

        if (ok)
        {
            glm::vec3 right = glm::normalize(glm::cross(glm::vec3(0, 1, 0), n));
            glm::vec3 up(0, 1, 0);
            float hw = 0.40f, hh = 0.135f;
            quad(slotVerts[SLOT_EXIT],
                 c - right * hw - up * hh, c + right * hw - up * hh,
                 c + right * hw + up * hh, c - right * hw + up * hh,
                 n, { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 },
                 1.0f, 1.0f, 1.0f, 1.0f, SLOT_EXIT);
        }
    }

    // 人形：两个竖直面拼出身体与头，贴在走廊一侧
    if (figureCell.x >= 0)
    {
        int i = figureCell.x, j = figureCell.y;
        float cx = (i + 0.5f) * cell;
        float cz = (j + 0.5f) * cell;
        if (open(i, j + 1)) { cz = j * cell + 0.6f; figureFace = { 0, 0, 1 }; }
        else if (open(i, j - 1)) { cz = (j + 1) * cell - 0.6f; figureFace = { 0, 0, -1 }; }
        else if (open(i + 1, j)) { cx = i * cell + 0.6f; figureFace = { 1, 0, 0 }; }
        else if (open(i - 1, j)) { cx = (i + 1) * cell - 0.6f; figureFace = { -1, 0, 0 }; }

        float fy = H(i, j);
        glm::vec3 right = glm::normalize(glm::cross(glm::vec3(0, 1, 0), figureFace));

        auto body = [&](float halfW, float y0, float y1)
        {
            glm::vec3 base(cx, fy + y0, cz);
            glm::vec3 top(cx, fy + y1, cz);
            quad(slotVerts[SLOT_FIGURE],
                 base - right * halfW, base + right * halfW,
                 top + right * halfW, top - right * halfW,
                 figureFace, { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 },
                 1, 1, 1, 1, SLOT_FIGURE);
        };
        figurePos = glm::vec3(cx, fy + 0.9f, cz);
        body(0.25f, 0.0f, 1.55f);
        body(0.12f, 1.55f, 1.84f);
    }
}

void World::build(unsigned seed)
{
    std::mt19937 rng(seed);
    blocked.assign((size_t)gx * gy, 1);
    tier.assign((size_t)gx * gy, 0);
    chambers.clear();
    lamps.clear();

    // ---------- 1. 撒房间 ----------
    int attempt = 0;
    while ((int)chambers.size() < 13 && attempt < 500)
    {
        ++attempt;
        int w = 3 + (int)(rng() % 4);
        int h = 3 + (int)(rng() % 4);
        int x0 = 1 + (int)(rng() % std::max(1, gx - w - 2));
        int y0 = 1 + (int)(rng() % std::max(1, gy - h - 2));
        int x1 = x0 + w - 1, y1 = y0 + h - 1;

        bool clash = false;
        for (int y = y0 - 1; y <= y1 + 1 && !clash; ++y)
            for (int x = x0 - 1; x <= x1 + 1; ++x)
                if (open(x, y)) { clash = true; break; }
        if (clash) continue;

        chambers.push_back({ x0, y0, x1, y1 });
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                carve(x, y);
    }

    // ---------- 2. 房间之间用 L 形走廊串起来（保证整体连通）----------
    for (size_t k = 1; k < chambers.size(); ++k)
    {
        glm::ivec2 a = chambers[k - 1].mid();
        glm::ivec2 b = chambers[k].mid();
        if (rng() % 2) carveLine(a.x, a.y, b.x, a.y);
        else carveLine(a.x, a.y, a.x, b.y);
        carveLine(a.x, b.y, b.x, b.y);
    }
    // 再补几条环路，避免整张图只有一条主干
    for (size_t k = 0; k + 2 < chambers.size(); k += 2)
    {
        glm::ivec2 a = chambers[k].mid();
        glm::ivec2 b = chambers[k + 2].mid();
        carveLine(a.x, a.y, b.x, a.y);
        carveLine(b.x, a.y, b.x, b.y);
    }

    // ---------- 3. 长直走廊 ----------
    auto digStraight = [&](bool horizontal)
    {
        int len = 8 + (int)(rng() % 5);
        if (horizontal)
        {
            int row = 1 + (int)(rng() % (gy - 2));
            int col = 1 + (int)(rng() % std::max(1, gx - len - 2));
            for (int t = 0; t < len; ++t) carve(col + t, row);
        }
        else
        {
            int col = 1 + (int)(rng() % (gx - 2));
            int row = 1 + (int)(rng() % std::max(1, gy - len - 2));
            for (int t = 0; t < len; ++t) carve(col, row + t);
        }
    };
    for (int k = 0; k < 9; ++k) digStraight((rng() % 2) == 0);
    recountStats();
    int guard = 0;
    while (straightRuns < 8 && guard < 40) { digStraight((rng() % 2) == 0); recountStats(); ++guard; }

    // ---------- 4. 高度层级：正弦场取整后再做落差约束 ----------
    float sa = (float)(rng() % 1000) * 0.01f;
    float sb = (float)(rng() % 1000) * 0.01f;
    for (int j = 0; j < gy; ++j)
    {
        for (int i = 0; i < gx; ++i)
        {
            if (!open(i, j)) continue;
            float raw = 1.6f * std::sin(i * 0.52f + sa) + 1.6f * std::cos(j * 0.44f + sb);
            int t = (int)std::lround(raw);
            tier[(size_t)j * gx + i] = std::min(2, std::max(-2, t));
        }
    }
    // 相邻落差不许超过 1 层：多轮把过高的格子往下拉
    for (int pass = 0; pass < 70; ++pass)
    {
        bool dirty = false;
        for (int j = 0; j < gy; ++j)
        {
            for (int i = 0; i < gx; ++i)
            {
                if (!open(i, j)) continue;
                int lo = 99, hi = -99;
                bool nb = false;
                for (int d = 0; d < 4; ++d)
                {
                    int ni = i + DIRS[d][0], nj = j + DIRS[d][1];
                    if (!open(ni, nj)) continue;
                    int t = tierAt(ni, nj);
                    lo = std::min(lo, t); hi = std::max(hi, t);
                    nb = true;
                }
                if (!nb) continue;
                int& t = tier[(size_t)j * gx + i];
                int nt = t;
                if (t > hi + 1) nt = hi + 1;
                if (t < lo - 1) nt = lo - 1;
                if (nt != t) { t = nt; dirty = true; }
            }
        }
        if (!dirty) break;
    }

    // ---------- 5. 统计上坡 / 下坡 / 平地 ----------
    hasRise = hasFall = hasLevel = false;
    for (int j = 0; j < gy; ++j)
    {
        for (int i = 0; i < gx; ++i)
        {
            if (!open(i, j)) continue;
            if (open(i + 1, j))
            {
                int d = tierAt(i + 1, j) - tierAt(i, j);
                if (d > 0) hasRise = true;
                if (d < 0) hasFall = true;
                if (d == 0) hasLevel = true;
            }
            if (open(i, j + 1))
            {
                int d = tierAt(i, j + 1) - tierAt(i, j);
                if (d > 0) hasRise = true;
                if (d < 0) hasFall = true;
                if (d == 0) hasLevel = true;
            }
        }
    }
    // 兜底：缺哪一种就人为造一段
    auto forcePair = [&](int delta)
    {
        for (int j = 1; j < gy - 1; ++j)
            for (int i = 1; i < gx - 1; ++i)
            {
                if (!open(i, j) || !open(i + 1, j)) continue;
                int base = 0;
                tier[(size_t)j * gx + i] = base;
                tier[(size_t)j * gx + i + 1] = std::min(2, base + delta);
                return;
            }
    };
    if (!hasRise) { forcePair(1); hasRise = true; }
    if (!hasFall) { forcePair(-1); hasFall = true; }
    if (!hasLevel) { hasLevel = true; }

    buildCorners();

    // ---------- 6. 布灯：每个房间中心一盏，长走廊每四格补一盏 ----------
    std::vector<glm::ivec2> lampCells;
    auto lampFar = [&](int i, int j)
    {
        for (const auto& c : lampCells)
            if (std::abs(c.x - i) + std::abs(c.y - j) < 3) return false;
        return true;
    };
    auto addLamp = [&](int i, int j)
    {
        if (!open(i, j) || !lampFar(i, j)) return;
        lampCells.push_back({ i, j });
        float cx = (i + 0.5f) * cell;
        float cz = (j + 0.5f) * cell;
        float cy = (cornerH[(size_t)j * (gx + 1) + i] + cornerH[(size_t)j * (gx + 1) + i + 1]
                  + cornerH[(size_t)(j + 1) * (gx + 1) + i] + cornerH[(size_t)(j + 1) * (gx + 1) + i + 1]) * 0.25f
                 + wallH - 0.20f;
        Lamp L;
        L.pos = glm::vec3(cx, cy, cz);
        L.tint = glm::vec3(1.0f, 0.94f, 0.79f);
        L.power = 2.35f + (float)(rng() % 80) * 0.004f;
        L.wobble = 0.05f + (float)(rng() % 60) * 0.0012f;
        L.phase = (float)(rng() % 628) * 0.01f;
        L.rate = 0.55f + (float)(rng() % 70) * 0.012f;
        lamps.push_back(L);
    };

    for (const Chamber& c : chambers)
    {
        glm::ivec2 m = c.mid();
        addLamp(m.x, m.y);
    }
    for (int j = 1; j < gy - 1; ++j)
        for (int i = 1; i < gx - 1; ++i)
            if (open(i, j) && (i % 4 == 2) && (j % 4 == 1))
                addLamp(i, j);
    for (int j = 1; j < gy - 1; ++j)
        for (int i = 1; i < gx - 1; ++i)
            if (open(i, j) && openSides(i, j) >= 3 && (rng() % 100) < 35)
                addLamp(i, j);

    // ---------- 7. 起点：第一间房中心 ----------
    spawn = chambers.empty() ? glm::ivec2(1, 1) : chambers[0].mid();
    if (!open(spawn.x, spawn.y)) spawn = glm::ivec2(1, 1);

    // ---------- 8. BFS 找最远的两处：出口牌与人形 ----------
    std::vector<int> dist((size_t)gx * gy, -1);
    std::queue<glm::ivec2> q;
    dist[(size_t)spawn.y * gx + spawn.x] = 0;
    q.push(spawn);
    while (!q.empty())
    {
        glm::ivec2 c = q.front(); q.pop();
        int cd = dist[(size_t)c.y * gx + c.x];
        for (int d = 0; d < 4; ++d)
        {
            int ni = c.x + DIRS[d][0], nj = c.y + DIRS[d][1];
            if (!open(ni, nj)) continue;
            size_t k = (size_t)nj * gx + ni;
            if (dist[k] >= 0) continue;
            dist[k] = cd + 1;
            q.push({ ni, nj });
        }
    }
    int best = -1;
    for (int k = 0; k < gx * gy; ++k)
        if (dist[k] > best) { best = dist[k]; exitCell = { k % gx, k / gx }; }

    int best2 = -1;
    figureCell = glm::ivec2(-1, -1);
    for (int k = 0; k < gx * gy; ++k)
    {
        if (dist[k] < 0) continue;
        int i = k % gx, j = k / gx;
        if (std::abs(i - exitCell.x) + std::abs(j - exitCell.y) < 3) continue;
        if (openSides(i, j) > 2) continue;   // 只挑死胡同深处，远处才看得到
        if (dist[k] > best2) { best2 = dist[k]; figureCell = { i, j }; }
    }

    // ---------- 9. 出口红光 ----------
    if (exitCell.x >= 0)
    {
        Lamp L;
        float cx = (exitCell.x + 0.5f) * cell;
        float cz = (exitCell.y + 0.5f) * cell;
        L.pos = glm::vec3(cx, ground(cx, cz) + 2.0f, cz);
        L.tint = glm::vec3(1.0f, 0.14f, 0.10f);
        L.power = 0.45f;
        L.wobble = 0.12f;
        L.phase = 2.1f;
        L.rate = 0.5f;
        lamps.push_back(L);
    }

    recountStats();
    buildMeshes();

    int tris = 0;
    for (int m = 0; m < SLOT_NUM; ++m) tris += (int)slotVerts[m].size() / 3;

    std::cout << "[World] seed=" << seed
              << " chambers=" << chambers.size()
              << " runs=" << straightRuns
              << " forks=" << forkCells
              << " rise=" << hasRise << " fall=" << hasFall << " flat=" << hasLevel
              << " lamps=" << lamps.size()
              << " exit=(" << exitCell.x << "," << exitCell.y << ")"
              << " figure=(" << figureCell.x << "," << figureCell.y << ")"
              << " tris=" << tris
              << std::endl;
}

void World::mapPixels(std::vector<unsigned char>& out) const
{
    out.assign((size_t)gx * gy * 4, 0);
    for (int j = 0; j < gy; ++j)
    {
        for (int i = 0; i < gx; ++i)
        {
            size_t o = ((size_t)j * gx + i) * 4;
            if (!open(i, j))
            {
                out[o + 0] = 14; out[o + 1] = 15; out[o + 2] = 17; out[o + 3] = 255;
                continue;
            }
            // 可通行格：亮度随层级变化，走上去能从小地图看出高矮
            float b = 0.58f + tierAt(i, j) * 0.10f;
            b = std::min(0.92f, std::max(0.30f, b));
            unsigned char c = (unsigned char)(b * 205.0f);
            out[o + 0] = c;
            out[o + 1] = (unsigned char)(c * 0.94f);
            out[o + 2] = (unsigned char)(c * 0.78f);
            out[o + 3] = 255;
        }
    }
    for (const Lamp& L : lamps)
    {
        int i = (int)(L.pos.x / cell), j = (int)(L.pos.z / cell);
        if (i < 0 || j < 0 || i >= gx || j >= gy) continue;
        size_t o = ((size_t)j * gx + i) * 4;
        if (L.tint.r > 0.7f && L.tint.g > 0.6f)
        {
            out[o + 0] = 255; out[o + 1] = 240; out[o + 2] = 170;
        }
    }
    if (exitCell.x >= 0)
    {
        size_t o = ((size_t)exitCell.y * gx + exitCell.x) * 4;
        out[o + 0] = 225; out[o + 1] = 45; out[o + 2] = 40;
    }
    size_t so = ((size_t)spawn.y * gx + spawn.x) * 4;
    out[so + 0] = 90; out[so + 1] = 225; out[so + 2] = 110;
}
