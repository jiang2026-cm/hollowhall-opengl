# -*- coding: utf-8 -*-
import os
from docx import Document
from docx.shared import Pt, Cm
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml.ns import qn

ROOT = r"D:\OpenGL\HollowHall"
SNAPS = os.path.join(ROOT, "snaps")

doc = Document()
base = doc.styles["Normal"]
base.font.name = "宋体"
base.font.size = Pt(10.5)
base.element.rPr.rFonts.set(qn("w:eastAsia"), "宋体")


def p(text, bold=False, size=10.5, align=None, after=6, indent=True):
    par = doc.add_paragraph()
    run = par.add_run(text)
    run.bold = bold
    run.font.size = Pt(size)
    run.font.name = "宋体"
    run._element.rPr.rFonts.set(qn("w:eastAsia"), "宋体")
    par.paragraph_format.space_after = Pt(after)
    par.paragraph_format.line_spacing = 1.4
    if indent:
        par.paragraph_format.first_line_indent = Pt(21)
    if align:
        par.alignment = align
    return par


def h(text, level=1):
    par = doc.add_heading(text, level=level)
    for r in par.runs:
        r.font.name = "黑体"
        r._element.rPr.rFonts.set(qn("w:eastAsia"), "黑体")
        r.font.size = Pt(13 if level == 1 else 11.5)
    par.paragraph_format.space_before = Pt(8)
    par.paragraph_format.space_after = Pt(5)


# ---------------- 封面信息 ----------------
p("计算机图形图像处理  上机作业", bold=True, size=11, align=WD_ALIGN_PARAGRAPH.CENTER, after=16, indent=False)
p("HollowHall", bold=True, size=22, align=WD_ALIGN_PARAGRAPH.CENTER, after=4, indent=False)
p("一个可以自己走进去的后室场景", size=11.5, align=WD_ALIGN_PARAGRAPH.CENTER, after=22, indent=False)
p("姓名：____________      学号：____________      班级：____________",
  size=10.5, align=WD_ALIGN_PARAGRAPH.CENTER, after=4, indent=False)
p("2026 年 11 月", size=10.5, align=WD_ALIGN_PARAGRAPH.CENTER, after=10, indent=False)

# ---------------- 一 ----------------
h("一、作品说明")
p("程序用 C++ 写成一个独立的桌面小程序：基于 OpenGL 3.3，窗口与键鼠由 GLFW 提供，GLAD 负责取函数地址，"
  "矩阵计算用 GLM。整个过程不接任何游戏引擎，也没有用 assimp 一类的模型读取库，"
  "运行时硬盘上除源码与着色器外没有任何图片、模型或音频。", indent=True)
p("每次启动都会现场生成一张约 81 米见方的室内空间（27×27 格，单格 3 米），由一连串小房间、"
  "单格宽的连接走廊和几条贯穿全图的长直通道组成，地面有高有低，走起来能明显感觉到上下。"
  "玩家以第一人称在其中走动，屏幕上会实时显示帧率、坐标和右上角的俯视图。", indent=True)
p("操作：W/A/S/D（或方向键）移动，鼠标换视角，Shift 加速，F2 存一张图，Esc 退出。"
  "编译：用 VS2022 打开 HollowHall.sln，x64 生成即可，产物在 bin 目录；"
  "要一次性出图，运行 HollowHall.exe --shots --seed 20261130 --out snaps。", indent=True)

# ---------------- 二 ----------------
h("二、空间是怎么排出来的")
p("布局没有用迷宫算法。做法是先在一块空白网格里反复尝试放 3~6 格见方的房间，房间之间留一格空隙；"
  "房间放好之后，把相邻两间的中心用 L 形单格走廊连起来，再隔一间补一条环路，"
  "最后横向纵向各挖几条 8~12 格的长通道，让整张图既有宽房间也有窄走廊，并且任何位置都能走通。"
  "这一局放进了 13 间房，统计到的长直通道 41 段、三面以上开口的岔口格 287 个。", indent=True)
p("高度方面没有逐格随机，而是先铺一层正弦叠加出来的平滑场，再取整成 -2~2 的层级，"
  "然后反复把相邻格子的落差不许超过一层。地面顶点高度取四周可通行格的平均值，"
  "因此坡是连续的斜面而不是台阶，天花板始终比地面高 2.9 米。", indent=True)
p("灯光按房间和走廊分布：每间房中心一盏，长走廊每隔几格补一盏，遇到岔口再加一盏，共 50 盏；"
  "灯的位置与天花板上的灯板是同一个坐标，亮度和衰减都按这个位置算。", indent=True)

