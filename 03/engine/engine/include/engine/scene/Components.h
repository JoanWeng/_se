#pragma once

#include <engine/UUID.h>
#include <engine/renderer/OrthographicCamera.h>
#include <engine/resource/Handle.h>
#include <engine/renderer/Texture2D.h>

#include <entt/entt.hpp>

#include <glm/glm.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace engine {

struct Tag {
    std::string Name;
};

struct ID {
    UUID Value;
};

// Rotation 為 2D Z 軸弧度;Matrix 由 TransformSystem 每幀計算。
struct Transform {
    glm::vec3 Position{0.0f};
    float Rotation = 0.0f;
    glm::vec2 Scale{1.0f};

    glm::mat4 Matrix{1.0f};

    const glm::mat4& GetTransform() const { return Matrix; }
};

struct SpriteRenderer {
    glm::vec4 Color{1.0f};
    Handle<Texture2D> Texture;
    float TilingFactor = 1.0f;
    // Spritesheet 切格;TexCoords 由 Animator/AnimationSystem 依目前 frame 更新。
    int Columns = 1;
    int Rows = 1;
    glm::vec4 TexCoords{0.0f, 0.0f, 1.0f, 1.0f};
};

struct CameraComponent {
    Ref<OrthographicCamera> Camera;
    bool Primary = true;

    CameraComponent() : Camera(MakeRef<OrthographicCamera>()) {}
};

enum class RigidbodyType {
    Static = 0,
    Dynamic,
    Kinematic,
};

// RuntimeBody 由 PhysicsSystem 管理,指向 b2Body;不參與序列化。
struct Rigidbody2D {
    RigidbodyType Type = RigidbodyType::Dynamic;
    bool FixedRotation = false;
    float GravityScale = 1.0f;
    void* RuntimeBody = nullptr;
};

// 以 Transform 為中心建立 Box2D 方形 collider。
struct BoxCollider2D {
    glm::vec2 Size{1.0f};
    glm::vec2 Offset{0.0f};
    float Density = 1.0f;
    float Friction = 0.3f;
    float Restitution = 0.1f;
    // IsTrigger = true 時建立 Box2D sensor:不產生物理阻擋,只發送 OnTrigger* 回呼。
    bool IsTrigger = false;
    // 碰撞圖層(1..8)與可碰撞圖層 bitmask(bit0 = layer 1)。
    int Layer = 1;
    u32 Mask = 0xFFu;
};

// 圓形碰撞器(半徑 + 位移),與 BoxCollider2D 共用碰撞圖層規則。
struct CircleCollider2D {
    float Radius = 0.5f;
    glm::vec2 Offset{0.0f};
    float Density = 1.0f;
    float Friction = 0.3f;
    float Restitution = 0.1f;
    bool IsTrigger = false;
    int Layer = 1;
    u32 Mask = 0xFFu;
};

// Parent 建立 Entity 階層;Value 供序列化,Handle 供執行期快速查詢。
struct Parent {
    UUID Value{};
    entt::entity Handle{entt::null};
};

// ScriptPath 指向 assets/scripts 下的 Lua 檔;RuntimeRef 由 ScriptSystem 管理。
struct ScriptComponent {
    std::string ScriptPath;
    bool Started = false;
    int RuntimeRef = -1;
    // 執行期熱重載用:上次載入時的檔案時間與大小(不序列化)。
    double LastModifiedTime = 0.0;
    std::size_t LastFileSize = 0;
};

// 標記此 Entity 是由 Prefab 實例化而來,記錄來源檔以便重新載入/覆寫。
struct PrefabInstance {
    std::string PrefabPath;
};

// 動畫事件:Frame 為相對於 Clip.FirstFrame 的偏移;抵達該影格時派發給 Lua。
struct AnimationEvent {
    int Frame = 0;
    std::string Name{"event"};
};

