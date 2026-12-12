#pragma once

#include <engine/UUID.h>
#include <engine/renderer/OrthographicCamera.h>
#include <engine/resource/Handle.h>
#include <engine/renderer/Texture2D.h>

#include <glm/glm.hpp>

#include <string>

namespace engine {

struct Tag {
    std::string Name;
};

struct ID {
    UUID Value;
};

// Rotation 單位為弧度;Matrix 由 TransformSystem 每幀計算。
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
};

// ScriptPath 指向 assets/scripts 下的 Lua 檔;RuntimeRef 由 ScriptSystem 管理。
struct ScriptComponent {
    std::string ScriptPath;
    bool Started = false;
    int RuntimeRef = -1;
};

} // namespace engine
