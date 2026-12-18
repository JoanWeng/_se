# 作業03:C++ 遊戲引擎基礎架構

規劃與設計筆記見 [`專案架構.md`](專案架構.md)。目前完成 **M31 Dino Runner 範例專案 / 編輯器路徑欄位整合**,並包含 **M30 動畫與音訊 / M29 文字與 HUD(UI)**(2D-only,已清除 3D 模組)。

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
| Camera | `engine/include/engine/renderer/OrthographicCamera.h`、`CameraController.h` | 正交投影(位置/旋轉/縮放)、Q/E 旋轉、滾輪縮放、中鍵拖曳平移 |
| Scene | `engine/include/engine/scene/Scene.h`、`Entity.h`、`Components.h` | EnTT registry;`CreateEntity`/`DestroyEntity`;Tag、ID、Transform、SpriteRenderer、CameraComponent、Rigidbody2D、BoxCollider2D、CircleCollider2D、ScriptComponent、Parent(階層) |
| Systems | `engine/include/engine/scene/systems/*.h` | `TransformSystem`(計算含父子階層的世界矩陣)、`SpriteRenderSystem`(依 z 排序繪製)、`CameraSystem`、`PhysicsSystem`、`ScriptSystem` |
| Resource | `engine/include/engine/resource/*.h` + `src/resource/ResourceManager.cpp` | `Handle<T>`、`ResourceCache<T>`(key 去重、load/hit 統計);`ResourceManager` 管理貼圖與著色器 |
| Serialization | `engine/include/engine/scene/SceneSerializer.h` + `src/scene/SceneSerializer.cpp` | JSON 存讀 Tag/ID/Transform/Parent/Sprite/Camera/物理/腳本元件;`FileSystem::WriteTextFile` |
| Core | `engine/include/engine/UUID.h` + `src/core/UUID.cpp` | Entity 用的 64-bit 隨機 ID,支援字串轉換 |
| UI | `engine/include/engine/imgui/ImGuiLayer.h` + `src/imgui/ImGuiLayer.cpp` | ImGui overlay、GLFW/OpenGL3 backends、`OnImGuiRender` 呼叫與事件擷取 |
| Editor | `engine/include/engine/editor/*.h` + `src/editor/*.cpp` | 選單列/工具列、Play/Pause/Stop、Hierarchy/Inspector、Assets、Console 面板、Gizmo、Undo/Redo 歷史、多場景管理、Prefab、Sprite 動畫、Tilemap、遊戲音訊、物理除錯繪製,可獨立執行的 Runtime 遊戲匯出、Lua 輸入/音效/動畫/實體/物理 API、碰撞與 Trigger 回呼、全螢幕等比縮放、圖片/通用資產匯入、資產搜尋/改名/移動/複製/刪除、Entity 複製貼上與未存提示 |
| Scripting | `engine/include/engine/scene/systems/ScriptSystem.h` + `src/scene/systems/ScriptSystem.cpp` | Lua 5.4 行為腳本、`OnCreate`/`OnUpdate`/`OnDestroy`/`OnCollision*`/`OnTrigger*`、熱重載、計時器/事件、Transform/輸入/音效/動畫/實體/物理查詢 API |
| Text | `engine/include/engine/renderer/Font.h`、`TextRenderer.h` + `src/renderer/Font.cpp`、`TextRenderer.cpp` | stb_truetype 字型 atlas、世界座標文字繪製 |
| Audio | `engine/include/engine/audio/AudioEngine.h` + `src/audio/AudioEngine.cpp` | miniaudio 播放、`SoundHandle`、主音量、loop、active sound 管理 |
| Physics | `engine/include/engine/scene/systems/PhysicsSystem.h` + `src/scene/systems/PhysicsSystem.cpp` | Box2D world、Rigidbody2D、BoxCollider2D/CircleCollider2D、碰撞圖層/遮罩、Raycast/Overlap 查詢、固定步長模擬與 Transform 同步 |
| Assets | `assets/shaders/quad.{vert,frag}`、`assets/shaders/quad-batch.{vert,frag}`、`assets/textures/`、`assets/sounds/click.wav`、`assets/fonts/`、`assets/scripts/` | 四邊形/批次著色器、棋盤貼圖、UI 音效 |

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

