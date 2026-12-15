# Super Mario C++（SDL3 + DLL）

一个用 C++ 写的 2D 横版超级玛丽小游戏。能跳、能踩敌人、能吃金币、能通关，图形和音乐都是真实贴图和音效。

> **只想玩、不想折腾编译？**
> 去本仓库右侧的 **Releases** 页面，下载 `SuperMario-CPP-v0.6.0-win64.zip`，解压后双击里面的 `MarioGame.exe` 就能玩，不需要装编译器。

这份说明是给**完全没接触过 C++ 游戏开发**的人写的，照着做就能跑起来。每一步都写清楚了"做什么、在哪做、为什么"。

---

## 一、先认识几个名词（不用背，看懂就行）

| 名词 | 用大白话讲 |
| --- | --- |
| **C++** | 写这个游戏的编程语言，代码都在 `.cpp` 文件里 |
| **SDL3** | 别人写好的"游戏工具箱"，帮我们把画面画到窗口上、把声音放出来，不用自己跟显卡、声卡打交道 |
| **SDL3_image** | SDL3 的配套插件，专门负责读 PNG 图片 |
| **DLL** | 一个能独立编译的小模块。这个项目的游戏规则（跑跳、碰撞、扣血）被单独编成了一个 `MarioLogic.dll` |
| **CMake** | 编译工具，它按 `CMakeLists.txt` 里写的规则，去指挥编译器干活 |
| **编译器（g++）** | 真正把 `.cpp` 文本变成 `.exe` 可执行文件的东西 |
| **编译** | 把源码"翻译"成电脑能直接运行的程序，改完代码必须重新编译才生效 |

一句话理解整个流程：
**装好编译器和 SDL3 → 用 CMake 编译 → 得到 `MarioGame.exe` → 把图片音乐放在旁边 → 双击玩。**

---

## 二、怎么玩

| 按键 | 作用 |
| --- | --- |
| `←` / `A` | 向左走 |
| `→` / `D` | 向右走 |
| `空格` / `↑` / `W` | 跳（按住能跳更高） |
| `R` | 通关后按它进入下一关；最后一关通关会回到第一关 |

游戏规则：

- 共 **3 关**：地上关 → 水下关 → 城堡关，每关背景音乐不同
- 吃金币加分，**每 10 分**会响一段无敌星音乐
- 顶砖块会变色并发出声音
- 踩敌人加分；踩乌龟会把它踩成龟壳
- 碰到敌人或时间到会掉一条命，**3 条命用完就 Game Over 重来**
- 走到最右边的旗杆就算通关
- 分数、生命、剩余时间都显示在**窗口标题栏**上
- 剩余时间少于 100 秒时，音乐会换成加速版（hurry）
- 最高分存在 `build\highscore.txt` 里，关掉游戏也不丢

---

## 三、开跑前的准备（只做一次）

