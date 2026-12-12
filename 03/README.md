# 作業03:C++ 遊戲引擎基礎架構

規劃與設計筆記見 [`專案架構.md`](專案架構.md)。目前完成 **M15 3D 模型與材質**。

## 目前的完成項目

| 模組 | 檔案 | 內容 |
|---|---|---|
| 專案骨架 | `engine/` | 頂層 CMakeLists、`cmake/CompilerWarnings.cmake`、`engine/`(靜態庫 Engine)、`sandbox/`(執行檔 Sandbox)、`tests/`(EngineTests) |
| Core | `engine/include/engine/Types.h` | `Scope<T>`/`Ref<T>` 工廠函式、固定寬度整數別名 |
| Core | `engine/include/engine/Log.h` + `src/core/Log.cpp` | 包裝 spdlog,ENGINE(核心)/APP(應用)雙 logger,Trace~Critical |
| Core | `engine/include/engine/Assert.h` | `ENGINE_ASSERT(cond, msg)`,Debug 中斷,Release 編譯消失 |
| Core | `engine/include/engine/Timer.h` | `steady_clock` 計時,`Tick()` 回傳 deltaTime |
| Platform | `engine/include/engine/Window.h` + `src/platform/GlfwWindow.{h,cpp}` | Window 抽象 + GLFW 實作,OpenGL 4.5 core context,註冊視窗/鍵盤/滑鼠 callback |
| Platform | `engine/include/engine/Input.h` + `src/platform/Input.cpp` | `IsKeyDown`、`IsMouseButtonDown`、`MousePosition`(GLM `vec2`) |
| Platform | `engine/include/engine/FileSystem.h` + `src/platform/FileSystem.cpp` | 文字/二進位讀檔、寫入文字檔、`assets/` 路徑解析 |
| Event | `engine/include/engine/events/*.h` | `Event`、`EventDispatcher`、Window/Key/Mouse 事件、分類旗標與 `handled` |
| Layer | `engine/include/engine/Layer.h`、`LayerStack.h` + `src/application/LayerStack.cpp` | Layer 生命週期、Layer/Overlay 排序、由上而下派發 |
| Application | `engine/include/engine/Application.h` + `src/application/{Application,EntryPoint}.cpp` | 主迴圈(固定步長 1/60)、事件分發、`CreateApplication()` 入口 |
| Renderer | `engine/include/engine/renderer/*.h` | `GraphicsContext`、`BufferLayout`、`VertexBuffer`/`IndexBuffer`/`VertexArray`、`Shader`、`Texture2D`、`Framebuffer`、`RenderCommand` |
| Renderer | `src/renderer/opengl/*` | OpenGL 4.5 後端;`GlLoader` 以 `glfwGetProcAddress` 載入函式 |
| Renderer | `src/renderer/stb_image_impl.cpp` + `third_party/stb_image.h` | PNG/JPEG/BMP 解碼 |
| Renderer2D | `engine/include/engine/renderer/Renderer2D.h` + `src/renderer/Renderer2D.cpp` | 批次渲染:單次 flush 最多 10,000 quad、16 個貼圖 slot;統計 draw call/quad/vertex |
| Camera | `engine/include/engine/renderer/OrthographicCamera.h`、`CameraController.h` | 正交投影(位置/旋轉/縮放)、WASD 平移、Q/E 旋轉、滾輪縮放 |
| Scene | `engine/include/engine/scene/Scene.h`、`Entity.h`、`Components.h` | EnTT registry;`CreateEntity`/`DestroyEntity`;Tag、ID、Transform、SpriteRenderer、CameraComponent |
| Systems | `engine/include/engine/scene/systems/*.h` | `TransformSystem`(計算矩陣)、`SpriteRenderSystem`(依 z 排序繪製)、`CameraSystem`(取得主相機)、`PhysicsSystem`(Box2D 模擬) |
| Resource | `engine/include/engine/resource/*.h` + `src/resource/ResourceManager.cpp` | `Handle<T>`、`ResourceCache<T>`(key 去重、load/hit 統計);`ResourceManager` 管理貼圖與著色器 |
| Serialization | `engine/include/engine/scene/SceneSerializer.h` + `src/scene/SceneSerializer.cpp` | JSON 存讀 Tag/ID/Transform/Sprite(貼圖路徑)/Camera;`FileSystem::WriteTextFile` |
| Core | `engine/include/engine/UUID.h` + `src/core/UUID.cpp` | Entity 用的 64-bit 隨機 ID,支援字串轉換 |
| UI | `engine/include/engine/imgui/ImGuiLayer.h` + `src/imgui/ImGuiLayer.cpp` | ImGui overlay、GLFW/OpenGL3 backends、`OnImGuiRender` 呼叫與事件擷取 |
| Editor | `engine/include/engine/editor/SceneHierarchyPanel.h` + `src/editor/SceneHierarchyPanel.cpp` | Hierarchy 列表/過濾、Inspector 元件編輯、刪除 Entity |
| Scripting | `engine/include/engine/scene/systems/ScriptSystem.h` + `src/scene/systems/ScriptSystem.cpp` | Lua 5.4 行為腳本、`OnCreate`/`OnUpdate`、Transform API |
| Text | `engine/include/engine/renderer/Font.h`、`TextRenderer.h` + `src/renderer/Font.cpp`、`TextRenderer.cpp` | stb_truetype 字型 atlas、世界座標文字繪製 |
| 3D | `engine/include/engine/renderer/PerspectiveCamera.h`、`Mesh.h`、`Renderer3D.h` + `src/renderer/Renderer3D.cpp`、`src/renderer/opengl/OpenGLMesh.cpp` | 透視相機、網格、方向光、albedo 貼圖 |
| Model | `engine/include/engine/renderer/ModelLoader.h` + `src/renderer/ModelLoader.cpp` | OBJ 解析、三角化、負索引、缺法線補齊 |
| Audio | `engine/include/engine/audio/AudioEngine.h` + `src/audio/AudioEngine.cpp` | miniaudio 播放、`SoundHandle`、主音量、loop、active sound 管理 |
| Physics | `engine/include/engine/scene/systems/PhysicsSystem.h` + `src/scene/systems/PhysicsSystem.cpp` | Box2D world、Rigidbody2D/BoxCollider2D、固定步長模擬與 Transform 同步 |
| Assets | `assets/shaders/quad.{vert,frag}`、`assets/shaders/quad-batch.{vert,frag}`、`assets/textures/checker.png`、`assets/sounds/click.wav` | 四邊形/批次著色器、棋盤貼圖、UI 音效 |