`EngineTests` 驗證 EventDispatcher 的型別分派與 `handled`、LayerStack 的排序/攔截/Detach,以及無視窗時 Input 的安全預設值。`RendererTests` 驗證 `BufferLayout` 的 stride/offset 與資料型別大小,以及 `OrthographicCamera` 的投影、縮放與位置換算。`SceneTests` 驗證 Entity 元件的增刪查、`TransformSystem` 的矩陣組合、`CameraSystem` 的主相機選擇與 UUID 格式。`ResourceTests` 驗證同 key 去重、load/hit 統計、Release 後所有 Handle 失效與重新載入。`SceneSerializerTests` 驗證 JSON round-trip(UUID、Transform、Sprite、Camera、Rigidbody2D/BoxCollider2D、Script)與錯誤檔案的處理。`PhysicsTests` 驗證靜態地面、動態剛體落下、圓形碰撞器、碰撞圖層遮罩、Raycast/Overlap 與 world 初始化/釋放。`ScriptTests` 驗證 Lua 腳本載入、OnUpdate 修改 Transform、刪除 Entity 後釋放腳本。`GizmoTests` 驗證 Snap、Gizmo 命中測試、移動/旋轉/縮放拖曳(含父矩陣換算)與相機平移。`EditorHistoryTests` 驗證 Undo/Redo 堆疊上限、分支清除與場景快照字串序列化。`PrefabTests` 驗證 Prefab 儲存、實例化 UUID 隔離、元件/階層複製、更新重載、快照 round-trip,以及 Entity Duplicate 與 Copy/Paste。`AnimationTilemapTests` 驗證 frame UV、動畫播放/循環/暫停、場景序列化、動畫事件/狀態機、UI 版面/按鈕點擊與 tile 碰撞。`AudioRuntimeTests` 驗證音訊元件序列化、音訊控制 API 的無裝置安全行為與物理除錯形狀輸出。`ExportTests` 驗證命令列解析、資產收集與匯出流程。`ScriptApiTests` 驗證 Lua 輸入 API、PlaySound/PlayAnimation 與按鍵名稱對應。`CollisionScriptTests` 驗證實體碰撞 Enter/Stay/Exit、感測器 Trigger 回呼、Lua FindEntity/Spawn/Destroy/SetTag/HasComponent/GetScale/SetVelocity、示範腳本與 IsTrigger 序列化,以及 M28 的 Lua 物理 API、After 計時器、Listen/Emit、FindEntitiesByTag、OnDestroy 與腳本熱重載。`ImportTests` 驗證圖片匯入 textures/、同名自動編號、非法路徑拒絕,以及資產重新命名/複製/移動/刪除與 UI scale。`DinoTests` 載入 `scenes/dino_runner.json` 與 `assets/scripts/dino_runner.lua`,驗證場景/HUD/按鈕、Dino 素材與範例專案檔案存在、Play 時分數與 Run 動畫、撞擊進入 Game Over/Hit 與最佳成績,以及點擊 Canvas Restart 按鈕重設分數、位置、縮放與動畫。

## 執行

直接開視窗:

```bash
./build/bin/Sandbox
```