需要准备两个东西：**编译器** 和 **SDL3 开发包**。都要解压到**路径里没有中文、没有空格**的地方（比如 `D:\`），否则很容易出莫名其妙的错。

### 第 1 步：装编译器 w64devkit

1. 搜索 `w64devkit`，去 GitHub 的 Releases 页面下载 **`w64devkit-x64-*.zip`**
2. 解压到 `D:\w64devkit-x64\`，确认里面有 `D:\w64devkit-x64\w64devkit\bin\g++.exe`
3. 把这个 `bin` 目录加进系统环境变量 `Path`：
   - 按 `Win` 键搜索「环境变量」→ 打开「编辑系统环境变量」
   - 点「环境变量」→ 在上半部分「用户变量」里找到 `Path` → 双击
   - 点「新建」，粘贴 `D:\w64devkit-x64\w64devkit\bin` → 一路确定
4. 验证：新开一个终端（PowerShell 或 cmd），输入下面这行，能打出 `g++` 版本号就成功了

```bash
g++ --version
```

> 小提示：改完环境变量后，**已经打开的终端不会生效**，必须关掉重开一个。

### 第 2 步：下载 SDL3 开发包

1. 去 SDL3 官方 GitHub 的 Releases，下载名字类似 **`SDL3-devel-3.x.x-mingw.tar.gz`** 的包（认准带 `mingw` 的那个）
2. 解压，会得到一层叫 `x86_64-w64-mingw32` 的文件夹
3. 把它放到 `D:\SDL3\` 下，最终路径是 `D:\SDL3\x86_64-w64-mingw32\`
4. 确认这三个文件夹都在：`D:\SDL3\x86_64-w64-mingw32\include`、`\lib`、`\bin`

> 这个包含 SDL3 本体和 SDL3_image 插件，不用另外再下。

### 第 3 步：告诉项目 SDL3 放在哪

用记事本或 VS Code 打开项目根目录的 `CMakeLists.txt`，找到这一行：

```cmake
set(SDL3_DIR "D:/SDL3/x86_64-w64-mingw32")
```

如果你解压的位置不一样，就把它改成你自己的实际路径。**注意路径要用正斜杠 `/`，不要用反斜杠 `\`。**

---

## 四、编译（每次改完代码都要做）

### 第 1 步：在项目文件夹里打开终端

打开 `GameProject` 文件夹，在地址栏输入 `powershell` 回车，或者右键菜单选「在终端中打开」。

### 第 2 步：配置（只需第一次做，或换过路径后做）

```bash
cmake -S . -B build -G "MinGW Makefiles"
```

- `-S .`：源码在当前文件夹
- `-B build`：让 CMake 把所有中间文件放进 `build` 文件夹（不污染源码目录）
- `-G "MinGW Makefiles"`：告诉它用 MinGW 这套编译器

看到 `Build files have been written to: ...\build` 就成功了。

### 第 3 步：编译

```bash
cmake --build build
```

看到最后一行是 `[100%] Built target MarioGame` 就成功了。

编译好的东西都在 `build` 文件夹里：

- `MarioGame.exe` —— 游戏本体
- `SDL3.dll`、`SDL3_image.dll` —— 自动复制过来的，缺了就打不开游戏
- `MarioLogic.dll` —— 游戏逻辑模块

> `MarioLogic.dll` 现在的 CMake 配置会自动起对名字，**不需要手动改名**了。

### 第 4 步：运行

双击 `build\MarioGame.exe` 开玩。

**不要**直接双击 `main.cpp`，也不要按 VS Code 里那个默认的 `g++.exe 生成活动文件` 任务——那只会单独编译一个 `.cpp`，链接不上 SDL3，必然报一堆 `undefined reference`。只认上面那两条 cmake 命令。

---

## 五、图片和音乐放哪、叫什么名

素材统一放在项目根目录的 **`assets\`** 文件夹里，编译时 CMake 会把它整份复制到 `build\assets\`，所以 exe 旁边一定有素材。

程序运行时的查找顺序是：**exe 所在目录 → 它的 `assets` / `assets\Sounds` / `Sounds` / `Sprites` 子目录 → 当前工作目录**。
随便从哪儿启动都不会缺素材；缺图片也不会崩，只是那块会用纯色方块代替。

### 图片（PNG，放 `assets\` 下）

| 文件名 | 用途 |
| --- | --- |
| `mario.png` | 马里奥（按原图比例缩放，不会被压扁） |
| `enemies.png` | 敌人精灵表，按 19×24 一格切图 |
| `brick.png` | 砖块 |
| `gold.png` | 金币、顶过的砖块 |
| `ground.png` | 地面 |
| `flag.png` | 可选。没有的话旗子会用色块画 |

想换素材：**保持文件名不变**，直接替换文件即可，不用改代码。

### 音效和音乐（放 `assets\Sounds\` 下）

程序是**按文件名开头**匹配的，前面的编号和名字都得对：

- **音乐**（会循环）：`01-main-theme`、`03-underwater`、`04-castle`、`05-starman`、`06-level-complete`、`08-you-re-dead`、`09-game-over`、`12-ending`、`15-hurry-underwater`、`16-hurry-castle`、`18-hurry-overworld`
- **音效**：`smb_jump-small`（跳）、`smb_coin`（金币）、`smb_stomp`（踩敌人）、`smb_bump`（顶砖）、`smb_flagpole`（旗杆）、`smb_warning`（时间告急）

对应关系举例：想换跳跃音效，就把你准备的 wav 命名成 `smb_jump-small.wav` 覆盖进去。

- 音乐优先用 `.mp3`（可以无缝循环），找不到或打不开会自动改用 `.wav`
- 音效必须是 `.wav`，程序用的播放接口只认 wav

---

## 六、每个文件是干什么的

```text
GameProject\
├── CMakeLists.txt        # 编译规则：源码有哪些、SDL3 在哪、编完复制哪些 DLL 和素材
├── main.cpp              # 主程序：开窗口、读键盘、画画面、切关卡、放音乐
├── MarioLogic.h          # 逻辑模块的"说明书"：有哪些结构体、哪些函数
├── MarioLogic.cpp        # 游戏规则本体：重力、跳跃、碰撞、踩敌人、吃金币、通关判定
├── assets\               # 素材
│   ├── mario.png 等图片
│   └── Sounds\           # 音乐和音效
├── .gitignore            # Git 忽略清单，打包上传时排除 build 等文件
├── .vscode\tasks.json    # VS Code 的编译任务配置
├── README.md             # 你正在看的这份说明
└── build\                # 编译产物（可删，删了重新编译就有）
    ├── MarioGame.exe     # 游戏本体
    ├── *.dll             # 依赖库
    ├── assets\           # 编译时从上面复制过来
    └── highscore.txt     # 最高分记录
