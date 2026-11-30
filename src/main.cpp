#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include "Camera.h"
#include "Gfx.h"
#include "World.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

static Camera* g_camera = nullptr;
static bool g_shotMode = false;
static float g_prevX = 640.0f, g_prevY = 360.0f;
static bool g_mouseReady = false;

static std::string shaderPath()
{
    std::vector<std::string> tries = {
        "shaders", "../shaders", "../../shaders", "D:/OpenGL/HollowHall/shaders"
    };
    for (const auto& t : tries)
    {
        std::ifstream probe(t + "/scene.vert");
        if (probe.good()) return t;
    }
    return "shaders";
}

static bool writeBMP(const std::string& file, int w, int h, const std::vector<unsigned char>& rgba)
{
    int rowBytes = (w * 3 + 3) & ~3;
    int imgBytes = rowBytes * h;
    int total = 54 + imgBytes;

    unsigned char head[54] = { 0 };
    head[0] = 'B'; head[1] = 'M';
    head[2] = (unsigned char)(total & 0xff);
    head[3] = (unsigned char)((total >> 8) & 0xff);
    head[4] = (unsigned char)((total >> 16) & 0xff);
    head[5] = (unsigned char)((total >> 24) & 0xff);
    head[10] = 54;
    head[14] = 40;
    int32_t ww = w, hh = h;
    std::memcpy(head + 18, &ww, 4);
    std::memcpy(head + 22, &hh, 4);
    head[26] = 1;
    head[28] = 24;
    std::memcpy(head + 34, &imgBytes, 4);

    std::ofstream os(file, std::ios::binary);
    if (!os) return false;
    os.write((const char*)head, 54);

    std::vector<unsigned char> line(rowBytes, 0);
    for (int y = 0; y < h; ++y)
    {
        const unsigned char* src = rgba.data() + (size_t)y * w * 4;
        for (int x = 0; x < w; ++x)
        {
            line[x * 3 + 0] = src[x * 4 + 2];
            line[x * 3 + 1] = src[x * 4 + 1];
            line[x * 3 + 2] = src[x * 4 + 0];
        }
        os.write((const char*)line.data(), rowBytes);
    }
    return true;
}

static void onMouse(GLFWwindow*, double x, double y)
{
    if (!g_camera || g_shotMode) return;
    if (!g_mouseReady)
    {
        g_prevX = (float)x; g_prevY = (float)y;
        g_mouseReady = true;
    }
    g_camera->ProcessMouseMovement((float)x - g_prevX, g_prevY - (float)y);
    g_prevX = (float)x;
    g_prevY = (float)y;
}

static void onScroll(GLFWwindow*, double, double dy)
{
    if (g_camera && !g_shotMode) g_camera->ProcessMouseScroll((float)dy);
}