- 標題 `Sandbox - M31`,1280x720,OpenGL 4.5 core context;`F11` 或 View > Toggle Fullscreen 切換桌面全螢幕。
- 場景先渲染到視窗大小的離屏 Framebuffer,再由 ImGui **Scene Viewport** 顯示;Scene Viewport 固定在左上(不可拖動/縮放),視窗縮放/全螢幕時 Framebuffer 同步重建。
- **Tools** 面板(分頁 Debug / Animation / Tilemap,View 選單可叫出)顯示 Entity/Quad/Draw call/Vertex/FPS、貼圖與 shader 的 load/hit 統計、Framebuffer 尺寸、相機位置、音訊狀態與主音量,並提供 Save/Load、Play Click 按鈕與 VSync 開關。
- **選單列/工具列**:File(New/Open/Recent/Save/Save As/Reload/Import Asset/New Asset Folder/Exit)、Edit(Undo/Redo/Copy/Paste/Duplicate/Delete Entity)、Play、View(面板開關、Tools / Animation Editor、Reset View、Reset Layout、Toggle Fullscreen)、Help;工具列提供快速新增 Empty/Sprite/Camera、Gizmo 模式、Grid/Snap 與目前場景名稱/未存星號/EDIT/PLAY/PAUSED 狀態。
- **視口縮放與視角**:Scene Viewport 固定在左上、不可拖曳/縮放/收合(位置與大小隨 UI scale 等比縮放);在視口內滾動滑鼠滾輪可縮放(滑鼠在面板上時不會觸發),中鍵拖曳平移,`R` 或 View > Reset View 重設視角。相機預設不啟用 Q/E 旋轉,避免視角意外傾斜。
- **Undo/Redo**:`Ctrl+Z` 復原、`Ctrl+Y` 或 `Ctrl+Shift+Z` 重做;涵蓋新增/刪除 Entity、改父節點、Add/Remove Component、Inspector 屬性修改與 Gizmo 拖曳。Play 中停用。
- **場景管理**:Open Scene 對話框列出可開啟的 JSON、Save Scene As 可指定 `scenes/` 下新檔、Recent Scenes 記錄最近 8 個、場景未儲存時標題列顯示 `*`。快捷鍵 `Ctrl+S` 儲存、`Ctrl+Shift+S` 另存、`Ctrl+O` 開啟、`Ctrl+N` 新場景;New/Open/Recent/Reload/Exit 在未儲存時會跳出 Save / Don't Save / Cancel 確認,取消不改變場景。
- **Entity 複製/貼上/重製**:Hierarchy 右鍵或 Edit 選單提供 Copy(`Ctrl+C`)、Paste as Child(`Ctrl+V`)、Duplicate(`Ctrl+D`);整個子樹與所有元件(含 CircleCollider2D、物理圖層、腳本)一併複製,新 Entity 取得新 UUID、腳本執行狀態清空,Duplicate 根位置微移 0.25;可 Undo/Redo。
- **Editor / Runtime 拆分**:新增 `runtime/main.cpp` 獨立執行檔 `Runtime`,不啟用 ImGui/編輯器,直接載入指定場景並執行物理、Lua、動畫、音訊與 2D 繪製。支援命令列:`--scene <path>`、`--frames N`、`--title <text>`、`--width/--height`;Runtime 內 `Esc` 離開、`Space`/`P` 暫停。Sandbox 也接受 `--scene`、`--frames`、`--export <dir>`、`--title`。
- **遊戲匯出**:File > Export Game... 可把目前場景序列化為 `scene.json`,連同 `Runtime` 執行檔、`assets/` 與 `export-info.json` 輸出到指定資料夾;之後直接執行 `<資料夾>/Runtime --scene scene.json`(或置於資料夾內直接 `./Runtime`)即可不開編輯器執行遊戲。
- **碰撞與 Trigger 回呼**:`BoxCollider2D`/`CircleCollider2D` 的 `IsTrigger` 設為 true 時建立 Box2D sensor(不阻擋、只回報);Lua 腳本可實作 `OnCollisionEnter/Stay/Exit(self, other)` 與 `OnTriggerEnter/Stay/Exit(self, other)`。`PhysicsSystem::ConsumeCollisionEvents` 集中處理接觸 Enter/Stay/Exit,`ScriptSystem` 自動派發,Destroy 後會清除殘留接觸記錄。Inspector 提供 Is Trigger 勾選、碰撞圖層(1..8)與可碰撞圖層 mask(L1–L8)設定;序列化與 Prefab 均保留這些欄位。
- **Lua 實體 API**:`FindEntity(name)` 以 Tag 尋找 Entity(找不到回傳 nil)、`FindEntitiesByTag(name)` 回傳 Entity 陣列、`Spawn(name, x, y[, z])` 建立含 Transform 的 Entity、`Destroy(entity)` 延遲安全刪除(同步停止音效、物理 body 與觸發 OnDestroy)、`GetTag`/`SetTag`、`HasComponent(entity, name)`(含 CircleCollider2D)、`GetScale(entity)`、`SetVelocity(entity, vx, vy)`、`GetVelocity`、`ApplyImpulse`、`ApplyForce`、`SetGravityScale`、`Raycast(x1, y1, dx, dy, maxDist[, ignoreEntity[, includeTriggers]])`(回傳 `{entity,x,y,nx,ny,distance,trigger}` 或 nil)、`OverlapCircle(x, y, radius[, includeTriggers])`。`GetPosition/SetPosition` 與 `SetRotation` 會同步更新 Box2D body。
- **Lua 生命週期/事件/熱重載**:腳本可實作 `OnDestroy(self)`;`After(seconds, fn)` 延遲回呼(隨 Owner 銷毀自動清理)、`Listen(event, fn)` + `Emit(event, ...)` 全域事件;Play 中修改 `assets/scripts/*.lua`(mtime 或檔案大小變動)會自動呼叫舊版 OnDestroy、清理其 listener/timer 並重新載入執行新版 OnCreate。
- **物理查詢與圓形碰撞**:`CircleCollider2D`(Radius/Offset/Density/Friction/Restitution/IsTrigger/Layer/Mask)與 BoxCollider2D 共用碰撞圖層規則;`PhysicsSystem::Raycast` 回傳最近命中的 Entity/點/法線/距離,`OverlapCircle` 回傳重疊 Entity;物理除錯繪製以 16 邊形近似圓形。
- **文字與 HUD / UI(M29)**:`Canvas`(參考解析度,預設 1280x720)、`UIRect`(純色矩形)、`TextComponent`(世界文字或 Canvas HUD 文字,支援字型/字級/顏色/左中右對齊)、`UIButton`(Normal/Hover/Pressed/Text 顏色與 Interactable)。Canvas 子孫以左上角為原點的參考像素排版並累積父層位置/縮放;`UISystem` 以正規化指標位置做 hit-test,更新 `Hovered`/`Pressed`/`Clicked`/`ClickCount`,並在 Sprite 之後繪製世界文字與各 Canvas(全螢幕縮放時指標同步換算)。Lua 新增 `SetText`/`GetText`/`WasButtonClicked(label)` 與 `HasComponent(..., "canvas"/"uirect"/"textcomponent"/"uibutton")`;TextComponent 字型由 `ResourceManager::LoadFont` 快取。Inspector/序列化/Prefab 全面支援。Canvas 繪製使用 Y 向上正交投影並把左上原點的 Canvas Y 轉為 `worldTop = height - uiY`(矩形、置中文字與 Canvas 文字一致),修正 HUD Demo 文字/版面上下顛倒的亂碼顯示。
- **示範場景(M29)**:Demos > HUD / Canvas Demo (M29) 建立 Canvas、分數與血量文字、血條與 Heal/Damage 按鈕,`hud_demo.lua` 在 Play 中每 1.5 秒加分、按鈕調整血量並更新文字/血條。
- **統一來源/目的路徑欄位**:新增可重用 `AssetPathField::Draw(label, path, kind, hint)`。所有編輯器路徑欄位皆可直接輸入、從 Assets 面板拖曳資產(或資料夾)到欄位,或按 **Browse...** 開啟內建瀏覽器挑選;瀏覽器支援 Up / Assets Root(或 Project Root)、路徑列 + Go、資料夾/檔案清單、雙擊確認、資材類型過濾、貼圖預覽與 Select/Cancel。已套用至 Inspector 的 Sprite Texture、Script Path、AudioSource Clip、TextComponent Font,以及 Tilemap 貼圖、Sandbox 的 Open Scene、Save Scene As 與 Export Game 輸出資料夾(AssetBrowserPanel 匯入對話框本身已內嵌目錄瀏覽與 Destination 下拉選單)。
- **Dino Runner 範例專案(M31)**:`engine/scenes/dino_runner.json` 與 `engine/assets/scripts/dino_runner.lua` 提供完整 2D 跑酷示範(像素風恐龍 spritesheet、仙人掌/翼龍障礙物池、夕陽背景與地面、Canvas HUD 分數/最佳成績/提示/Restart 按鈕與跳躍/得分/撞擊音效)。Play 後 `Up`/`W` 跳躍、`Down`/`S` 蹲下閃避高空翼龍、`R` 或點擊 `Restart` 重開;分數隨時間增加、每隔 100 分播放得分音效,撞到障礙物切換 `Hit` 動畫並進入 Game Over,重開會重設位置/縮放/分數/障礙物池。Sandbox 的 `Demos > Dino Runner Demo (M31)` 可一鍵載入。可獨立攜出的範例專案位於 `engine/examples/dino_runner/`(含 `scenes/`、`assets/` 與執行說明),可用 `./build/bin/Runtime --scene examples/dino_runner/scenes/dino_runner.json` 或進入該資料夾以相對路徑執行。
- **動畫事件與狀態機(M30)**:`AnimationClip.Events` 定義相對影格事件,抵達時呼叫 Lua `OnAnimationEvent(self, clipName, eventName)`;`Animator.Transitions` 支援 `FromClip`(或 `*`)/`ToClip`/`Trigger`,Lua 以 `SetAnimationTrigger(entity, trigger)` 觸發,Trigger 為空代表非循環片段播畢自動轉移;`PlayAnimation` 走 `AnimationSystem::PlayClip` 並派發第 0 格事件,`GetAnimationClip(entity)` 查詢目前片段。Inspector 提供片段選擇、Play/Pause、逐格前後與事件/轉移數量顯示;Animation Editor 可編輯事件(相對影格+名稱)與轉移(From/To/Trigger)。
- **音訊控制 API(M30)**:`AudioEngine` 新增 `PauseSound`/`ResumeSound`/`IsSoundPlaying`/`SetSoundVolume`/`GetSoundVolume`/`SetSoundLooping`;Lua 新增 `StopSound`/`PauseSound`/`ResumeSound`/`SetSoundVolume`/`IsSoundPlaying`(無音訊裝置時安全回傳 false)。音訊控制 API 與 AudioSource 的 `PlayAudio`/`StopAudio`/`SetAudioVolume`/`IsAudioPlaying` 皆可從 Lua 操作;Inspector AudioSource 提供 Preview/Stop 與即時狀態。
- **示範場景(M30)**:Demos > Animation, State Machine & Audio Demo (M30) 建立帶 Idle/Walk/Attack 片段與事件/轉移的 AnimatedHero 與 AudioSource,`animation_audio_demo.lua` 以 `After` 排程觸發 walk/attack/stop、播放/停止音訊,事件 `step`/`hit` 驅動 Console 記錄與音效。
- **示範場景**:Demos > Collision + Entity API Demo 一鍵建立地面、綠色 Trigger 區、Bonus 與兩顆 Crate;CrateA 落地觸發 `OnCollision*` 並壓扁,Play 時 CrateB 進入 Trigger 後以 `FindEntity+Destroy` 移除 Bonus、Destroy 自己並 `Spawn` 一個 `SpawnedByLua` 標記 Entity。Demos > Physics & Scripting API Demo (M28) 建立圓形球 BallA/BallB、穿過地面的 Ghost(layer/mask)、Enemy 標籤與 `physics_api_demo.lua`,Play 時 Console 可看到 Raycast/Overlap、Listen/Emit、After、GetVelocity/ApplyImpulse/ApplyForce/SetGravityScale 與 OnDestroy 記錄。
- **全螢幕等比縮放**:F11 切換全螢幕;編輯器以 `min(width/1280, height/720)` 為 UI scale,同步縮放字型、ImGui 樣式、Scene Viewport、工具列與所有面板位置/大小(16:9 滿版、其他比例維持等比),相機投影比例亦隨視窗更新避免變形。
- **通用資產匯入(內建檔案瀏覽器)**:Assets 面板的 **Import...** 按鈕(或 File > Import Asset...)會開啟視覺化對話框:用 Up/Home/Project/C: Drive 按鈕、路徑列或直接點選 `[Dir]` 子資料夾瀏覽本機目錄,可匯入圖片(`.png/.jpg/.jpeg/.bmp`)、音效(`.wav`)、腳本(`.lua`)、字型(`.ttf/.otf`)與 `.prefab.json`;選取時自動帶入對應目的分類(textures/sounds/scripts/fonts/prefabs)。匯入時可從 Destination 下拉選單選擇 `assets/` 下的子資料夾,並在對話框內直接輸入名稱按 **Create Folder** 建立新目的資料夾;同名檔案自動加 `_1` 等後綴不覆蓋舊檔,完成後自動 Refresh Assets 並選取新資產。
- **資產搜尋/管理**:Assets 面板頂部搜尋框可即時過濾資料夾與檔案;右鍵檔案或資料夾可 Rename、Move to...(可順便建立新目的資料夾)、Duplicate、Delete(刪除前確認);重新命名或移動後會同步更新場景中所有 SpriteRenderer/Tilemap/ScriptComponent/AudioSource/PrefabInstance 的資產路徑。
- **資料夾管理**:Assets 面板的 **New Folder...**(或 File > New Asset Folder...)可在 `assets/` 下建立資料夾;Assets 清單會遞迴掃描並以 `[Dir] 相對路徑` 顯示子資料夾、檔案以相對路徑顯示,方便用資料夾分類貼圖/腳本等資產。也可直接手動把圖檔放進 `assets/textures/` 後按 Assets > Refresh。
- **Lua 遊戲性 API**:`Input.IsKeyDown(name)`(A/D/Left/Right/Space/F1… 不分大小寫)、`Input.IsMouseButtonDown("left"/"right"/"middle" 或數字)`、`Input.MouseX()`/`MouseY()`;`PlaySound(path[, volume[, loop]])`;`PlayAnimation(entity, clipName)` 依片段名稱切換 Animator 動畫。`Input::KeyFromName` 提供純邏輯按鍵名稱對應。
- **可操作角色範例**:`assets/scripts/player_controller.lua` 示範以 A/D 或左右方向鍵移動並自動在 Idle/Walk 片段間切換、起步播放音效;手動建立 Player Entity 並掛上 ScriptComponent 即可在 Sandbox 或匯出的 Runtime 操作。
- **Runtime 強化**:視窗縮放時自動更新主相機投影比例;`FileSystem::ResolveAssetPath` 會額外從執行檔目錄與其 `assets/` 找資產,匯出遊戲可從任意工作目錄啟動。
- **遊戲音訊**:`AudioSource`(Clip 路徑、Volume、Loop、PlayOnAwake)與 `AudioListener`(Primary、Volume);Play 時 `AudioSystem` 依元件設定播放/停止音效,Stop 或切換場景時自動清理。Inspector 可編輯並試聽來源音效。
- **執行期體驗**:Play/Paused 時 Scene Viewport 以 Box2D 實際 fixture 繪製物理除錯框(動態綠色、靜態青色,可由 View > Physics Debug 開關);Console 新增 Trace/Info/Warn/Error 等級過濾與關鍵字搜尋;Scene Viewport 取得焦點時可按 Space 切換 Pause/Resume。
- **Sprite 動畫**:`SpriteRenderer` 支援 spritesheet 切格(Columns/Rows),`Animator` 保存多段 `AnimationClip`(名稱、起始 frame、長度、FPS、Loop)。Tools 視窗的 Animation 分頁可新增/刪除片段、調整參數,並以時間軸按鈕即時預覽;Play 模式由 `AnimationSystem` 推進動畫並更新 atlas UV。
- **Tilemap**:`Tilemap` 元件保存尺寸、tile 大小、atlas 與每格圖磚索引。Tools 視窗的 Tilemap 分頁提供圖磚調色盤與地圖筆刷(左鍵/拖曳繪製、右鍵擦除、Clear/Fill),Play 模式由 `PhysicsSystem` 為非空格建立 Box2D 靜態碰撞。
- **Prefab 與資產流程**:Hierarchy 右鍵 `Save as Prefab` 可將 Entity 子樹存到 `prefabs/<Name>.prefab.json`;重新整理 Assets 後可從 Prefabs 群組拖曳到 Scene Viewport 實例化(以滑鼠世界座標定位)。Inspector 的 Prefab Instance 區塊提供 `Reload Prefab`(重新讀取來源檔、保留位置與父節點)與 `Apply to Prefab`(以目前實例覆寫來源檔);Undo/Redo 涵蓋實例化與重新載入。Assets 面板提供貼圖縮圖/尺寸預覽、音效雙擊試聽、Prefab/腳本提示,按 `Refresh` 可重新掃描目錄。
- **Play 模式**:Play 前自動快照,Playing 時執行 Box2D、Lua 與動態 Sprite;刪除或更換相機/動態實體後會自動清理失效參考,不會在 Play 時崩潰;Pause 凍結;Stop 還原快照。F5/F9 仍可手動存讀場景。
- **Hierarchy** 列出場景實體(可過濾、可隱藏 10,000 個背景 Sprite);**Inspector** 編輯 Tag、Transform、Sprite(含貼圖路徑與拖放指派)、Camera、Rigidbody2D、BoxCollider2D。
- **Assets** 面板遞迴列出 textures/scripts/sounds/shaders/fonts/prefabs 與子資料夾,提供 Import.../New Folder.../Refresh 按鈕,可拖曳貼圖到 Sprite、雙擊 wav 試聽;**Console** 面板即時顯示 ENGINE/APP log 並可清空。
- 音訊由 miniaudio 播放 `sounds/click.wav`;`P` 鍵或 Debug 面板按鈕可播放。
- **預設啟動為空白場景**:只建立必要的 `Camera` Entity(與 `AudioListener`),不載入示範用的 10,000 顆背景 Sprite、動畫角色、Tilemap、音效來源或物理方塊;可用工具列的 Empty/Sprite/Camera 按鈕或 File > New Scene 重新開始。
- 空白場景中按工具列 `Sprite` 會使用 `textures/checker.png`(透過 `ResourceManager` 載入/快取)。
- 操作:在 Scene Viewport 上滾動滑鼠滾輪縮放畫面(`0.1`~`20` 倍)、滑鼠中鍵拖曳平移、`R` 或 View > Reset View 重設視角(位置/旋轉歸零、縮放 1.0);已停用 Q/E 旋轉避免視角意外傾斜且不提供 WASD 平移;工具列可切換 Move/Rotate/Scale Gizmo、Grid 與 Snap;選取有 SpriteRenderer 的實體會顯示外框,拖曳 Gizmo 直接修改 Transform 並與 Inspector 同步;`F5` 將場景存成 `scene.json`,`F9` 重新載入並繼續播放動畫,`P` 播放音效。滑鼠在 ImGui 面板上時不會同時控制相機。示範資產與腳本(`textures/hero_sheet.png`、`textures/tileset.png`、`scripts/player_controller.lua`、`scripts/spinner.lua`、`sounds/click.wav`)仍保留在 `assets/`,可手動加入 Entity 後使用。
- 每秒 log 一次 quad 數、draw call、vertex 數與 fps。
- 啟動 log 會顯示載入的貼圖快取統計;關閉時顯示 release 前後 Handle 的有效性。
- 鍵盤、滑鼠按鍵、滾輪、視窗縮放都會印出事件 log;滑鼠移動為 Trace 等級。
- `ESC` 或視窗右上角 X 關閉即結束(log 顯示 `Application run loop end` / `Engine shutdown`,exit 0)。
- `EscapeWatchLayer` 用來驗證 `handled`:正常情況下不應看到 `Escape reached lower layer` 警告。