```

改 `assets` 里的素材后不需要重新编译，只要再执行一次 `cmake --build build` 让复制动作跑一遍（或者手动把 `assets` 拷到 `build` 里）。
`build` 里的 `MarioGame.exe`、DLL 和 `highscore.txt` 每次重编都会被覆盖或保留，都不影响源码。

---

## 七、想自己改点东西

| 想改什么 | 去哪改 |
| --- | --- |
| 走多快 | `MarioLogic.cpp` → `Update()` 里的 `MOVE_SPEED`（默认 200） |
| 跳多高 | 同上，`JUMP_SPEED`（默认 -1050，越负跳越高） |
| 重力大小 | 同上，`GRAVITY`（默认 1900） |
| 每关限时 | `MarioLogic.cpp` → `Reset()` 里的 `timeLeft = 300.0f` |
| 初始生命 | 同上，`lives = 3` |
| 关卡布局（砖块、敌人、金币、旗杆位置） | `main.cpp` → `InitLevels()`，全是 `{ x, y, 宽, 高 }` 这样的数字，照着改就行 |
| 窗口大小 | `main.cpp` → `SDL_CreateWindow(...)` 的 `800, 600` |
| 时间告急的阈值 | `main.cpp` → 搜 `timeLeft <= 100.0f` |

改完记得重新执行 `cmake --build build` 再运行。

---

## 八、报错对照表

| 报错 / 现象 | 原因 | 怎么办 |
| --- | --- | --- |
| `g++ 不是内部或外部命令` | `Path` 没配好，或终端没重开 | 重新检查环境变量，关掉终端重开一个 |
| `找不到 SDL3` / `SDL3/SDL.h: No such file` | `SDL3_DIR` 路径写错了 | 检查 `CMakeLists.txt`，确认指向含 `include`、`lib` 的那一层，路径用 `/` |
| `The current CMakeCache.txt directory ... is different` | 整个工程被复制/移动过，`build` 里缓存了旧路径 | 删掉 `build\CMakeCache.txt`，重新执行 `cmake -S . -B build -G "MinGW Makefiles"` |
| `Permission denied` | 游戏还开着，`exe` 被占用 | 先关掉 `MarioGame.exe`，再编译 |
| 双击 exe 弹「找不到 SDL3.dll」 | 依赖库没跟 exe 在一起 | 重新编译一次（CMake 会自动复制）；或手动把 DLL 拷到 exe 旁边 |
| `undefined reference to ...` | 用错了编译方式（比如按了 VS Code 默认那个 `g++` 任务） | 只用 `cmake --build build` |
| 有画面但全是色块、没有贴图 | 图片文件不在 exe 旁边，或文件名不对 | 把 png 放进 `build`，文件名照第五节写 |
| 有画面没声音 | `Sounds` 文件夹不在 exe 旁边，或文件名对不上 | 把音频放进 `build\Sounds`，名字照第五节写 |
| 窗口一闪就没了 | 素材路径或 DLL 有问题，程序初始化失败 | 在终端里用 `.\MarioGame.exe` 启动，能看到具体报错文字 |

---

## 九、当前版本

`V0.6.0`，相对上一版修掉了这些实打实影响游玩的问题：

- 马里奥、敌人、旗子贴图加载不对（图片名对不上、精灵表切片尺寸错），现在都能正确显示
- 跳跃、金币、踩敌人、顶砖的音效全部没声音，现在都接上了
- 背景音乐会被音效顶掉、且永不恢复，现在音乐和音效可以同时播放（音乐改用 MCI）
- 帧率被写死成 60fps 对应的时间步长，掉帧时整局变慢，现在用真实帧间隔
- 按住跳跃键落地会自动连跳，现在只在按下瞬间起跳
- 死亡重来时金币和敌人状态不重置，现在和 Game Over 分支保持一致
- 素材只从当前工作目录找，从别处启动就丢素材，现在优先从 exe 目录找
- 新增：时间告急音乐、每 10 分无敌星音乐、像素素材改用最近邻缩放不糊、标题栏不再每帧重复设置

---

## 十、仓库里放了什么、exe 在哪

Git 仓库里**只放源码和素材**（约 19 MB，主要是 `assets\Sounds` 里的音频），编译产物一律不进仓库：

- 会提交：`CMakeLists.txt`、`main.cpp`、`MarioLogic.h/.cpp`、`assets\`、`README.md`、`.gitignore`
- 不会提交：`build\` 整个目录（exe、DLL、CMake 缓存、最高分存档）

**可执行文件（.exe）通过 Releases 发布**，不放进仓库源码里。这样做的好处是：

- 仓库保持干净，别人 clone 下来拿到的是能看懂的源码
- exe 走 Release 附件，下载方便、不会每次都往 Git 历史里塞几十 MB 的二进制
- 想更新版本，只要重新打一个 zip 传到新的 Release

打包发布时 zip 里应该包含：`MarioGame.exe`、`SDL3.dll`、`SDL3_image.dll`、`MarioLogic.dll`、`assets\` 整个目录。

> 注意：exe 依赖的三个 DLL 必须和它放在同一层目录，缺一个就打不开；`assets` 也要跟着一起打包，否则没图没声音（但还是能跑）。