# 作業 03：C++ 遊戲引擎基礎架構

> 2D-only 遊戲引擎與編輯器，目前進度 **M31（Dino Runner 範例專案／編輯器路徑欄位整合）**。  
> 規劃與設計筆記見 [`專案架構.md`](專案架構.md)。

## 安裝與建置

### 1. 系統環境

本專案以 **Windows + WSL2（Ubuntu 24.04 x86_64）** 為主要開發與執行環境，圖形視窗透過 WSLg／X11 顯示。

| 項目 | 需求／實際環境 |
|---|---|
| 作業系統 | Windows（WSL2）上的 Ubuntu 24.04.4 LTS（Noble Numbat）x86_64 |
| Linux 核心 | `6.6.87.2-microsoft-standard-WSL2` |
| 圖形環境 | WSLg／X11，支援 OpenGL 4.5 core context |
| 編譯器 | g++ 13.3（C++20，隨 `_toolchain/` 提供） |
| 建置工具 | CMake 3.31.6（最低需求 3.20）、Ninja 1.12.1（隨 `_toolchain/` 提供） |
| 系統權限 | **不需要 sudo**；工具鏈與 X11/GL 開發標頭都解壓在專案目錄內 |
| 網路 | 第一次 CMake configure 需要網路與 `git`，供 FetchContent 下載第三方庫 |

### 2. 所需套件與工具鏈

#### 專案內建工具鏈 `_toolchain/`

`_toolchain/` 是免安裝的工具鏈，內容由 `.deb` 解壓而來：

| 路徑 | 內容 |
|---|---|
| `_toolchain/env.sh` | 設定 `PATH`、`CPATH`、`CPLUS_INCLUDE_PATH`、`LIBRARY_PATH`、`LD_LIBRARY_PATH` |
| `_toolchain/bin/` | `g++`（13.3）、`ninja`（1.12.1） |
| `_toolchain/cmake/` | CMake 3.31.6（`cmake`、`ctest` 等） |
| `_toolchain/root/` | 解壓後的 g++ 13.3、X11/OpenGL 開發標頭與函式庫 |
| `_toolchain/debs/` | 原始 `.deb` 套件（binutils、gcc-13、X11 執行期函式庫等） |
| `_toolchain/` 根目錄 `.deb` | X11/GL 開發套件，例如 `libgl-dev`、`libglx-dev`、`libstdc++-13-dev`、`libx11-dev`、`libxcb1-dev`、`libxcursor-dev`、`libxext-dev`、`libxfixes-dev`、`libxi-dev`、`libxinerama-dev`、`libxrandr-dev`、`libxrender-dev`、`x11proto-dev` 等 |

> 注意：`env.sh` 結尾會 `unset` 內部變數；每開一個新 shell，執行指令前都要重新 `source` 一次。

#### 第三方庫（CMake FetchContent）

以下套件會在建置 configure 時自動下載，不需要手動安裝：

- spdlog v1.14.1
- GLFW 3.4
- GLM 1.0.1
- EnTT v3.15.0
- nlohmann_json v3.11.3
- Dear ImGui v1.90.9
- miniaudio 0.11.21
- Box2D v2.4.2
- Lua 5.4.8

另有單檔程式庫直接放在 `engine/third_party/`：`stb_image.h`、`stb_truetype.h`。

#### 若不使用 `_toolchain/`（一般 Ubuntu 24.04）

可自行以系統套件安裝等效工具與開發標頭：

```bash
sudo apt update
sudo apt install -y build-essential g++-13 cmake ninja-build git \
  libgl-dev libglx-dev libstdc++-13-dev \
  libx11-dev libxau-dev libxcb1-dev libxcursor-dev libxdmcp-dev \
  libxext-dev libxfixes-dev libxi-dev libxinerama-dev libxrandr-dev \
  libxrender-dev x11proto-dev
```

之後就不需要 `source _toolchain/env.sh`，也不用設定下方的 `CMAKE_INCLUDE_PATH`／`CMAKE_LIBRARY_PATH`。

### 3. 建置步驟

以下指令假設終端機位於專案根目錄 `03/`（即本 README 所在目錄）。

```bash
cd engine
source ../_toolchain/env.sh

# 取得內建工具鏈絕對路徑，供 CMake 尋找 X11/GL 標頭與函式庫
TC_ROOT="$(cd ../_toolchain/root && pwd)"

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DENGINE_WITH_ASAN=OFF \
  -DGLFW_BUILD_WAYLAND=OFF \
  -DCMAKE_INCLUDE_PATH="$TC_ROOT/usr/include;$TC_ROOT/usr/include/x86_64-linux-gnu" \
  -DCMAKE_LIBRARY_PATH="$TC_ROOT/usr/lib/x86_64-linux-gnu;$TC_ROOT/usr/lib/gcc/x86_64-linux-gnu/13"

cmake --build build
```

- 若已經在 `engine/` 內，改為 `source ../_toolchain/env.sh` 即可。
- 建置產物位於 `engine/build/bin/`：`Sandbox`、`Runtime`、`EngineTests` 等測試執行檔，以及 `libEngine.a`、`libglfw3.a`。
- **Debug**：把 `-DCMAKE_BUILD_TYPE=Release` 改成 `Debug`；需要 AddressSanitizer 時再加 `-DENGINE_WITH_ASAN=ON`。
- **保留符號 + ASan**：可用 `-DCMAKE_BUILD_TYPE=RelWithDebInfo -DENGINE_WITH_ASAN=ON`。
- **不建置測試**：加 `-DENGINE_BUILD_TESTS=OFF`。
- 本機 WSL 9p/OneDrive I/O 曾使獨立的 Debug configure 停滯；Release 已完整驗證，Debug 指令相同。

#### 常見建置問題

| 症狀 | 原因與解法 |
|---|---|
| configure 找不到編譯器 | 忘了先 `source ../_toolchain/env.sh` |
| GLFW 找不到 X11 標頭／函式庫 | `CMAKE_INCLUDE_PATH`／`CMAKE_LIBRARY_PATH` 未指向 `_toolchain/root`，請確認 `TC_ROOT` 是否正確 |
| configure 卡在 FetchContent | 第一次 configure 需要網路與 `git`；確認可連線 GitHub，或稍後重試 |
| configure／建置很慢 | 本專案位於 WSL 的 OneDrive 目錄時，9p 檔案 I/O 較慢；可先嘗試 `Release` 或將專案複製到 WSL 原生檔案系統 |

### 4. 執行測試

```bash
ctest --test-dir build --output-on-failure
```

### 5. 啟動程式

#### Sandbox 編輯器