自動關閉(供驗證/自動化,N 幀後自動 close):

```bash
ENGINE_TEST_FRAMES=15 ./build/bin/Sandbox
```

M31 驗收通過:Canvas HUD 以一致座標換算修正亂碼顯示;Inspector/Tilemap/Sandbox 場景與匯出對話框的來源與目的路徑欄位皆支援直接輸入、Assets 拖放與 Browse... 瀏覽器;Dino Runner 範例場景與可攜式範例專案可從 Sandbox Demo 載入並以 Runtime 執行,跳躍/得分/撞擊/Game Over/Restart 流程由 `DinoTests` 自動驗證。

M30 驗收通過:動畫片段可設定事件並在抵達影格時呼叫 Lua `OnAnimationEvent`;Animator 可設定狀態機轉移(含 trigger 與非循環播畢自動轉移),`SetAnimationTrigger`/`GetAnimationClip`/`PlayClip` 行為一致且 Inspector/Animation Editor/序列化/Prefab 同步;AudioEngine 與 Lua 新增暫停/繼續/停止/音量/播放查詢 API,無音訊裝置或無效 handle 安全回傳;Runtime 與 Sandbox 皆更新 UI/文字繪製與指標換算。Demos > Animation, State Machine & Audio Demo (M30) 可直接觀察事件、狀態轉移與音訊控制。`AnimationTilemapTests`、`AudioRuntimeTests`、`ScriptApiTests` 通過。

