# HollowHall（可自行行走的后室场景）

C++ + OpenGL 3.3 + GLFW + GLAD + GLM，无引擎、无 assimp、无任何图片/模型素材。

## 特点
- 房间 + 单格走廊 + 长直通道的布局，每次启动随机生成 27×27 格（约 81m×81m）
- 正弦层级高度场，缓坡上下，天花固定高于地面 2.9m
- 全部几何由代码生成；墙纸/地毯/矿棉板/灯板/出口牌纹理运行时逐像素算法生成
- 50 盏与灯板同位置的点光源，每帧取最近 12 盏，按距离衰减 + 地面 Blinn-Phong 高光
- 线性雾（3m~27m）
- 第一人称 WASD/方向键 + 鼠标视角，半径 0.30m 圆形碰撞、分轴滑动，视线高度锁地面
- 标题栏实时 FPS 与坐标，右上角 180px 俯视小地图（0.2s 重绘）
- 低恐元素：灯的低频明暗起伏、走廊深处静止的黑色人形、红色出口牌呼吸、屏幕四角压暗

## 编译
VS2022 打开 `HollowHall.sln`，x64 生成（Debug / Release 均可）。依赖位于 `D:\OpenGL\include`、`D:\OpenGL\libs`。

## 运行
```
cd D:\OpenGL\HollowHall
bin\Debug\HollowHall.exe
```
W/A/S/D 移动，鼠标转向，Shift 加速，F2 存图，Esc 退出。

批量截图：
```
bin\Debug\HollowHall.exe --shots --seed 20261130 --out snaps
```

## 结构
```
src/       main.cpp World.cpp Gfx.cpp Surface.cpp glad.c
include/   Shader.h Camera.h
shaders/   scene.vert scene.frag overlay.vert overlay.frag
docs/      HollowHall-项目说明文档.docx
snaps/     场景截图
```