第三方庫(spdlog / GLFW / GLM / EnTT / nlohmann_json / ImGui / miniaudio / Box2D / Lua 5.4)以 CMake FetchContent 於 configure 時抓取;stb_image、stb_truetype 為 `third_party/` 單檔程式庫。

## 工具鏈(免安裝、無 sudo)

`_toolchain/` 內含 g++ 13.3、CMake 3.31、Ninja 1.12 及 X11/GL 開發標頭(皆由 .deb 解壓到 `_toolchain/root/`)。使用前先載入環境:

```bash
source _toolchain/env.sh
```

注意:`env.sh` 結尾會 unset ROOT,若要在同一 shell 反覆使用,每次執行指令前重新 source 即可。

## 建置

### Debug / Release

```bash
cd engine
source ../_toolchain/env.sh

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DENGINE_WITH_ASAN=OFF \
  -DGLFW_BUILD_WAYLAND=OFF \
  -DCMAKE_INCLUDE_PATH="/absolute/path/to/_toolchain/root/usr/include;/absolute/path/to/_toolchain/root/usr/include/x86_64-linux-gnu" \
  -DCMAKE_LIBRARY_PATH="/absolute/path/to/_toolchain/root/usr/lib/x86_64-linux-gnu;/absolute/path/to/_toolchain/root/usr/lib/gcc/x86_64-linux-gnu/13"

cmake --build build
```

- Debug 想開 AddressSanitizer 時把 `-DENGINE_WITH_ASAN=OFF` 改成 `ON`。

- output 在 `engine/build/bin/`(`Sandbox`、`EngineTests`、`libEngine.a`、`libglfw3.a`)。
- configure 失敗常見原因:忘了先 `source ../_toolchain/env.sh`(找不到編譯器),或 `CMAKE_INCLUDE_PATH` 未指向 `_toolchain/root`(GLFW 找不到 X11)。
- Release 用 `-DCMAKE_BUILD_TYPE=Release`;需要保留符號與 ASan 時可用 RelWithDebInfo + `-DENGINE_WITH_ASAN=ON`。
- 不需要測試時可加 `-DENGINE_BUILD_TESTS=OFF`。