M29 驗收通過:新增 `Canvas`/`UIRect`/`TextComponent`/`UIButton`,UISystem 完成 Canvas 子孫排版、按鈕 hover/press/click 狀態與世界文字/Canvas UI 繪製,Inspector/序列化/Prefab 完整支援;Lua 新增 `SetText`/`GetText`/`WasButtonClicked`;Demos > HUD / Canvas Demo (M29) 以分數、血量文字/血條與 Heal/Damage 按鈕示範。`AnimationTilemapTests`(含 M29 UI 測試)通過。

M28 驗收通過:新增 `CircleCollider2D` 與 Box/Circle 的碰撞 Layer/Mask,Inspector/序列化/Prefab/物理除錯形狀同步支援;`PhysicsSystem::Raycast`/`OverlapCircle` 可由 C++ 與 Lua 呼叫;Lua 新增 `OnDestroy`、`After`、`Listen/Emit`、`FindEntitiesByTag`、`GetVelocity`/`ApplyImpulse`/`ApplyForce`/`SetGravityScale`,Play 中修改腳本檔會自動熱重載(先執行舊版 OnDestroy、清掉舊 listener/timer 再載入新版)。Demos > Physics & Scripting API Demo (M28) 可直接在 Console 看到 Raycast/Overlap、事件、計時器、物理 API 與圓形碰撞/圖層過濾。`PhysicsTests`、`PrefabTests`、`CollisionScriptTests` 通過,16/16 測試通過,Sandbox auto-close exit 0。