# ---------------- 三 ----------------
h("三、对照作业要求")
rows = [
    ("技术限制", "只依赖 OpenGL / GLFW / GLAD / GLM；没有引擎，没有 assimp，没有外部场景或资源加载器。"),
    ("着色器", "scene.vert、scene.frag、overlay.vert、overlay.frag 四个文件放在 shaders 目录，启动时读文件再编译，源码内不写 GLSL 字符串。"),
    ("几何", "墙、地、天花、灯板、出口牌、人形全部在 CPU 端按格子坐标算出顶点，再按材质分成六个槽一次性上传；文件里没有任何模型。"),
    ("贴图", "Surface.cpp 用整数哈希和插值噪声逐像素生成墙纸（横向压纹 + 污渍 + 接缝）、地毯（绒毛 + 湿痕）、矿棉板（板缝 + 水渍）、灯板（栅条 + 边框）和红底白字的出口牌。"),
    ("随机与连通", "布局随种子变化；所有房间由同一串 L 形走廊连通，又补了环路，任意两个可走位置都能到达。"),
    ("三种地形", "层级场天然包含上坡、下坡与平地，生成后会检查一遍，缺哪种就人为补一对相邻格，截图 s5、s6 分别对应上下坡。"),
    ("行走与碰撞", "视线高度固定为脚下地面 + 1.68 米，地面与天花共用同一高度场，因此不会掉出去、不会顶穿天花；水平移动前用半径 0.30 米的圆去试位置，贴墙时按 X、Z 两轴分别放行，实现沿墙滑动。"),
    ("光照", "50 盏点光源，每帧把离眼睛最近的 12 盏传给着色器，强度按 1/(1+0.30d+0.07d²) 衰减，地面额外加一点 Blinn-Phong 高光，墙几乎不反光。"),
    ("雾", "线性雾，3 米开始、27 米全遮，雾色取偏黄的墙纸色，远处自然融进背景，地图边界看不见。"),
    ("状态显示", "标题栏每 0.5 秒刷新，格式为“HollowHall | FPS 60 | XYZ 28.50 1.68 49.50”，实测可正常更新。"),
    ("小地图", "右上角 180 像素俯视图，每 0.2 秒重画，格子的亮度表示高低层级，黄点是灯，红点是出口，绿点是起点，红三角是玩家朝向。"),
    ("尺度", "没有全屏强闪、没有血、没有断肢；异常只有一块红灯和一个静止的人形。"),
]
for k, v in rows:
    par = doc.add_paragraph(style="List Bullet")
    r1 = par.add_run(k + "：")
    r1.bold = True
    r2 = par.add_run(v)
    for r in (r1, r2):
        r.font.size = Pt(10.5)
        r.font.name = "宋体"
        r._element.rPr.rFonts.set(qn("w:eastAsia"), "宋体")
    par.paragraph_format.line_spacing = 1.35
    par.paragraph_format.space_after = Pt(3)

# ---------------- 四 ----------------
h("四、氛围设计说明")
moods = [
    ("灯在呼吸",
     "每盏灯都有自己的相位，亮度在满值与九成之间来回，偶尔短促地暗一下。想让玩家先意识到“光本身不稳”，"
     "而不是“有东西在动”——不安来自环境，不来自怪物。"),
    ("墙面重复到分不清",
     "墙纸是同一套横向压纹加上位置随机的污渍，接缝按固定间距排布。走过两个拐角后，四面的墙看起来几乎一样，"
     "只能靠右上角的小地图判断自己在哪。"),
    ("雾把走廊剪断",
     "雾从 3 米处开始变浓，27 米处完全遮住，颜色和墙纸一致。这样既省掉远处的细节，也让每个拐角后面都是未知。"),
    ("一盏红灯",
     "出口牌是自发光，亮度按正弦缓慢起伏。它是整片米黄里唯一的高饱和色，给人“也许能出去”的暗示；"
     "但它常常挂在死胡同的墙上，希望与走不通同时出现。"),
    ("走廊尽头站着的东西",
     "地图最深的一条死胡同里放了一个纯黑的人形，没有五官、没有衣褶、不移动，走近时因为雾和黑暗几乎看不见，"
     "退远才显出一个轮廓。用“静止”代替“追逐”，强度留在不安这一档。"),
    ("屏幕四角压暗",
     "环境光只给到 0.15，真正亮的永远是灯下那一片；覆盖层再把四角压暗一层。视线自然被灯牵着走，"
     "灯与灯之间的暗段必须自己迈进去。"),
    ("脚下的高低",
     "相邻区域差 0.65 米，上坡时地面抬起来、视野被压窄，下坡时视野忽然拉开、远处走廊层层叠叠。"
     "不用任何特效，光靠几何就能让人有点失衡。"),
]
for name, body in moods:
    p(name, bold=True, after=2, indent=False)
    p(body, after=8)