在 WSL 的 `engine/` 目錄下：

```bash
source ../_toolchain/env.sh
./build/bin/Sandbox
```

或在 Windows PowerShell（專案根目錄 `03/`）執行：

```powershell
.\run-sandbox.ps1            # 正常開窗，ESC 或關閉視窗結束
.\run-sandbox.ps1 -Frames 15 # 跑 15 幀後自動關閉（驗證用）
```

供自動化驗證時，也可在 WSL 設定環境變數自動關閉：

```bash
ENGINE_TEST_FRAMES=15 ./build/bin/Sandbox
```

#### Runtime 獨立執行檔

不啟用 ImGui／編輯器，直接載入指定場景並執行物理、Lua、動畫、音訊與 2D 繪製：

```bash
./build/bin/Runtime --scene examples/dino_runner/scenes/dino_runner.json
```

- Sandbox 與 Runtime 支援的命令列參數：
  - 共用：`--scene <path>`、`--frames N`、`--title <text>`、`--width/--height`
  - Sandbox 另有：`--export <dir>`
- Runtime 操作：`Esc` 離開、`Space`／`P` 暫停。
- Dino Runner 可攜範例位於 `engine/examples/dino_runner/`，也可進入該資料夾以相對路徑執行（詳細操作見該資料夾內 README）。

### 6. 目錄