static void renderFrame(Gfx& gfx, const World& world, const glm::vec3& eye,
                        float yaw, float pitch, float t, int w, int h)
{
    Camera cam(eye, glm::vec3(0, 1, 0), yaw, pitch);
    glm::mat4 view = cam.GetViewMatrix();
    glm::mat4 proj = glm::perspective(glm::radians(62.0f), (float)w / (float)h, 0.05f, 240.0f);

    float alpha = 0.0f;
    if (world.figureCell.x >= 0)
    {
        glm::vec2 fc = world.mid(world.figureCell.x, world.figureCell.y);
        float d = glm::length(glm::vec2(eye.x, eye.z) - fc);
        alpha = std::min(1.0f, std::max(0.0f, (d - 5.0f) / 4.0f)) * 0.9f;
    }

    glViewport(0, 0, w, h);
    glClearColor(0.10f, 0.092f, 0.070f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    gfx.drawScene(world, view, proj, eye, t, alpha);
    gfx.drawOverlay(w, h, world, eye, yaw);
}

// 某个方向能看多远
static int sightDepth(const World& w, int i, int j, int di, int dj)
{
    int d = 0;
    while (w.open(i + di * (d + 1), j + dj * (d + 1)) && d < 14) ++d;
    return d;
}

static float yawToLongest(const World& w, int i, int j, int* outDi = nullptr, int* outDj = nullptr)
{
    const int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    int best = -1, bi = 1, bj = 0;
    for (int d = 0; d < 4; ++d)
    {
        int len = sightDepth(w, i, j, dirs[d][0], dirs[d][1]);
        if (len > best) { best = len; bi = dirs[d][0]; bj = dirs[d][1]; }
    }
    if (outDi) *outDi = bi;
    if (outDj) *outDj = bj;
    return glm::degrees(std::atan2((float)bj, (float)bi));
}

struct Snap
{
    std::string name;
    glm::vec3 eye;
    float yaw, pitch;
};

static std::vector<Snap> planSnaps(const World& world)
{
    std::vector<Snap> out;

    auto push = [&](const std::string& name, int i, int j, float yaw, float pitch, float minGap) -> bool
    {
        glm::vec2 c = world.mid(i, j);
        glm::vec3 p(c.x, world.ground(c.x, c.y) + 1.68f, c.y);
        for (const auto& s : out)
            if (glm::length(s.eye - p) < minGap) return false;
        out.push_back({ name, p, yaw, pitch });
        return true;
    };

    struct Cand { int i, j; float score, yaw, pitch; int di, dj; };
    std::vector<Cand> lit, dark, longHall, crossroads, upStep, downStep, high;

    int si = world.spawn.x, sj = world.spawn.y;

    for (int j = 1; j < world.gy - 1; ++j)
    {
        for (int i = 1; i < world.gx - 1; ++i)
        {
            if (!world.open(i, j)) continue;
            int di = 0, dj = 0;
            float yaw = yawToLongest(world, i, j, &di, &dj);
            float depth = (float)sightDepth(world, i, j, di, dj);
            int away = std::abs(i - si) + std::abs(j - sj);

            bool lampNear = false;
            for (const Lamp& L : world.lamps)
                if (glm::length(glm::vec2(L.pos.x, L.pos.z) - world.mid(i, j)) < 2.6f) { lampNear = true; break; }

            if (lampNear) lit.push_back({ i, j, (float)away * 0.5f, yaw, 16.0f, di, dj });
            else dark.push_back({ i, j, (float)away, yaw, 2.0f, di, dj });

            longHall.push_back({ i, j, depth * 12.0f + (float)away * 0.4f, yaw, -2.0f, di, dj });

            if (world.openSides(i, j) >= 3)
                crossroads.push_back({ i, j, (float)world.openSides(i, j) * 12.0f - (float)away * 0.3f, yaw, -2.0f, di, dj });

            high.push_back({ i, j, (float)world.tierAt(i, j) * 18.0f + (float)away * 0.4f, yaw, -4.0f, di, dj });

            for (int d = 0; d < 4; ++d)
            {
                int ni = i + (d == 0 ? 1 : d == 1 ? -1 : 0);
                int nj = j + (d == 2 ? 1 : d == 3 ? -1 : 0);
                if (!world.open(ni, nj)) continue;
                int diff = world.tierAt(ni, nj) - world.tierAt(i, j);
                float yawD = glm::degrees(std::atan2((float)(nj - j), (float)(ni - i)));
                float bonus = world.open(i - (ni - i), j - (nj - j)) ? 35.0f : 0.0f;
                if (glm::length(glm::vec2((float)(i - world.exitCell.x), (float)(j - world.exitCell.y))) < 6.0f) continue;
                if (world.figureCell.x >= 0 &&
                    glm::length(glm::vec2((float)(i - world.figureCell.x), (float)(j - world.figureCell.y))) < 8.0f) continue;
                if (diff > 0) upStep.push_back({ i, j, (float)away + bonus, yawD, 2.0f, ni - i, nj - j });
                if (diff < 0) downStep.push_back({ i, j, (float)away + bonus, yawD, -2.0f, ni - i, nj - j });
            }
        }
    }

    auto best = [&](std::vector<Cand>& list, const std::string& name)
    {
        std::sort(list.begin(), list.end(), [](const Cand& a, const Cand& b) { return a.score > b.score; });
        for (float gap : { 12.0f, 6.0f, 1.0f })
        {
            for (const Cand& c : list)
            {
                // 退到身后 2 格再拍，画面里才看得到纵深
                for (int back = 2; back >= 0; --back)
                {
                    int i = c.i, j = c.j;
                    bool ok = true;
                    for (int t = 0; t < back; ++t)
                    {
                        if (!world.open(i - c.di, j - c.dj)) { ok = false; break; }
                        i -= c.di; j -= c.dj;
                    }
                    if (ok && push(name, i, j, c.yaw, c.pitch, gap)) return;
                }
            }
        }
    };

    best(lit, "s1_lamp.bmp");
    best(longHall, "s2_long_hall.bmp");
    best(dark, "s3_dark_leg.bmp");
    best(crossroads, "s4_crossing.bmp");
    best(upStep, "s5_step_up.bmp");
    best(downStep, "s6_step_down.bmp");
    best(high, "s7_upper_tier.bmp");

    // 出口牌：站到死胡同外面一两格
    if (world.exitCell.x >= 0)
    {
        int ei = world.exitCell.x, ej = world.exitCell.y;
        int di = 0, dj = 0;
        const int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        for (int d = 0; d < 4; ++d)
            if (world.open(ei + dirs[d][0], ej + dirs[d][1])) { di = dirs[d][0]; dj = dirs[d][1]; break; }
        int i = ei, j = ej, steps = 0;
        while (steps < 2 && world.open(i + di, j + dj)) { i += di; j += dj; ++steps; }
        push("s8_exit_plate.bmp", i, j, glm::degrees(std::atan2((float)-dj, (float)-di)), 1.0f, 6.0f);
    }

    // 人形：从它正面最长的那条走廊退几格，镜头直接对准它
    if (world.figureCell.x >= 0)
    {
        int fi = world.figureCell.x, fj = world.figureCell.y;
        int bi = 0, bj = 0, best = -1;
        for (int d = 0; d < 4; ++d)
        {
            int di = (d == 0 ? 1 : d == 1 ? -1 : 0);
            int dj = (d == 2 ? 1 : d == 3 ? -1 : 0);
            int depth = sightDepth(world, fi, fj, di, dj);
            if (depth > best) { best = depth; bi = di; bj = dj; }
        }
        int i = fi, j = fj, steps = 0;
        while (steps < 3 && world.open(i + world.figureFace.x, j + world.figureFace.z))
        {
            i += (int)world.figureFace.x;
            j += (int)world.figureFace.z;
            ++steps;
        }
        glm::vec2 c = world.mid(i, j);
        float yawFig = glm::degrees(std::atan2(world.figurePos.z - c.y, world.figurePos.x - c.x));
        push("s9_figure.bmp", i, j, yawFig, 0.0f, 0.0f);
    }

    push("s10_spawn_view.bmp", world.spawn.x, world.spawn.y,
         yawToLongest(world, world.spawn.x, world.spawn.y), 0.0f, 0.0f);

    return out;
}

int main(int argc, char** argv)
{
    int W = 1280, H = 720;
    unsigned seed = (unsigned)std::time(nullptr);
    std::string outDir;
    bool shots = false;

    for (int i = 1; i < argc; ++i)
    {
        std::string a = argv[i];
        if (a == "--shots") shots = true;
        else if (a == "--seed" && i + 1 < argc) seed = (unsigned)std::atoi(argv[++i]);
        else if (a == "--out" && i + 1 < argc) outDir = argv[++i];
    }
    if (outDir.empty()) outDir = "snaps";

    if (!glfwInit()) { std::cout << "GLFW 启动失败" << std::endl; return -1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* win = glfwCreateWindow(W, H, "HollowHall", nullptr, nullptr);
    if (!win) { std::cout << "窗口创建失败" << std::endl; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cout << "GLAD 加载失败" << std::endl;
        return -1;
    }

    g_shotMode = shots;
    glfwSetCursorPosCallback(win, onMouse);
    glfwSetScrollCallback(win, onScroll);
    if (!shots) glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    World world;
    world.build(seed);

    Gfx gfx;
    if (!gfx.init(shaderPath())) { std::cout << "渲染器初始化失败" << std::endl; return -1; }
    gfx.upload(world);
    gfx.refreshMap(world);

    glm::vec2 sc = world.mid(world.spawn.x, world.spawn.y);
    float yaw = yawToLongest(world, world.spawn.x, world.spawn.y);
    glm::vec3 eye(sc.x, world.ground(sc.x, sc.y) + 1.68f, sc.y);

    Camera cam(eye, glm::vec3(0, 1, 0), yaw, 0.0f);
    cam.MovementSpeed = 3.0f;
    cam.MouseSensitivity = 0.09f;
    g_camera = &cam;

    if (shots)
    {
        std::vector<Snap> list = planSnaps(world);
        std::cout << "[Snaps] " << list.size() << " 张 -> " << outDir << std::endl;
        std::vector<unsigned char> buf((size_t)W * H * 4);
        for (const Snap& s : list)
        {
            renderFrame(gfx, world, s.eye, s.yaw, s.pitch, 2.5f, W, H);
            glFinish();
            glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, buf.data());
            std::string path = outDir + "\\" + s.name;
            if (writeBMP(path, W, H, buf)) std::cout << "  " << path << std::endl;
            glfwSwapBuffers(win);
        }
        glfwDestroyWindow(win);
        glfwTerminate();
        return 0;
    }

    std::cout << "WASD 移动 / 鼠标转向 / Shift 加速 / F2 存图 / Esc 退出" << std::endl;

    double prev = glfwGetTime();
    float fpsSum = 0.0f, mapTimer = 0.0f, curY = eye.y, bobPhase = 0.0f;
    int frames = 0;

    while (!glfwWindowShouldClose(win))
    {
        double now = glfwGetTime();
        float dt = (float)(now - prev);
        prev = now;
        dt = std::min(std::max(dt, 0.0001f), 0.06f);

        if (glfwGetKey(win, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(win, true);

        float yr = glm::radians(cam.Yaw);
        glm::vec3 fwd(std::cos(yr), 0, std::sin(yr));
        glm::vec3 side(-std::sin(yr), 0, std::cos(yr));
        glm::vec3 move(0.0f);

        if (glfwGetKey(win, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(win, GLFW_KEY_UP) == GLFW_PRESS) move += fwd;
        if (glfwGetKey(win, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(win, GLFW_KEY_DOWN) == GLFW_PRESS) move -= fwd;
        if (glfwGetKey(win, GLFW_KEY_D) == GLFW_PRESS || glfwGetKey(win, GLFW_KEY_RIGHT) == GLFW_PRESS) move += side;
        if (glfwGetKey(win, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(win, GLFW_KEY_LEFT) == GLFW_PRESS) move -= side;

        float speed = cam.MovementSpeed;
        if (glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) speed *= 1.65f;

        bool walking = glm::length(move) > 0.0001f;
        if (walking)
        {
            move = glm::normalize(move) * speed * dt;
            glm::vec3 p = cam.Position;
            const float R = 0.30f;
            if (world.canOccupy(p.x + move.x, p.z + move.z, R))
                cam.Position = glm::vec3(p.x + move.x, p.y, p.z + move.z);
            else if (world.canOccupy(p.x + move.x, p.z, R))
                cam.Position = glm::vec3(p.x + move.x, p.y, p.z);
            else if (world.canOccupy(p.x, p.z + move.z, R))
                cam.Position = glm::vec3(p.x, p.y, p.z + move.z);
        }

        // 走路时轻微上下浮动，停住就慢慢回正
        bobPhase = walking ? bobPhase + dt * speed * 2.2f : 0.0f;
        float bob = walking ? std::sin(bobPhase) * 0.022f : 0.0f;

        float targetY = world.ground(cam.Position.x, cam.Position.z) + 1.68f;
        curY += (targetY - curY) * std::min(1.0f, dt * 13.0f);
        cam.Position.y = curY + bob;

        renderFrame(gfx, world, cam.Position, cam.Yaw, cam.Pitch, (float)now, W, H);
        glfwSwapBuffers(win);

        if (glfwGetKey(win, GLFW_KEY_F2) == GLFW_PRESS)
        {
            static double lastSnap = 0.0;
            if (now - lastSnap > 0.6)
            {
                lastSnap = now;
                std::vector<unsigned char> px((size_t)W * H * 4);
                glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
                char file[128];
                std::snprintf(file, sizeof(file), "snap_%03d.bmp", (int)(now * 8.0) % 1000);
                if (writeBMP(file, W, H, px)) std::cout << "已保存 " << file << std::endl;
            }
        }

        mapTimer += dt;
        if (mapTimer > 0.2f) { mapTimer = 0.0f; gfx.refreshMap(world); }

        frames++;
        fpsSum += dt;
        if (fpsSum >= 0.5f)
        {
            char buf[160];
            std::snprintf(buf, sizeof(buf), "HollowHall | FPS %.0f | XYZ %.2f %.2f %.2f",
                          (float)frames / fpsSum, cam.Position.x, cam.Position.y, cam.Position.z);
            glfwSetWindowTitle(win, buf);
            frames = 0;
            fpsSum = 0.0f;
        }

        glfwPollEvents();
    }

    glfwDestroyWindow(win);
    glfwTerminate();
    return 0;
}