M27 驗收通過:New/Open/Recent/Reload/Exit 在場景未儲存時顯示 Save / Don't Save / Cancel 確認,支援 `Ctrl+S`/`Ctrl+Shift+S`/`Ctrl+O`/`Ctrl+N`;Hierarchy 右鍵與快速鍵可 Copy(`Ctrl+C`)/Paste as Child(`Ctrl+V`)/Duplicate(`Ctrl+D`),保留完整子樹與元件、產生新 UUID 並可 Undo/Redo;Assets 提供搜尋、Rename/Move/Duplicate/Delete(含路徑穿越防護與場景引用同步更新),Import Asset 支援圖片、`.wav`、`.lua`、`.ttf/.otf` 與 `.prefab.json` 並自動選分類;面板版面存於 `editor-layout.ini`(已列入 `.gitignore`),View > Reset Layout 可還原。`ImportTests`、`PrefabTests` 通過,16/16 測試通過。

M26 驗收通過:沙箱與 Runtime 按 F11 可進出全螢幕,1920x1080 時編輯器 UI scale 為 1.5,整個介面與 Scene Viewport 等比放大且場景不變形;File > Import Image... 可把外部 PNG/JPG 匯入 `assets/textures/` 並出現在 Assets 面板供拖曳;Lua 腳本可收到碰撞與 Trigger 回呼並使用 FindEntity/Spawn/Destroy 等實體 API。`CollisionScriptTests` 與 `ImportTests` 通過,16/16 測試通過,Sandbox exit 0。

