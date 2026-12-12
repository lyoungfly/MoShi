# 墨时 · 诗画七景

**一款随本地时间变换光色的 Windows 动态壁纸。** 黄河上有落日，雪线下有驿骑，入夜后荞麦花映着月光。选一首诗留在桌面，画面会从清晨慢慢过渡到深夜。

[下载 Windows x64 便携版](https://github.com/lyoungfly/MoShi/releases/latest)　·　[七景四时总览](七景四时总览.png)　·　[使用说明](使用说明.md)

![墨时控制面板。傍晚的《使至塞上》，下方是七幅画的入口，右侧可切换四个时段。](控制面板.png)

## 开始使用

1. 在 [Releases](https://github.com/lyoungfly/MoShi/releases) 下载 `MoShi-1.3.0-Windows-x64.zip`，解压后双击 `MoShi.exe`。首次打开会预览《天净沙·秋思》。
2. 点底部的画作选择风景。保留 **随本地时间切换**，或从右侧固定一个时段。
3. 点 **应用到桌面**，再点 **收至托盘**。单击托盘图标可重新打开面板，右击可退出并恢复原壁纸。

如果旧版《秋思》正在播放，请先停止旧版的桌面播放。两版可以同时预览。

## 七幅画

| 作者 | 篇目 | 画中可见 |
| --- | --- | --- |
| 马致远 | 天净沙·秋思 | 古道、归鸦、落叶和桥下的水波 |
| 王维 | [使至塞上](https://zh.wikisource.org/zh-hans/%E4%BD%BF%E8%87%B3%E5%A1%9E%E4%B8%8A) | 沙丘上方的孤烟、雁阵和河光 |
| 王维 | [陇西行](https://zh.wikisource.org/zh-hans/%E9%9A%B4%E8%A5%BF%E8%A1%8C_%28%E7%8E%8B%E7%B6%AD%29) | 远近飞雪、云雾和风卷雪尘 |
| 王维 | [出塞作](https://zh.wikisource.org/zh-hans/%E5%87%BA%E5%A1%9E_%28%E7%8E%8B%E7%B6%AD%29) | 高空盘旋的飞鸟、荒原烟尘和白草 |
| 白居易 | [池上二绝·其二](https://zh.wikisource.org/zh-hant/%E6%B1%A0%E4%B8%8A%E4%BA%8C%E7%B5%95) | 浮萍间的水光、桨边涟漪、蜻蜓和夜萤 |
| 白居易 | [观刈麦](https://zh.wikisource.org/zh-hans/%E8%A7%80%E5%88%88%E9%BA%A5) | 风吹麦芒与田间明暗、浮尘 |
| 白居易 | [村夜](https://zh.wikisource.org/zh-hans/%E6%9D%91%E5%A4%9C) | 荞花受月、窗灯与飞蛾 |

题名和诗句只在面板中出现。桌面保留完整画面。人物、马匹和船只保留原画姿态，光影、水面、云雾和粒子等由引擎实时绘制。

## 一日四时

清晨从 05:00 开始，正午从 11:00 开始，傍晚从 16:30 开始，深夜从 20:00 开始。每次用半小时过渡，按电脑的本地时间运行，不读取定位。可以锁定偏爱的时段，也可以随时恢复自动模式。

| 按键 | 操作 |
| --- | --- |
| ↑ / ↓ | 切换画作 |
| ← / → | 切换时段 |
| 1、2、3、4 | 清晨、正午、傍晚、深夜 |
| 0 或 A | 跟随本地时间 |
| 空格 | 暂停或继续 |
| F11 / Esc | 进入或离开全屏预览 |

程序无声，可离线使用。画作和着色器均已内嵌。默认硬件渲染为 30 FPS，也可选择 15、24 或 60 FPS。默认在其他应用全屏时暂停。屏幕比例与 16∶9 不同时会裁切部分边缘。

## 从源码构建

需要 Windows x64、带有 `g++` 和 `windres` 的 64 位 MinGW-w64 环境。关闭同目录正在运行的程序，在仓库根目录打开 PowerShell。

```powershell
.\Build.cmd
.\MoShi.exe
```

运行时使用 C++17、Win32、GDI+ 和 Direct3D 11。硬件渲染不可用时回退到 WARP。超分辨率重建在制作阶段完成，本地编译无需模型、网络或 Python。

| 目录或文件 | 用途 |
| --- | --- |
| `src/poems.hpp` | 题名、作者、节选、画作编号和推荐时段 |
| `src/scene.hpp`、`src/motions.hpp` | 时间权重和动态物件 |
| `src/renderer.hpp`、`src/regions.hpp`、`src/*.hlsl` | 纹理、效果区域、光照和实时绘制 |
| `src/app.hpp`、`src/panel.hpp`、`src/desktop.hpp` | 窗口、控制面板、托盘和桌面显示 |
| `art/` | 七张原图、七张 4K 纹理、缩略图和图标 |

### 运行检查

```powershell
Start-Process -FilePath .\MoShi.exe -ArgumentList '--test-ui' -Wait -PassThru
New-Item -ItemType Directory -Path .\samples
Start-Process -FilePath .\MoShi.exe -ArgumentList '--gallery samples' -Wait -PassThru
```

第一项检查画作与时段切换、暂停、全屏返回和双输出同步。第二项向空目录写出七景四时样本、4K 静帧及检查报告。两项都不会接管当前桌面。

## 画作与文本

《秋思》沿用墨时 1.2 的底画。六幅唐诗新作使用 OpenAI 图像生成工具制作，原始尺寸为 1672 × 941，使用 Real-ESRGAN x4plus 重建并经 Lanczos 缩放至 3840 × 2160。上表链接指向各篇诗文底本。程序中的《陇西行》采用“烽戍断无烟”的文字，《出塞作》采用带“作”字的题名。