### 測試

```bash
ctest --test-dir build --output-on-failure
```

`EngineTests` 驗證 EventDispatcher 的型別分派與 `handled`、LayerStack 的排序/攔截/Detach,以及無視窗時 Input 的安全預設值。`RendererTests` 驗證 `BufferLayout` 的 stride/offset 與資料型別大小,以及 `OrthographicCamera`、`PerspectiveCamera` 的投影、縮放、fov/aspect 與位置換算。`SceneTests` 驗證 Entity 元件的增刪查、`TransformSystem` 的矩陣組合、`CameraSystem` 的主相機選擇與 UUID 格式。`ResourceTests` 驗證同 key 去重、load/hit 統計、Release 後所有 Handle 失效與重新載入。`SceneSerializerTests` 驗證 JSON round-trip(UUID、Transform、Sprite、Camera、Rigidbody2D/BoxCollider2D、Script)與錯誤檔案的處理。`ModelTests` 驗證 OBJ 三角化、UV、負索引、缺法線與缺檔處理。`PhysicsTests` 驗證靜態地面、動態剛體落下與 world 初始化/釋放。`ScriptTests` 驗證 Lua 腳本載入、OnUpdate 修改 Transform、刪除 Entity 後釋放腳本。

## 執行

直接開視窗:

```bash
./build/bin/Sandbox
```

- 標題 `Sandbox - M11`,1280x720,OpenGL 4.5 core context。
- 場景先渲染到 1280x720 的離屏 Framebuffer,再由 ImGui **Scene Viewport** 顯示;視窗縮放時 Framebuffer 同步重建。
- **Debug** 面板顯示 Entity/Quad/Draw call/Vertex/FPS、貼圖與 shader 的 load/hit 統計、Framebuffer 尺寸、相機位置、音訊狀態與主音量,並提供 Save/Load、Play Click 按鈕與 VSync 開關。
- **Hierarchy** 列出場景實體(可過濾、可隱藏 10,000 個背景 Sprite);**Inspector** 編輯選取實體的 Tag、Transform、Sprite、Camera、Rigidbody2D、BoxCollider2D,並可刪除實體。
- 音訊由 miniaudio 播放 `sounds/click.wav`;`P` 鍵或 Debug 面板按鈕可播放。
- 場景以 EnTT Entity 建立:100×100 共 10,000 個背景 Sprite、12 個環繞/脈動 Sprite,以及 18 個受重力影響並堆疊在靜態地面上的物理方塊;相機也是場景中的 Entity。
- 所有 Sprite 共用同一張由 `ResourceManager` 載入的 `textures/checker.png`(重複要求命中快取),以 tint 顏色與 tiling 區分。
- 操作:`WASD` 平移、`Q/E` 旋轉、滑鼠滾輪縮放;`F5` 將場景存成 `scene.json`,`F9` 重新載入並繼續播放動畫,`P` 播放音效。滑鼠在 ImGui 面板上時不會同時控制相機。Lua 腳本 `assets/scripts/spinner.lua` 會驅動 `LuaSpinner` 實體漂浮與旋轉。
- 每秒 log 一次 quad 數、draw call、vertex 數與 fps。
- 啟動 log 會顯示貼圖 id、`same handle=true`、`textures 1 load(s) / 1 hit(s)`;關閉時顯示 release 前後 Handle 的有效性。
- 鍵盤、滑鼠按鍵、滾輪、視窗縮放都會印出事件 log;滑鼠移動為 Trace 等級。
- `ESC` 或視窗右上角 X 關閉即結束(log 顯示 `Application run loop end` / `Engine shutdown`,exit 0)。
- `EscapeWatchLayer` 用來驗證 `handled`:正常情況下不應看到 `Escape reached lower layer` 警告。

自動關閉(供驗證/自動化,N 幀後自動 close):

```bash
ENGINE_TEST_FRAMES=15 ./build/bin/Sandbox
```