M25 驗收通過:腳本可透過 Input API 讀取按鍵/滑鼠、以 PlayAnimation 切換角色動畫、以 PlaySound 播放音效;Sandbox 與匯出的 Runtime 可用 A/D 或左右鍵操作 Player;Runtime 視窗縮放不變形且可從任意目錄執行。`ScriptApiTests` 驗證按鍵名稱對應、無視窗輸入安全、PlayAnimation 切換片段與即時 UV 更新及缺少 Animator 的安全行為。14/14 測試通過,Sandbox exit 0。

M24 驗收通過:`Runtime` 與 `Sandbox` 皆支援命令列參數;匯出流程(`GameExporter`)產生包含 Runtime、scene.json、assets 與 export-info.json 的獨立遊戲資料夾,匯出的 `Runtime --scene scene.json --frames N` 可不開編輯器執行場景。`ExportTests` 驗證參數解析、資產收集、匯出與場景 round-trip。13/13 測試通過,Sandbox exit 0。

M23 驗收通過:`AudioSource`/`AudioListener` 可存讀檔並在 Play 啟動場景音效;Play 模式可視化所有物理碰撞框;Console 可過濾等級/關鍵字定位執行期錯誤;視口焦點提供 Space 暫停快捷鍵。`AudioRuntimeTests` 驗證音訊序列化、無音訊裝置安全行為與物理除錯形狀。12/12 測試通過,Sandbox exit 0。

M22 驗收通過:`AnimationSystem` 支援 spritesheet 多片段循環/非循環播放與暫停,Animation 分頁可即時預覽與編輯片段;Tilemap 分頁可從圖磚調色盤繪製地圖並以 Undo/Redo 還原,Play 模式由 Box2D 建立 tile 碰撞。`AnimationTilemapTests` 驗證 UV 切格、播放/循環/停止、動畫與 Tilemap 序列化、tile 碰撞。11/11 測試通過,Sandbox exit 0。

M21 驗收通過:`Prefab` 模組可將 Entity 子樹存成 JSON、重複實例化(重建新 UUID、保留元件與父子關係),並可重新載入更新後的 Prefab;Assets 面板新增 Prefabs 群組、貼圖縮圖與預覽。`PrefabTests` 驗證存檔/實例化/重載/快照保存。10/10 測試通過,Sandbox exit 0。

M20 驗收通過:新增 EditorHistory 快照式 Undo/Redo(Ctrl+Z/Ctrl+Y),覆蓋 Entity 新增刪除、父子關係、元件增刪、Inspector 編輯與 Gizmo 拖曳;新增多場景 New/Open/Save As/Reload、Recent Scenes 與未存變更標記。`EditorHistoryTests` 驗證歷史堆疊與場景快照字串 round-trip。9/9 測試通過,Sandbox exit 0。

M19 驗收通過:新增 Scene Viewport 格線與 Snap、選取外框及 Move/Rotate/Scale Gizmo,拖曳軸/中心控點可修改 Transform(支援父節點座標換算與吸附);視口平移改為滑鼠中鍵拖曳,不綁 WASD。`GizmoTests` 驗證吸附、命中測試、三種拖曳與相機平移。8/8 測試通過,Sandbox exit 0。