# ---------------- 五 ----------------
h("五、场景截图")
p("以下十张由程序在同一张随机地图（种子 20261130）中自动取景，文件名与内容一一对应，覆盖灯下、暗段、长廊、"
  "路口、上下坡、高层、出口牌与人形，未做任何后期处理。", indent=True)

shots = [
    ("s1_lamp.png", "图 1  灯板特写：磨砂灯板的栅条、边框与光晕都出自程序贴图，光晕由最近的灯直接算出。"),
    ("s2_long_hall.png", "图 2  长廊：两侧墙面从亮到暗连续过渡，尽头被雾吃掉，看不到墙也看不到终点。"),
    ("s3_dark_leg.png", "图 3  暗段：两盏灯之间的位置，只剩墙纸的暖色和环境光，是地图里最容易走错的一段。"),
    ("s4_crossing.png", "图 4  路口：几面墙在此交汇，四面的墙纸几乎一样，只能靠小地图判断方向。"),
    ("s5_step_up.png", "图 5  上坡：地面整体抬起，天花压低，前方视野被挤成一条窄缝。"),
    ("s6_step_down.png", "图 6  下坡：地面落下之后视野打开，远处通道一层层叠在一起。"),
    ("s7_upper_tier.png", "图 7  高层区域：层级最高的那片空间，天花离头顶最近，压迫感最强。"),
    ("s8_exit_plate.png", "图 8  出口牌：死胡同墙上的红色自发光牌子，红光映在天花上，是画面里唯一的高饱和色。"),
    ("s9_figure.png", "图 9  人形：死胡同尽头站着的黑色人形，纯黑无细节，全程不动。"),
    ("s10_spawn_view.png", "图 10 起点视角：进入场景时看到的第一眼，走廊向右延伸，灯在头顶。"),
]
for fname, cap in shots:
    full = os.path.join(SNAPS, fname)
    if not os.path.exists(full):
        continue
    doc.add_picture(full, width=Cm(15))
    doc.paragraphs[-1].alignment = WD_ALIGN_PARAGRAPH.CENTER
    doc.paragraphs[-1].paragraph_format.space_after = Pt(2)
    p(cap, size=9.5, align=WD_ALIGN_PARAGRAPH.CENTER, after=10, indent=False)

# ---------------- 六 ----------------
h("六、文件结构")
files = [
    "HollowHall.sln、HollowHall.vcxproj —— 解决方案与工程文件（x64，Debug 链接 glfw3.lib，Release 链接 glfw3_release.lib）",
    "src\\main.cpp —— 窗口、渲染循环、第一人称相机、碰撞、标题栏与截图模式",
    "src\\World.h、World.cpp —— 房间与走廊的排布、层级高度场、灯具与人形、顶点生成",
    "src\\Gfx.h、Gfx.cpp —— 顶点上传、灯光 uniform、雾、小地图与覆盖层绘制",
    "src\\Surface.h、Surface.cpp —— 五种表面贴图的像素级生成",
    "src\\glad.c —— GLAD 实现",
    "include\\Shader.h、include\\Camera.h —— 课程提供的头文件，保持原样",
    "shaders\\scene.vert、scene.frag、overlay.vert、overlay.frag —— 独立着色器文件，运行期读盘",
    "snaps\\ —— 本文档用到的十张截图（png 版）",
]
for f in files:
    par = doc.add_paragraph(style="List Bullet")
    r = par.add_run(f)
    r.font.size = Pt(10)
    r.font.name = "宋体"
    r._element.rPr.rFonts.set(qn("w:eastAsia"), "宋体")
    par.paragraph_format.space_after = Pt(2)

# ---------------- 七 ----------------
h("七、提交")
p("代码仓库（公开）：https://github.com/jiang2026-cm/hollowhall-opengl", after=6, indent=False)
p("仓库内包含源码、工程文件、着色器、本文档与截图；编译产物、bmp 中间文件通过 .gitignore 排除。"
  "拿到仓库后打开解决方案、选 x64 生成即可运行，GLFW/GLAD/GLM 的头文件与库路径已经写在工程属性里。", indent=True)

out = os.path.join(ROOT, "docs", "HollowHall-项目说明文档.docx")
os.makedirs(os.path.dirname(out), exist_ok=True)
doc.save(out)
print("SAVED", out, os.path.getsize(out))