M15 驗收通過:`ModelLoader::LoadObj` 解析 `assets/models/sphere.obj`(693 頂點/3,840 索引),`Mesh::Create` 上傳 GPU;`Renderer3D` 以 `basic3d` shader 取樣 checker albedo,球體貼圖與方向光正常。Debug 面板顯示 `3D: 3 mesh(es) | 3 draw call(s)`;ModelTests 與 RendererTests 通過,8/8 測試通過,Sandbox exit 0。

> 備註:本次環境的 WSL 9p/OneDrive I/O 使獨立 Debug configure 停滯,未完成 Debug 實測;Release 已完整驗證,Debug 建置指令相同。

## 目前已知限制(未來里程碑處理)

- 渲染後端目前只有 OpenGL 4.5 core;`GlLoader` 是內建的 glad 等價實作,尚未換成預生成的 glad。
- M4 的批次以單一 shader、`sampler2D u_Textures[16]` 陣列完成;超過 16 張貼圖或 10,000 quad 會自動 flush(尚未做跨批次排序)。
- M5 的 `SpriteRenderSystem` 每幀依 `Transform.Position.z` 排序(10k 規模可接受),尚無 Parent/Child 階層。
- M6 的 Handle 不支援參考計數自動卸載:`Release` 會讓所有副本失效,資源在所有 Handle 副本解構後才真正釋放;快取為單執行緒。
- M7 只序列化資料元件,不保存 Parent/Child、執行期動畫狀態與非快取來源的貼圖;相機 controller 的縮放由相機邊界推回。
- 事件目前即時派發,尚未做每幀事件佇列;`Input` 只提供 polling,沒有 pressed/released 邊緣查詢。
- 尚未實作文字輸入(char callback)。

## 目錄結構

```
03/
├─ README.md            # 本檔
├─ 專案架構.md          # 架構設計與里程碑
├─ _toolchain/          # 免安裝工具鏈(.deb 解壓)
│  ├─ env.sh            # 載入環境(PATH / CPATH / LIBRARY_PATH)
│  ├─ bin/              # g++ wrapper、ninja
│  ├─ cmake/            # CMake 3.31
│  └─ root/             # 解壓後的系統標頭與函式庫
└─ engine/              # 引擎專案
   ├─ CMakeLists.txt
   ├─ cmake/            # 編譯警告設定
   ├─ assets/           # shaders/、textures/、sounds/、scripts/、fonts/、models/
   ├─ third_party/      # stb_image.h
   ├─ tools/            # 產生測試貼圖的腳本
   ├─ engine/           # Engine 靜態庫(include=公開標頭, src=實作)
   │  ├─ include/engine/
   │  │  ├─ events/     # Event、EventDispatcher、各類事件
   │  │  ├─ audio/      # AudioEngine
   │  │  ├─ editor/     # SceneHierarchyPanel
   │  │  ├─ imgui/      # ImGuiLayer
   │  │  ├─ renderer/   # GraphicsContext、Buffer、Shader、Texture、Framebuffer、Renderer2D、Camera
   │  │  ├─ resource/   # Handle、ResourceCache、ResourceManager
   │  │  ├─ scene/      # Scene、Entity、Components、SceneSerializer、systems/(含 Physics、Script)
   │  │  └─ *.h         # Application、Layer、LayerStack、Input、Window、FileSystem、UUID
   │  └─ src/
   │     ├─ application/ # Application、LayerStack、EntryPoint
   │     ├─ audio/       # AudioEngine、miniaudio implementation
   │     ├─ core/        # Log、UUID
   │     ├─ editor/      # SceneHierarchyPanel
   │     ├─ imgui/       # ImGuiLayer
   │     ├─ platform/    # GlfwWindow、Input、FileSystem
   │     ├─ renderer/    # Renderer2D、CameraController、opengl/(GlLoader、OpenGL* 含 Framebuffer)
   │     ├─ resource/    # ResourceManager
   │     └─ scene/       # Scene、SceneSerializer、systems/(Transform、SpriteRender、Camera、Physics、Script)
   ├─ sandbox/          # Sandbox 執行檔(定義 CreateApplication)
   └─ tests/            # EngineTests、RendererTests、SceneTests、ResourceTests、SceneSerializerTests、PhysicsTests、ScriptTests、ModelTests
```