M18 驗收通過:Sandbox 改為純 2D 編輯器介面,提供 File/Edit/Play/View/Help 選單列與工具列(Play/Pause/Stop、Save/Load、快速新增 Empty/Sprite/Camera)。Play 模式會先快照場景,執行物理、Lua 與動態 Sprite;Pause 凍結模擬;Stop 還原快照並清除暫存檔。新增 Assets 面板(掃描 textures/scripts/sounds/shaders/fonts,可拖曳貼圖到 Sprite、雙擊音效試聽)與 Console 面板(即時顯示 ENGINE/APP log,可清空)。7/7 測試通過,Sandbox exit 0。

2D-only 清理:移除 `Renderer3D`、`Mesh`、`OpenGLMesh`、`PerspectiveCamera`、`ModelLoader`、`MeshRenderSystem3D`、`MeshRenderer3D`、`Rotation3D`、3D 資源與 `ModelTests`,序列化/Inspector/文件同步更新。7/7 測試通過,Sandbox exit 0。

M17 驗收通過:`+ Add Entity` 建立 Entity 並自動附加 Transform;Hierarchy 以樹狀顯示 `Parent` 階層,拖曳 Entity 可重新掛載(含循環檢查),右鍵可新增子 Entity/清除父節點/刪除(遞迴刪除子樹與 Box2D body)。Inspector 提供 `Add Component` 與各元件 `Remove`;`TransformSystem` 以父矩陣組合子 Entity,存讀檔會保存並還原 `parent` UUID。Sandbox 的 `OrbitChild` 掛在 `OrbitParent` 下示範公轉。8/8 測試通過,Sandbox exit 0。


> 備註:本次環境的 WSL 9p/OneDrive I/O 使獨立 Debug configure 停滯,未完成 Debug 實測;Release 已完整驗證,Debug 建置指令相同。

## 後續規劃(M19–M31)

完整內容見 [`專案架構.md`](專案架構.md) 的「M18 之後」:

1. **M19** ✅ 視口 Gizmo(移動/旋轉/縮放)、格線吸附;視角平移改用滑鼠中鍵
2. **M20** ✅ Undo/Redo、多場景 New/Open/Save As 與未存提示
3. **M21** ✅ Prefab、資產重新掃描、縮圖與預覽
4. **M22** ✅ Sprite 動畫/Spritesheet、Tilemap 編輯器
5. **M23** ✅ 場景音源元件、物理除錯繪製、執行期體驗
6. **M24** ✅ Editor/Runtime 拆分與可執行遊戲匯出
7. **M25** ✅ 遊戲性延伸:Lua 輸入/音效/動畫 API、可操作角色、Runtime 縮放與可攜路徑
8. **M26** ✅ 遊戲性擴充:碰撞/Trigger 回呼、Lua 實體 API、全螢幕等比縮放、圖片匯入
9. **M27** ✅ 編輯器可靠性:未存確認/快捷鍵、Entity 複製貼上/重製、Assets 搜尋與檔案管理、通用匯入、版面持久化
10. **M28** ✅ 物理與腳本 API:圓形碰撞/圖層、Raycast/Overlap、Lua 事件/計時器/熱重載/物理 API
11. **M29** ✅ 文字與 HUD / UI:TextComponent、Canvas/UIRect/UIButton、UISystem、分數/血量/按鈕 HUD Demo
12. **M30** ✅ 動畫與音訊:動畫事件、簡易狀態機、音訊控制 API、Inspector/Animation Editor 預覽強化、動畫/音訊 Demo
13. **M31** ✅ Dino Runner 範例專案、Canvas 顯示修正與編輯器來源/目的路徑欄位(拖放 + 瀏覽器)

## 目前已知限制(未來里程碑處理)

- 渲染後端目前只有 OpenGL 4.5 core;`GlLoader` 是內建的 glad 等價實作,尚未換成預生成的 glad。
- M4 的批次以單一 shader、`sampler2D u_Textures[16]` 陣列完成;超過 16 張貼圖或 10,000 quad 會自動 flush(尚未做跨批次排序)。
- M5 的 `SpriteRenderSystem` 每幀依 `Transform.Position.z` 排序(10k 規模可接受)。
- M6 的 Handle 不支援參考計數自動卸載:`Release` 會讓所有副本失效,資源在所有 Handle 副本解構後才真正釋放;快取為單執行緒。
- AI/行為由 Lua 腳本與 Entity API 組成,尚無行為樹/狀態機;Parent/Child 重新掛載時不會保持原本的世界座標。
- 事件目前即時派發,尚未做每幀事件佇列;`Input` 只提供 polling,沒有 pressed/released 邊緣查詢。
- 尚未實作文字輸入(char callback)。
- 引擎與編輯器目前專注 2D;3D 模組已移除。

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
   ├─ assets/           # shaders/、textures/、sounds/、scripts/、fonts/(含 Dino 素材與 dino_runner.lua)
   ├─ scenes/           # dino_runner.json(Dino Runner 場景)
   ├─ examples/         # dino_runner/ 可獨立攜出的範例專案(scenes + assets + README)
   ├─ third_party/      # stb_image.h
   ├─ tools/            # 產生測試貼圖與 Dino 素材/音效的腳本(make_dino_assets.py)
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
   └─ tests/            # EngineTests、RendererTests、SceneTests、ResourceTests、SceneSerializerTests、PhysicsTests、ScriptTests
```