- [專案簡介](#專案簡介)
- [模組與檔案](#模組與檔案)
- [功能總覽](#功能總覽)
  - [引擎核心、平台與事件](#引擎核心平台與事件)
  - [渲染、相機與資源](#渲染相機與資源)
  - [場景、物理與腳本](#場景物理與腳本)
  - [編輯器與工作流程](#編輯器與工作流程)
  - [文字與 HUD／UI（M29）](#文字與-hudui-m29)
  - [動畫與音訊（M30）](#動畫與音訊-m30)
  - [Runtime、匯出與範例專案](#runtime匯出與範例專案)
- [操作說明](#操作說明)
- [測試範圍](#測試範圍)
- [里程碑與驗收](#里程碑與驗收)
- [已知限制](#已知限制)
- [目錄結構](#目錄結構)

---

## 專案簡介

本專案為 **2D-only** 的 C++20 遊戲引擎與編輯器：

- `engine/`：靜態庫 `Engine`，包含核心、平台、2D 渲染、場景、物理、Lua 腳本、音訊、UI、編輯器與匯出功能。
- `sandbox/`：`Sandbox` 編輯器執行檔（ImGui 介面）。
- `runtime/`：`Runtime` 獨立執行檔，可輸出成不開編輯器的可執行遊戲。
- `tests/`：自動化測試（`EngineTests`、`RendererTests`、`SceneTests` 等）。
- 目前已清除 3D 模組，專注 2D 管線。

## 模組與檔案

| 模組 | 檔案 | 內容 |
|---|---|---|
| 專案骨架 | `engine/` | 頂層 CMakeLists、`cmake/CompilerWarnings.cmake`、`engine/`（靜態庫 Engine）、`sandbox/`（執行檔 Sandbox）、`runtime/`（執行檔 Runtime）、`tests/`（EngineTests 等） |
| Core | `engine/include/engine/Types.h` | `Scope<T>`／`Ref<T>` 工廠函式、固定寬度整數別名 |
| Core | `engine/include/engine/Log.h` + `src/core/Log.cpp` | 包裝 spdlog；ENGINE（核心）／APP（應用）雙 logger；Trace～Critical |
| Core | `engine/include/engine/Assert.h` | `ENGINE_ASSERT(cond, msg)`；Debug 中斷、Release 編譯消失 |
| Core | `engine/include/engine/Timer.h` | `steady_clock` 計時，`Tick()` 回傳 deltaTime |
| Core | `engine/include/engine/UUID.h` + `src/core/UUID.cpp` | Entity 用 64-bit 隨機 ID，支援字串轉換 |
| Platform | `engine/include/engine/Window.h` + `src/platform/GlfwWindow.{h,cpp}` | Window 抽象 + GLFW 實作；OpenGL 4.5 core context；視窗／鍵盤／滑鼠 callback |
| Platform | `engine/include/engine/Input.h` + `src/platform/Input.cpp` | `IsKeyDown`、`IsMouseButtonDown`、`MousePosition`（GLM `vec2`） |
| Platform | `engine/include/engine/FileSystem.h` + `src/platform/FileSystem.cpp` | 文字／二進位讀檔、寫入文字檔、`assets/` 路徑解析 |
| Event | `engine/include/engine/events/*.h` | `Event`、`EventDispatcher`、Window／Key／Mouse 事件、分類旗標與 `handled` |
| Layer | `engine/include/engine/Layer.h`、`LayerStack.h` + `src/application/LayerStack.cpp` | Layer 生命週期、Layer／Overlay 排序、由上而下派發 |
| Application | `engine/include/engine/Application.h` + `src/application/{Application,EntryPoint}.cpp` | 主迴圈（固定步長 1/60）、事件分發、`CreateApplication()` 入口 |
| Renderer | `engine/include/engine/renderer/*.h` | `GraphicsContext`、`BufferLayout`、`VertexBuffer`／`IndexBuffer`／`VertexArray`、`Shader`、`Texture2D`、`Framebuffer`、`RenderCommand` |
| Renderer | `src/renderer/opengl/*` | OpenGL 4.5 後端；`GlLoader` 以 `glfwGetProcAddress` 載入函式 |
| Renderer | `src/renderer/stb_image_impl.cpp` + `third_party/stb_image.h` | PNG／JPEG／BMP 解碼 |
| Renderer2D | `engine/include/engine/renderer/Renderer2D.h` + `src/renderer/Renderer2D.cpp` | 批次渲染：單次 flush 最多 10,000 quad、16 個貼圖 slot；統計 draw call／quad／vertex |
| Camera | `engine/include/engine/renderer/OrthographicCamera.h`、`CameraController.h` | 正交投影（位置／旋轉／縮放）、Q／E 旋轉、滾輪縮放、中鍵拖曳平移 |
| Scene | `engine/include/engine/scene/Scene.h`、`Entity.h`、`Components.h` | EnTT registry；`CreateEntity`／`DestroyEntity`；Tag、ID、Transform、SpriteRenderer、CameraComponent、Rigidbody2D、BoxCollider2D、CircleCollider2D、ScriptComponent、Parent（階層）、Canvas／UIRect／TextComponent／UIButton、Animator、AudioSource／AudioListener、Tilemap |
| Systems | `engine/include/engine/scene/systems/*.h` | `TransformSystem`（含父子階層世界矩陣）、`SpriteRenderSystem`（依 z 排序）、`CameraSystem`、`PhysicsSystem`、`ScriptSystem`、`AnimationSystem`、`AudioSystem`、`UISystem` |
| Resource | `engine/include/engine/resource/*.h` + `src/resource/ResourceManager.cpp` | `Handle<T>`、`ResourceCache<T>`（key 去重、load／hit 統計）；`ResourceManager` 管理貼圖、著色器與字型 |
| Serialization | `engine/include/engine/scene/SceneSerializer.h` + `src/scene/SceneSerializer.cpp` | JSON 存讀 Tag／ID／Transform／Parent／Sprite／Camera／物理／腳本／UI／動畫／音訊／Tilemap 等元件 |
| UI | `engine/include/engine/imgui/ImGuiLayer.h` + `src/imgui/ImGuiLayer.cpp` | ImGui overlay、GLFW／OpenGL3 backends、`OnImGuiRender` 呼叫與事件擷取 |
| Editor | `engine/include/engine/editor/*.h` + `src/editor/*.cpp` | 選單列／工具列、Play／Pause／Stop、Hierarchy／Inspector、Assets、Console、Gizmo、Undo／Redo、多場景管理、Prefab、Sprite 動畫、Tilemap、遊戲音訊、物理除錯、Runtime 匯出、Lua 遊戲性 API、碰撞與 Trigger 回呼、全螢幕等比縮放、資產匯入／搜尋／管理、Entity 複製貼上與未存提示 |
| Scripting | `engine/include/engine/scene/systems/ScriptSystem.h` + `src/scene/systems/ScriptSystem.cpp` | Lua 5.4 行為腳本、`OnCreate`／`OnUpdate`／`OnDestroy`／`OnCollision*`／`OnTrigger*`／`OnAnimationEvent`、熱重載、計時器／事件、Transform／輸入／音效／動畫／實體／物理查詢 API |
| Text | `engine/include/engine/renderer/Font.h`、`TextRenderer.h` + `src/renderer/Font.cpp`、`TextRenderer.cpp` | stb_truetype 字型 atlas、世界座標文字繪製 |
| Audio | `engine/include/engine/audio/AudioEngine.h` + `src/audio/AudioEngine.cpp` | miniaudio 播放、`SoundHandle`、主音量、loop、active sound 管理 |
| Physics | `engine/include/engine/scene/systems/PhysicsSystem.h` + `src/scene/systems/PhysicsSystem.cpp` | Box2D world、Rigidbody2D、Box／CircleCollider2D、碰撞圖層／遮罩、Raycast／Overlap 查詢、固定步長模擬與 Transform 同步 |
| Assets | `assets/shaders/quad.{vert,frag}`、`assets/shaders/quad-batch.{vert,frag}`、`assets/textures/`、`assets/sounds/click.wav`、`assets/fonts/`、`assets/scripts/` | 四邊形／批次著色器、棋盤貼圖、UI 音效、範例字型與腳本 |

## 功能總覽

### 引擎核心、平台與事件

- **Application**：固定步長 1/60 主迴圈、事件分發、`CreateApplication()` 入口。
- **Layer**：Layer 生命週期、Layer／Overlay 排序、由上而下事件派發；`EscapeWatchLayer` 用來驗證 `handled`（正常不應看到 `Escape reached lower layer` 警告）。
- **Event**：`EventDispatcher` 型別分派、分類旗標與 `handled`；目前即時派發，尚無每幀事件佇列。
- **Input**：鍵盤／滑鼠 polling，GLM `vec2` 滑鼠位置；無視窗時提供安全預設值。
- **FileSystem**：文字／二進位讀檔、寫入文字檔、`assets/` 路徑解析；`ResolveAssetPath` 會額外從執行檔目錄與其 `assets/` 找資產，匯出遊戲可從任意工作目錄啟動。
- **Log**：ENGINE／APP 雙 logger；每秒記錄 quad 數、draw call、vertex 數與 FPS；啟動時顯示貼圖快取統計，關閉時顯示 release 前後 Handle 有效性；鍵盤／滑鼠／滾輪／視窗縮放事件皆會輸出 log（滑鼠移動為 Trace 等級）。
- **關閉流程**：`ESC` 或視窗右上角 X 結束，log 顯示 `Application run loop end`／`Engine shutdown`，exit 0。

### 渲染、相機與資源

- **OpenGL 4.5 core** 後端；`GlLoader` 為內建 glad 等價實作。
- **Renderer2D 批次渲染**：單次 flush 最多 10,000 quad、最多 16 個貼圖 slot；超過會自動 flush（尚未做跨批次排序）。
- **Buffer／Shader／Texture／Framebuffer** 抽象；場景先渲染到視窗大小的離屏 Framebuffer，再由 ImGui Scene Viewport 顯示。
- **OrthographicCamera／CameraController**：位置、旋轉、縮放；滾輪縮放 `0.1`～`20` 倍、中鍵拖曳平移、`R` 重設視角；相機預設停用 Q／E 旋轉，避免視角意外傾斜。全螢幕或視窗縮放時同步更新投影比例避免變形。
- **ResourceManager**：`Handle<T>` 與 `ResourceCache<T>` 以 key 去重並統計 load／hit；`Release` 後所有 Handle 副本失效，資源於所有副本解構後才真正釋放；快取為單執行緒。
- **Font／TextRenderer**：stb_truetype 字型 atlas、世界座標文字；`ResourceManager::LoadFont` 快取字型。
- **SpriteRenderSystem**：每幀依 `Transform.Position.z` 排序繪製（10k 規模可接受）。

### 場景、物理與腳本

- **Scene／Entity**：EnTT registry；`CreateEntity`／`DestroyEntity`；支援 Tag、ID、Transform、SpriteRenderer、CameraComponent、Rigidbody2D、Box／CircleCollider2D、ScriptComponent、Parent 階層、Canvas／UI、Animator、AudioSource／AudioListener、Tilemap。
- **Systems**：`TransformSystem` 計算含父子階層的世界矩陣；`SpriteRenderSystem`、`CameraSystem`、`PhysicsSystem`、`ScriptSystem`、`AnimationSystem`、`AudioSystem`、`UISystem`。
- **SceneSerializer**：JSON 存讀所有主要元件與 UUID／Parent；支援錯誤檔案處理。
- **Physics（Box2D 2.4.2）**：
  - `Rigidbody2D`、`BoxCollider2D`、`CircleCollider2D`（Radius／Offset／Density／Friction／Restitution／IsTrigger／Layer／Mask）。
  - 碰撞圖層 1..8 與可碰撞圖層 mask（L1–L8），Inspector／序列化／Prefab 均保留。
  - `PhysicsSystem::Raycast` 回傳最近命中的 Entity／點／法線／距離；`OverlapCircle` 回傳重疊 Entity。
  - 固定步長模擬與 Transform 同步。
- **碰撞與 Trigger 回呼**：
  - `IsTrigger=true` 建立 Box2D sensor（不阻擋、只回報）。
  - Lua 可實作 `OnCollisionEnter/Stay/Exit(self, other)` 與 `OnTriggerEnter/Stay/Exit(self, other)`。
  - `PhysicsSystem::ConsumeCollisionEvents` 集中處理接觸 Enter／Stay／Exit，`ScriptSystem` 自動派發；Destroy 後清除殘留接觸記錄。
- **Lua 5.4 腳本生命週期**：
  - `OnCreate`、`OnUpdate`、`OnDestroy`。
  - `After(seconds, fn)` 延遲回呼（Owner 銷毀時自動清理）。
  - `Listen(event, fn)` + `Emit(event, ...)` 全域事件。
  - **熱重載**：Play 中修改 `assets/scripts/*.lua`（mtime 或檔案大小變動）會先呼叫舊版 `OnDestroy`、清理 listener／timer，再重新載入執行新版 `OnCreate`。
- **Lua 實體 API**：
  - `FindEntity(name)`（依 Tag，找不到回傳 nil）、`FindEntitiesByTag(name)`（Entity 陣列）。
  - `Spawn(name, x, y[, z])` 建立含 Transform 的 Entity。
  - `Destroy(entity)` 延遲安全刪除（同步停止音效、物理 body、觸發 `OnDestroy`）。
  - `GetTag`／`SetTag`、`HasComponent(entity, name)`（含 CircleCollider2D 與 UI 元件）、`GetScale`。
  - `GetPosition`／`SetPosition`、`SetRotation` 會同步更新 Box2D body。
- **Lua 物理 API**：
  - `SetVelocity`、`GetVelocity`、`ApplyImpulse`、`ApplyForce`、`SetGravityScale`。
  - `Raycast(x1, y1, dx, dy, maxDist[, ignoreEntity[, includeTriggers]])` 回傳 `{entity,x,y,nx,ny,distance,trigger}` 或 nil。
  - `OverlapCircle(x, y, radius[, includeTriggers])`。
- **Lua 遊戲性 API**：
  - `Input.IsKeyDown(name)`（A/D/Left/Right/Space/F1…，不分大小寫）、`Input.IsMouseButtonDown("left"/"right"/"middle" 或數字)`、`Input.MouseX()`／`MouseY()`；C++ `Input::KeyFromName` 提供純邏輯按鍵名稱對應。
  - `PlaySound(path[, volume[, loop]])`。
  - `PlayAnimation(entity, clipName)` 依片段名稱切換 Animator 動畫。
  - `SetText`／`GetText`／`WasButtonClicked(label)`。
  - `StopSound`／`PauseSound`／`ResumeSound`／`SetSoundVolume`／`IsSoundPlaying`（無音訊裝置時安全回傳 false）。
  - 音訊元件 API：`PlayAudio`／`StopAudio`／`SetAudioVolume`／`IsAudioPlaying`。

### 編輯器與工作流程

- **Sandbox 介面**：
  - **選單列／工具列**：File（New／Open／Recent／Save／Save As／Reload／Import Asset／New Asset Folder／Exit）、Edit（Undo／Redo／Copy／Paste／Duplicate／Delete Entity）、Play、View（面板開關、Tools／Animation Editor、Reset View、Reset Layout、Toggle Fullscreen）、Help；工具列提供快速新增 Empty／Sprite／Camera、Gizmo 模式、Grid／Snap，以及目前場景名稱／未存星號／EDIT／PLAY／PAUSED 狀態。
  - **Scene Viewport**：固定在左上、不可拖曳／縮放／收合，位置與大小隨 UI scale 等比縮放；視窗縮放或全螢幕時 Framebuffer 同步重建。
  - **Tools 面板**（分頁 Debug／Animation／Tilemap）：顯示 Entity／Quad／Draw call／Vertex／FPS、貼圖與 shader load／hit 統計、Framebuffer 尺寸、相機位置、音訊狀態與主音量；提供 Save／Load、Play Click 按鈕與 VSync 開關。
  - **Hierarchy**：列出場景實體（可過濾、可隱藏 10,000 個背景 Sprite），右鍵可新增子 Entity／清除父節點／刪除／Save as Prefab；拖曳可重新掛載 Parent（含循環檢查）。
  - **Inspector**：編輯 Tag、Transform、Sprite（貼圖路徑與拖放指派）、Camera、Rigidbody2D、Box／CircleCollider2D、Script、AudioSource、TextComponent、UI 等元件；提供 `Add Component`／`Remove`。
  - **Assets／Console**：Assets 遞迴列出 textures／scripts／sounds／shaders／fonts／prefabs 與子資料夾，提供 Import／New Folder／Refresh、貼圖縮圖與尺寸預覽、音效雙擊試聽、Prefab／腳本提示；Console 即時顯示 ENGINE／APP log，可清空，並支援 Trace／Info／Warn／Error 等級過濾與關鍵字搜尋。
- **Play 模式**：
  - Play 前自動快照；Playing 時執行 Box2D、Lua、動畫、音訊與動態 Sprite；Pause 凍結；Stop 還原快照。
  - 刪除或更換相機／動態實體後會自動清理失效參考，不會在 Play 時崩潰。
  - Play／Paused 時 Scene Viewport 以 Box2D 實際 fixture 繪製物理除錯框（動態綠色、靜態青色，可由 View > Physics Debug 開關）。
  - Console 可定位執行期錯誤；Scene Viewport 取得焦點時可按 Space 切換 Pause／Resume。
  - `F5` 手動存讀場景、`F9` 重新載入並繼續播放動畫、`P` 播放音效。
- **Undo／Redo**：
  - `Ctrl+Z` 復原；`Ctrl+Y` 或 `Ctrl+Shift+Z` 重做。
  - 涵蓋新增／刪除 Entity、改父節點、Add／Remove Component、Inspector 屬性修改、Gizmo 拖曳、Prefab 實例化與重新載入；Play 中停用。
- **場景管理**：
  - Open Scene 對話框列出可開啟的 JSON；Save Scene As 可指定 `scenes/` 下新檔；Recent Scenes 記錄最近 8 個；場景未儲存時標題列顯示 `*`。
  - 快捷鍵：`Ctrl+S` 儲存、`Ctrl+Shift+S` 另存、`Ctrl+O` 開啟、`Ctrl+N` 新場景。
  - New／Open／Recent／Reload／Exit 在未儲存時跳出 Save／Don't Save／Cancel 確認，取消不改變場景。
- **Entity 複製／貼上／重製**：
  - Hierarchy 右鍵或 Edit 選單：Copy（`Ctrl+C`）、Paste as Child（`Ctrl+V`）、Duplicate（`Ctrl+D`）。
  - 整個子樹與所有元件（含 CircleCollider2D、物理圖層、腳本）一併複製；新 Entity 取得新 UUID、腳本執行狀態清空；Duplicate 根位置微移 0.25；可 Undo／Redo。
- **Prefab 與資產流程**：
  - Hierarchy 右鍵 `Save as Prefab` 將 Entity 子樹存到 `prefabs/<Name>.prefab.json`。
  - 重新整理 Assets 後可從 Prefabs 群組拖曳到 Scene Viewport 實例化（以滑鼠世界座標定位）。
  - Inspector 的 Prefab Instance 區塊提供 `Reload Prefab`（重新讀取來源檔、保留位置與父節點）與 `Apply to Prefab`（以目前實例覆寫來源檔）。
  - Undo／Redo 涵蓋實例化與重新載入。
- **通用資產匯入（內建檔案瀏覽器）**：
  - Assets 面板的 **Import...**（或 File > Import Asset...）開啟視覺化對話框：Up／Home／Project／C: Drive 按鈕、路徑列、`[Dir]` 子資料夾瀏覽。
  - 支援圖片（`.png/.jpg/.jpeg/.bmp`）、音效（`.wav`）、腳本（`.lua`）、字型（`.ttf/.otf`）與 `.prefab.json`；依類型自動帶入目的分類（textures／sounds／scripts／fonts／prefabs）。
  - Destination 下拉選單可選擇 `assets/` 子資料夾，並可直接輸入名稱按 **Create Folder** 建立新資料夾；同名檔案自動加 `_1` 等後綴不覆蓋；完成後自動 Refresh 並選取新資產。
- **資產搜尋／管理**：
  - Assets 頂部搜尋框即時過濾資料夾與檔案。
  - 右鍵檔案或資料夾可 Rename、Move to...（可順便建立新目的資料夾）、Duplicate、Delete（刪除前確認）。
  - 重新命名或移動後同步更新場景中所有 SpriteRenderer／Tilemap／ScriptComponent／AudioSource／PrefabInstance 的資產路徑。
- **資料夾管理**：
  - **New Folder...**（或 File > New Asset Folder...）在 `assets/` 下建立資料夾。
  - Assets 清單遞迴掃描並以 `[Dir] 相對路徑` 顯示子資料夾、檔案以相對路徑顯示。
  - 也可手動把圖檔放進 `assets/textures/` 後按 Assets > Refresh。
- **統一來源／目的路徑欄位 `AssetPathField::Draw(label, path, kind, hint)`**：
  - 所有編輯器路徑欄位皆可直接輸入、從 Assets 面板拖曳資產（或資料夾）到欄位，或按 **Browse...** 開啟內建瀏覽器挑選。
  - 瀏覽器支援 Up／Assets Root（或 Project Root）、路徑列 + Go、資料夾／檔案清單、雙擊確認、資材類型過濾、貼圖預覽與 Select／Cancel。
  - 已套用至 Inspector 的 Sprite Texture、Script Path、AudioSource Clip、TextComponent Font，以及 Tilemap 貼圖、Open Scene、Save Scene As、Export Game 輸出資料夾。
- **全螢幕等比縮放**：
  - `F11` 或 View > Toggle Fullscreen 切換桌面全螢幕。
  - 編輯器以 `min(width/1280, height/720)` 為 UI scale，同步縮放字型、ImGui 樣式、Scene Viewport、工具列與所有面板位置／大小（16:9 滿版、其他比例維持等比）。
  - Sandbox 與 Runtime 皆支援；相機投影比例隨視窗更新避免變形。
- **預設啟動為空白場景**：只建立必要的 `Camera` Entity（與 `AudioListener`），不載入 10,000 顆背景 Sprite、動畫角色、Tilemap、音效來源或物理方塊；可用工具列的 Empty／Sprite／Camera 或 File > New Scene 重新開始。空白場景按工具列 `Sprite` 會使用 `textures/checker.png`。

### 文字與 HUD／UI（M29）

- **元件**：`Canvas`（參考解析度，預設 1280×720）、`UIRect`（純色矩形）、`TextComponent`（世界文字或 Canvas HUD 文字，支援字型／字級／顏色／左中右對齊）、`UIButton`（Normal／Hover／Pressed／Text 顏色與 Interactable）。
- **排版與互動**：Canvas 子孫以左上角為原點的參考像素排版並累積父層位置／縮放；`UISystem` 以正規化指標位置做 hit-test，更新 `Hovered`／`Pressed`／`Clicked`／`ClickCount`，並在 Sprite 之後繪製世界文字與各 Canvas（全螢幕縮放時指標同步換算）。
- **座標修正**：Canvas 繪製使用 Y 向上正交投影，並把左上原點的 Canvas Y 轉為 `worldTop = height - uiY`（矩形、置中文字與 Canvas 文字一致），修正 HUD 文字／版面上下顛倒問題。
- **Inspector／序列化／Prefab** 全面支援；Lua 新增 `SetText`／`GetText`／`WasButtonClicked(label)` 與 `HasComponent(..., "canvas"/"uirect"/"textcomponent"/"uibutton")`。
- **示範場景**：Demos > HUD / Canvas Demo (M29) 建立 Canvas、分數與血量文字、血條與 Heal／Damage 按鈕；`hud_demo.lua` 在 Play 中每 1.5 秒加分、按鈕調整血量並更新文字／血條。

### 動畫與音訊（M30）

- **Sprite 動畫**：
  - `SpriteRenderer` 支援 spritesheet 切格（Columns／Rows）。
  - `Animator` 保存多段 `AnimationClip`（名稱、起始 frame、長度、FPS、Loop）。
  - Tools 視窗 Animation 分頁可新增／刪除片段、調整參數並以時間軸按鈕即時預覽；Play 模式由 `AnimationSystem` 推進動畫並更新 atlas UV。
- **動畫事件與狀態機**：
  - `AnimationClip.Events` 定義相對影格事件，抵達時呼叫 Lua `OnAnimationEvent(self, clipName, eventName)`。
  - `Animator.Transitions` 支援 `FromClip`（或 `*`）／`ToClip`／`Trigger`；Lua 以 `SetAnimationTrigger(entity, trigger)` 觸發；Trigger 為空代表非循環片段播畢自動轉移。
  - `PlayAnimation` 走 `AnimationSystem::PlayClip` 並派發第 0 格事件；`GetAnimationClip(entity)` 查詢目前片段。
  - Inspector 提供片段選擇、Play／Pause、逐格前後與事件／轉移數量顯示；Animation Editor 可編輯事件與轉移。
- **音訊**：
  - `AudioEngine`（miniaudio）支援播放、`SoundHandle`、主音量、loop、active sound 管理。
  - `AudioEngine` 新增 `PauseSound`／`ResumeSound`／`IsSoundPlaying`／`SetSoundVolume`／`GetSoundVolume`／`SetSoundLooping`。
  - `AudioSource`（Clip 路徑、Volume、Loop、PlayOnAwake）與 `AudioListener`（Primary、Volume）；Play 時 `AudioSystem` 依元件設定播放／停止，Stop 或切換場景時自動清理。
  - Inspector 可編輯 AudioSource、提供 Preview／Stop 與即時狀態。
  - 音訊由 miniaudio 播放 `sounds/click.wav`；`P` 鍵或 Debug 面板按鈕可播放。
- **示範場景**：Demos > Animation, State Machine & Audio Demo (M30) 建立帶 Idle／Walk／Attack 片段與事件／轉移的 AnimatedHero 與 AudioSource；`animation_audio_demo.lua` 以 `After` 排程觸發 walk／attack／stop，播放／停止音訊，事件 `step`／`hit` 驅動 Console 記錄與音效。

### Runtime、匯出與範例專案

- **Editor／Runtime 拆分**：
  - 新增 `runtime/main.cpp` 獨立執行檔 `Runtime`，不啟用 ImGui／編輯器，直接載入指定場景並執行物理、Lua、動畫、音訊與 2D 繪製。
  - 支援命令列：`--scene <path>`、`--frames N`、`--title <text>`、`--width/--height`；Runtime 內 `Esc` 離開、`Space`／`P` 暫停。
  - Sandbox 也接受 `--scene`、`--frames`、`--export <dir>`、`--title`。
  - Runtime 視窗縮放時自動更新主相機投影比例；`ResolveAssetPath` 會從執行檔目錄與其 `assets/` 尋找資產，可從任意工作目錄啟動。
- **遊戲匯出**：
  - File > Export Game... 可把目前場景序列化為 `scene.json`，連同 `Runtime` 執行檔、`assets/` 與 `export-info.json` 輸出到指定資料夾。
  - 之後直接執行 `<資料夾>/Runtime --scene scene.json`（或置於資料夾內直接 `./Runtime`）即可不開編輯器執行遊戲。
- **Dino Runner 範例專案（M31）**：
  - 場景 `engine/scenes/dino_runner.json` 與腳本 `engine/assets/scripts/dino_runner.lua`。
  - 完整 2D 跑酷示範：像素風恐龍 spritesheet、仙人掌／翼龍障礙物池、夕陽背景與地面、Canvas HUD 分數／最佳成績／提示／Restart 按鈕與跳躍／得分／撞擊音效。
  - Play 後 `Up`／`W` 跳躍、`Down`／`S` 蹲下閃避高空翼龍、`R` 或點擊 `Restart` 重開；分數隨時間增加，每隔 100 分播放得分音效；撞到障礙物切換 `Hit` 動畫並進入 Game Over；重開會重設位置／縮放／分數／障礙物池。
  - Sandbox 的 `Demos > Dino Runner Demo (M31)` 可一鍵載入。
  - 可獨立攜出的範例專案位於 `engine/examples/dino_runner/`（含 `scenes/`、`assets/` 與執行說明），可用 `./build/bin/Runtime --scene examples/dino_runner/scenes/dino_runner.json` 或進入該資料夾以相對路徑執行。
- **其他示範場景**：
  - **HUD／Canvas Demo (M29)**：分數、血量文字／血條與 Heal／Damage 按鈕。
  - **Animation, State Machine & Audio Demo (M30)**：動畫事件、狀態機轉移與音訊控制。
  - **Collision + Entity API Demo**：一鍵建立地面、綠色 Trigger 區、Bonus 與兩顆 Crate；CrateA 落地觸發 `OnCollision*` 並壓扁，Play 時 CrateB 進入 Trigger 後以 `FindEntity+Destroy` 移除 Bonus、Destroy 自己並 `Spawn` 一個 `SpawnedByLua` 標記 Entity。
  - **Physics & Scripting API Demo (M28)**：建立圓形球 BallA／BallB、穿過地面的 Ghost（layer/mask）、Enemy 標籤與 `physics_api_demo.lua`；Play 時 Console 可看到 Raycast／Overlap、Listen／Emit、After、`GetVelocity`／`ApplyImpulse`／`ApplyForce`／`SetGravityScale` 與 `OnDestroy` 記錄。
- **可操作角色範例**：`assets/scripts/player_controller.lua` 示範以 A/D 或左右方向鍵移動，自動在 Idle／Walk 片段間切換、起步播放音效；手動建立 Player Entity 並掛上 ScriptComponent 即可在 Sandbox 或匯出的 Runtime 操作。
- **保留的示範資產與腳本**：`textures/hero_sheet.png`、`textures/tileset.png`、`scripts/player_controller.lua`、`scripts/spinner.lua`、`sounds/click.wav` 保留在 `assets/`，可手動加入 Entity 後使用。
- **Tilemap**：
  - `Tilemap` 元件保存尺寸、tile 大小、atlas 與每格圖磚索引。
  - Tools 視窗 Tilemap 分頁提供圖磚調色盤與地圖筆刷（左鍵／拖曳繪製、右鍵擦除、Clear／Fill）；Play 模式由 `PhysicsSystem` 為非空格建立 Box2D 靜態碰撞。

## 操作說明

### Scene Viewport 與 Gizmo

- 在視口內滾動滑鼠滾輪縮放畫面（`0.1`～`20` 倍）；滑鼠在面板上時不會觸發。
- 滑鼠中鍵拖曳平移；`R` 或 View > Reset View 重設視角（位置／旋轉歸零、縮放 1.0）。
- 已停用 Q／E 旋轉避免視角意外傾斜，且不提供 WASD 平移。
- 工具列可切換 Move／Rotate／Scale Gizmo、Grid 與 Snap；選取有 SpriteRenderer 的實體會顯示外框，拖曳 Gizmo 直接修改 Transform 並與 Inspector 同步（支援父節點座標換算與吸附）。

### 快捷鍵一覽

| 快捷鍵 | 功能 |
|---|---|
| `Ctrl+N` / `Ctrl+O` / `Ctrl+S` / `Ctrl+Shift+S` | 新場景／開啟／儲存／另存 |
| `Ctrl+Z` / `Ctrl+Y` / `Ctrl+Shift+Z` | Undo／Redo |
| `Ctrl+C` / `Ctrl+V` / `Ctrl+D` | 複製 Entity／貼上為子 Entity／Duplicate |
| `F5` / `F9` | 手動存讀場景（含動畫） |
| `F11` | 切換全螢幕 |
| `P` | 播放音效 `sounds/click.wav` |
| `R` | 重設 Scene Viewport 視角（Dino Runner 中為重新開始） |
| `Space` | Scene Viewport 有焦點時切換 Pause／Resume（Runtime 同） |
| `Esc` | 關閉視窗／離開 Runtime |

### 預設啟動與執行期行為

- 啟動標題 `Sandbox - M31`，1280×720，OpenGL 4.5 core context。
- 預設空白場景只建立 `Camera`（與 `AudioListener`）。
- 空白場景按工具列 `Sprite` 使用 `textures/checker.png`（經 `ResourceManager` 載入／快取）。
- 每秒 log 一次 quad 數、draw call、vertex 數與 FPS。
- 啟動 log 顯示載入的貼圖快取統計；關閉時顯示 release 前後 Handle 有效性。
- 鍵盤、滑鼠按鍵、滾輪、視窗縮放皆印出事件 log；滑鼠移動為 Trace 等級。

## 測試範圍

執行方式：

```bash
cd engine
source ../_toolchain/env.sh
ctest --test-dir build --output-on-failure
```

| 測試 | 驗證重點 |
|---|---|
| `EngineTests` | EventDispatcher 型別分派與 `handled`、LayerStack 排序／攔截／Detach、無視窗時 Input 安全預設值 |
| `RendererTests` | `BufferLayout` stride／offset／型別大小、`OrthographicCamera` 投影／縮放／位置換算 |
| `SceneTests` | Entity 元件增刪查、`TransformSystem` 矩陣組合、`CameraSystem` 主相機選擇、UUID 格式 |
| `ResourceTests` | 同 key 去重、load／hit 統計、Release 後 Handle 失效與重新載入 |
| `SceneSerializerTests` | JSON round-trip（UUID、Transform、Sprite、Camera、Rigidbody2D／BoxCollider2D、Script）與錯誤檔案處理 |
| `PhysicsTests` | 靜態地面、動態剛體落下、圓形碰撞器、碰撞圖層遮罩、Raycast／Overlap、world 初始化／釋放 |
| `ScriptTests` | Lua 腳本載入、OnUpdate 修改 Transform、刪除 Entity 後釋放腳本 |
| `GizmoTests` | Snap、Gizmo 命中測試、移動／旋轉／縮放拖曳（含父矩陣換算）、相機平移 |
| `EditorHistoryTests` | Undo／Redo 堆疊上限、分支清除、場景快照字串序列化 |
| `PrefabTests` | Prefab 儲存、實例化 UUID 隔離、元件／階層複製、更新重載、快照 round-trip、Entity Duplicate 與 Copy／Paste |
| `AnimationTilemapTests` | frame UV、動畫播放／循環／暫停、場景序列化、動畫事件／狀態機、UI 版面／按鈕點擊、tile 碰撞 |
| `AudioRuntimeTests` | 音訊元件序列化、無音訊裝置時音訊控制 API 的安全行為、物理除錯形狀輸出 |
| `ExportTests` | 命令列解析、資產收集、匯出流程 |
| `ScriptApiTests` | Lua 輸入 API、PlaySound／PlayAnimation、按鍵名稱對應 |
| `CollisionScriptTests` | 碰撞 Enter／Stay／Exit、感測器 Trigger 回呼、Lua FindEntity／Spawn／Destroy／SetTag／HasComponent／GetScale／SetVelocity、示範腳本與 IsTrigger 序列化、M28 物理 API／After／Listen＋Emit／FindEntitiesByTag／OnDestroy／熱重載 |
| `ImportTests` | 圖片匯入 textures/、同名自動編號、非法路徑拒絕、資產重新命名／複製／移動／刪除與 UI scale |
| `DinoTests` | 載入 `scenes/dino_runner.json` 與 `dino_runner.lua`；場景／HUD／按鈕、Dino 素材與範例專案檔案存在；Play 時分數與 Run 動畫、撞擊 Game Over／Hit／最佳成績；點擊 Canvas Restart 重設分數／位置／縮放／動畫 |

## 里程碑與驗收

目前進度：**M31** 已完成。完整設計與規劃見 [`專案架構.md`](專案架構.md)。

| 里程碑 | 主題 | 驗收重點／測試 |
|---|---|---|
| M17 | 階層與元件 | `+ Add Entity` 自動附加 Transform；Hierarchy 樹狀 Parent 與拖曳重新掛載（含循環檢查）；Inspector Add／Remove Component；序列化保留 parent UUID；`OrbitChild`／`OrbitParent` 示範 |
| M18 | 2D 編輯器介面 | 選單列與工具列、Play／Pause／Stop 快照還原、Assets 與 Console 面板；`Sandbox` 純 2D |
| M19 | Gizmo 與視口 | 格線與 Snap、選取外框、Move／Rotate／Scale Gizmo、父節點座標換算與吸附；中鍵平移、不綁 WASD；`GizmoTests` |
| M20 | Undo／Redo 與多場景 | 快照式 Undo／Redo；New／Open／Save As／Reload、Recent Scenes 與未存變更標記；`EditorHistoryTests` |
| M21 | Prefab | Entity 子樹存成 JSON、重複實例化（新 UUID、保留元件與父子關係）、重載更新；Assets Prefabs 群組與預覽；`PrefabTests` |
| M22 | 動畫與 Tilemap | `AnimationSystem` 多片段循環／非循環／暫停、Animation 分頁即時預覽；Tilemap 調色盤／筆刷／Undo／Box2D tile 碰撞；`AnimationTilemapTests` |
| M23 | 音訊與執行期體驗 | `AudioSource`／`AudioListener`、Play 物理除錯框、Console 等級／關鍵字過濾、Space 暫停；`AudioRuntimeTests` |
| M24 | Editor／Runtime 拆分與匯出 | `Runtime` 與 Sandbox 命令列參數；`GameExporter` 匯出 Runtime／scene.json／assets／export-info.json；`ExportTests` |
| M25 | 遊戲性延伸 | Lua Input／PlayAnimation／PlaySound、可操作 Player、Runtime 視窗縮放不變形與可攜路徑；`ScriptApiTests` |
| M26 | 碰撞、全螢幕與匯入 | 碰撞／Trigger 回呼、Lua FindEntity／Spawn／Destroy 等實體 API、F11 全螢幕等比縮放、Import Image；`CollisionScriptTests`、`ImportTests` |
| M27 | 編輯器可靠性 | 未存確認與快捷鍵、Entity 複製／貼上／重製、Assets 搜尋與檔案管理、通用匯入、版面持久化 `editor-layout.ini`（已列入 `.gitignore`）、View > Reset Layout |
| M28 | 物理與腳本 API | `CircleCollider2D` 與 Layer／Mask、`PhysicsSystem::Raycast`／`OverlapCircle`；Lua OnDestroy／After／Listen／Emit／FindEntitiesByTag／物理 API；Play 中腳本熱重載；`PhysicsTests`、`PrefabTests`、`CollisionScriptTests` |
| M29 | 文字與 HUD／UI | `Canvas`／`UIRect`／`TextComponent`／`UIButton`、`UISystem` 排版與 hit-test、世界／Canvas 文字繪製、Inspector／序列化／Prefab 支援、Lua SetText／GetText／WasButtonClicked、HUD Demo；`AnimationTilemapTests` |
| M30 | 動畫事件、狀態機與音訊控制 | 動畫事件 `OnAnimationEvent`、Animator 狀態機轉移、`SetAnimationTrigger`／`GetAnimationClip`／`PlayClip`；音訊暫停／繼續／停止／音量／查詢 API；Runtime 與 Sandbox UI／文字繪製更新；`AnimationTilemapTests`、`AudioRuntimeTests`、`ScriptApiTests` |
| M31 | Dino Runner 與路徑欄位 | Canvas HUD 座標換算修正；Inspector／Tilemap／Sandbox／匯出對話框統一 `AssetPathField`（輸入＋Assets 拖放＋Browse 瀏覽器）；Dino Runner 場景與可攜範例專案可由 Sandbox Demo 載入並以 Runtime 執行；跳躍／得分／撞擊／Game Over／Restart 流程由 `DinoTests` 驗證 |

## 已知限制

以下為目前尚未處理、留待未來里程碑的項目：

- 渲染後端只有 OpenGL 4.5 core；`GlLoader` 是內建 glad 等價實作，尚未換成預生成的 glad。
- 批次渲染以單一 shader、`sampler2D u_Textures[16]` 陣列完成；超過 16 張貼圖或 10,000 quad 會自動 flush，尚未做跨批次排序。
- `SpriteRenderSystem` 每幀依 `Transform.Position.z` 排序（10k 規模可接受）。
- `Handle<T>` 不支援參考計數自動卸載：`Release` 會讓所有副本失效，資源在所有 Handle 副本解構後才真正釋放；快取為單執行緒。
- AI／行為由 Lua 腳本與 Entity API 組成，尚無行為樹／狀態機；Parent／Child 重新掛載時不會保持原本的世界座標。
- 事件目前即時派發，尚未做每幀事件佇列；`Input` 只提供 polling，沒有 pressed／released 邊緣查詢。
- 尚未實作文字輸入（char callback）。
- 引擎與編輯器目前專注 2D；3D 模組已移除（`Renderer3D`、`Mesh`、`OpenGLMesh`、`PerspectiveCamera`、`ModelLoader`、`MeshRenderSystem3D`、`MeshRenderer3D`、`Rotation3D`、3D 資源與 `ModelTests` 已清除）。

## 目錄結構

```text
03/
├─ README.md            # 本檔
├─ 專案架構.md          # 架構設計與里程碑
├─ run-sandbox.ps1      # Windows PowerShell 啟動 Sandbox 的輔助腳本
├─ _toolchain/          # 免安裝工具鏈（.deb 解壓）
│  ├─ env.sh            # 載入環境（PATH / CPATH / LIBRARY_PATH / LD_LIBRARY_PATH）
│  ├─ bin/              # g++ 13.3、ninja 1.12.1
│  ├─ cmake/            # CMake 3.31.6
│  ├─ debs/             # 工具鏈與執行期 .deb 原始套件
│  └─ root/             # 解壓後的系統標頭與函式庫
└─ engine/              # 引擎專案
   ├─ CMakeLists.txt
   ├─ cmake/            # 編譯警告設定
   ├─ assets/           # shaders/、textures/、sounds/、scripts/、fonts/（含 Dino 素材與 dino_runner.lua）
   ├─ scenes/           # dino_runner.json（Dino Runner 場景）
   ├─ examples/         # dino_runner/ 可獨立攜出的範例專案（scenes + assets + README）
   ├─ third_party/      # stb_image.h、stb_truetype.h
   ├─ tools/            # 產生測試貼圖與 Dino 素材／音效的腳本（make_dino_assets.py）
   ├─ engine/           # Engine 靜態庫（include=公開標頭，src=實作）
   │  ├─ include/engine/
   │  │  ├─ events/     # Event、EventDispatcher、各類事件
   │  │  ├─ audio/      # AudioEngine
   │  │  ├─ editor/     # 編輯器面板與工具
   │  │  ├─ imgui/      # ImGuiLayer
   │  │  ├─ renderer/   # GraphicsContext、Buffer、Shader、Texture、Framebuffer、Renderer2D、Camera、Font、TextRenderer
   │  │  ├─ resource/   # Handle、ResourceCache、ResourceManager
   │  │  ├─ scene/      # Scene、Entity、Components、SceneSerializer、systems/（含 Physics、Script、Animation、Audio、UI）
   │  │  └─ *.h         # Application、Layer、LayerStack、Input、Window、FileSystem、UUID
   │  └─ src/
   │     ├─ application/ # Application、LayerStack、EntryPoint
   │     ├─ audio/       # AudioEngine、miniaudio implementation
   │     ├─ core/        # Log、UUID、CommandLine
   │     ├─ editor/      # 各編輯器面板、Gizmo、Prefab、GameExporter、EditorHistory
   │     ├─ imgui/       # ImGuiLayer
   │     ├─ platform/    # GlfwWindow、Input、FileSystem
   │     ├─ renderer/    # Renderer2D、CameraController、Font、TextRenderer、opengl/
   │     ├─ resource/    # ResourceManager
   │     └─ scene/       # Scene、SceneSerializer、systems/
   ├─ sandbox/          # Sandbox 執行檔（定義 CreateApplication）
   ├─ runtime/          # Runtime 獨立執行檔
   └─ tests/            # EngineTests、RendererTests、SceneTests、ResourceTests、SceneSerializerTests、PhysicsTests、ScriptTests 等
```