// Animator 的單一動畫片段;Frame 以 SpriteRenderer 的 spritesheet 全域索引表示。
struct AnimationClip {
    std::string Name{"Idle"};
    int FirstFrame = 0;
    int FrameCount = 1;
    float FramesPerSecond = 8.0f;
    bool Loop = true;
    std::vector<AnimationEvent> Events;
};

// 簡易動畫狀態機轉移:Trigger 為空字串代表目前片段播放完畢時自動轉移。
struct AnimationTransition {
    std::string FromClip{"*"};
    std::string ToClip;
    std::string Trigger;
};

// 依時間推進 CurrentFrame,AnimationSystem 會同步寫回 SpriteRenderer.TexCoords。
struct Animator {
    std::vector<AnimationClip> Clips{AnimationClip{}};
    int CurrentClip = 0;
    int CurrentFrame = 0;
    float Time = 0.0f;
    bool Playing = true;
    std::vector<AnimationTransition> Transitions;
    // 執行期佇列觸發(不序列化),由 AnimationSystem 每幀消費。
    std::vector<std::string> QueuedTriggers;
};

// AudioSource:進入 Play 時依設定播放音效;RuntimeSoundID 不參與序列化。
struct AudioSource {
    std::string ClipPath;
    float Volume = 1.0f;
    bool Loop = false;
    bool PlayOnAwake = true;
    bool Started = false;
    u32 RuntimeSoundID = 0;
};

// AudioListener:場景中 Primary 的 listener 會調整所有 AudioSource 音量。
struct AudioListener {
    bool Primary = true;
    float Volume = 1.0f;
};

// ---- M29: 文字與 HUD / UI ----

// Canvas:定義參考解析度;其子孫的 Transform.Position 以 Canvas 左上角為原點的像素計。
struct Canvas {
    float ReferenceWidth = 1280.0f;
    float ReferenceHeight = 720.0f;
};

// 純色 UI 矩形,大小以 Canvas 參考像素計(套用 Transform.Scale)。
struct UIRect {
    glm::vec2 Size{200.0f, 60.0f};
    glm::vec4 Color{0.2f, 0.25f, 0.35f, 1.0f};
};

// TextComponent:世界文字(FontSize 為世界單位)或 Canvas HUD 文字(FontSize 為像素)。
// Alignment:0 = 左對齊、1 = 置中、2 = 右對齊(以 Transform 的 X 為基準)。
struct TextComponent {
    std::string Text{"Text"};
    std::string FontPath{"fonts/DejaVuSans.ttf"};
    float FontSize = 0.35f;
    glm::vec4 Color{1.0f, 1.0f, 1.0f, 1.0f};
    int Alignment = 0;
};

// 簡易可按鈕:UISystem 依滑鼠位置更新 Hover/Pressed/Clicked,並在 Canvas 上繪製。
struct UIButton {
    std::string Label{"Button"};
    glm::vec2 Size{220.0f, 64.0f};
    float FontSize = 28.0f;
    glm::vec4 NormalColor{0.20f, 0.30f, 0.50f, 1.0f};
    glm::vec4 HoverColor{0.30f, 0.45f, 0.70f, 1.0f};
    glm::vec4 PressedColor{0.14f, 0.22f, 0.38f, 1.0f};
    glm::vec4 TextColor{1.0f, 1.0f, 1.0f, 1.0f};
    bool Interactable = true;
    // 執行期狀態(不序列化)。
    bool Hovered = false;
    bool Pressed = false;
    bool Clicked = false;
    int ClickCount = 0;
};

// Tilemap:寬高以格數計,Tiles 為 row-major 的圖磚索引(-1 表示空白)。
// Texture/Columns/Rows 描述圖磚來源 atlas;RuntimeBody 由 PhysicsSystem 建立。
struct Tilemap {
    int Width = 16;
    int Height = 8;
    float TileSize = 0.5f;
    std::string TexturePath;
    Handle<Texture2D> Texture;
    int Columns = 1;
    int Rows = 1;
    glm::vec4 Color{1.0f};
    std::vector<int> Tiles;
    void* RuntimeBody = nullptr;
};

} // namespace engine
