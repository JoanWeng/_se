#include <engine/scene/systems/PhysicsSystem.h>

#include <engine/Log.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>

#include <box2d/box2d.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine {

namespace {

using ContactKey = std::uint64_t;

std::unique_ptr<b2World> s_World;
std::vector<std::pair<entt::entity, entt::entity>> s_BeginPairs;
std::vector<std::pair<entt::entity, entt::entity>> s_EndPairs;
std::unordered_map<ContactKey, int> s_ContactCounts;
std::vector<CollisionEvent> s_PendingEvents;

b2BodyType ToBodyType(RigidbodyType type) {
    switch (type) {
    case RigidbodyType::Static:
        return b2_staticBody;
    case RigidbodyType::Kinematic:
        return b2_kinematicBody;
    case RigidbodyType::Dynamic:
    default:
        return b2_dynamicBody;
    }
}

void SetBodyEntity(b2BodyDef& bodyDef, entt::entity handle) {
    // +1 編碼:0 保留給「無 Entity」,避免第一個 Entity(id 0)被誤認為空。
    const entt::id_type value = entt::to_integral(handle);
    bodyDef.userData.pointer = static_cast<std::uintptr_t>(value) + 1;
}

entt::entity BodyEntity(const b2Body* body) {
    if (body == nullptr || body->GetUserData().pointer == 0) {
        return entt::null;
    }
    const auto value = static_cast<entt::id_type>(body->GetUserData().pointer - 1);
    return static_cast<entt::entity>(value);
}

ContactKey MakeKey(entt::entity a, entt::entity b) {
    std::uint32_t first = static_cast<std::uint32_t>(entt::to_integral(a));
    std::uint32_t second = static_cast<std::uint32_t>(entt::to_integral(b));
    if (first > second) {
        std::swap(first, second);
    }
    return (static_cast<ContactKey>(first) << 32) | static_cast<ContactKey>(second);
}

std::pair<entt::entity, entt::entity> DecodeKey(ContactKey key) {
    const auto first = static_cast<entt::id_type>(key >> 32);
    const auto second = static_cast<entt::id_type>(key & 0xffffffffu);
    return {static_cast<entt::entity>(first), static_cast<entt::entity>(second)};
}

class ContactListener : public b2ContactListener {
public:
    void BeginContact(b2Contact* contact) override {
        if (contact == nullptr) {
            return;
        }
        const entt::entity a = BodyEntity(contact->GetFixtureA()->GetBody());
        const entt::entity b = BodyEntity(contact->GetFixtureB()->GetBody());
        if (a != entt::null && b != entt::null && a != b) {
            s_BeginPairs.emplace_back(a, b);
        }
    }

    void EndContact(b2Contact* contact) override {
        if (contact == nullptr) {
            return;
        }
        const entt::entity a = BodyEntity(contact->GetFixtureA()->GetBody());
        const entt::entity b = BodyEntity(contact->GetFixtureB()->GetBody());
        if (a != entt::null && b != entt::null && a != b) {
            s_EndPairs.emplace_back(a, b);
        }
    }
};

ContactListener s_ContactListener;

void CreateBody(entt::registry& registry, entt::entity handle, Rigidbody2D& rigidbody,
                const Transform& transform) {
    b2BodyDef bodyDef;
    bodyDef.type = ToBodyType(rigidbody.Type);
    bodyDef.position.Set(transform.Position.x, transform.Position.y);
    bodyDef.angle = transform.Rotation;
    bodyDef.fixedRotation = rigidbody.FixedRotation;
    bodyDef.gravityScale = rigidbody.GravityScale;
    SetBodyEntity(bodyDef, handle);

    b2Body* body = s_World->CreateBody(&bodyDef);
    rigidbody.RuntimeBody = body;

    const BoxCollider2D* collider = registry.try_get<BoxCollider2D>(handle);
    if (!collider) {
        return;
    }

    b2PolygonShape shape;
    shape.SetAsBox(collider->Size.x * 0.5f, collider->Size.y * 0.5f,
                   b2Vec2(collider->Offset.x, collider->Offset.y), 0.0f);

    b2FixtureDef fixtureDef;
    fixtureDef.shape = &shape;
    fixtureDef.density = collider->Density;
    fixtureDef.friction = collider->Friction;
    fixtureDef.restitution = collider->Restitution;
    fixtureDef.isSensor = collider->IsTrigger;
    body->CreateFixture(&fixtureDef);
}

bool IsTriggerCollider(entt::registry& registry, entt::entity handle) {
    const auto* collider = registry.try_get<BoxCollider2D>(handle);
    return collider != nullptr && collider->IsTrigger;
}

} // namespace

void PhysicsSystem::Init(const glm::vec2& gravity) {
    if (s_World) {
        return;
    }

    s_World = std::make_unique<b2World>(b2Vec2(gravity.x, gravity.y));
    s_World->SetContactListener(&s_ContactListener);
    s_BeginPairs.clear();
    s_EndPairs.clear();
    s_ContactCounts.clear();
    s_PendingEvents.clear();
    ENGINE_CORE_INFO("Physics2D initialized (gravity {:.2f}, {:.2f})", gravity.x,
                     gravity.y);
}

void PhysicsSystem::Shutdown() {
    if (s_World) {
        s_World->SetContactListener(nullptr);
        s_World.reset();
        ENGINE_CORE_INFO("Physics2D shutdown");
    }
    s_BeginPairs.clear();
    s_EndPairs.clear();
    s_ContactCounts.clear();
    s_PendingEvents.clear();
}

bool PhysicsSystem::IsInitialized() {
    return s_World != nullptr;
}

void PhysicsSystem::DestroyBody(void* runtimeBody) {
    if (!s_World || runtimeBody == nullptr) {
        return;
    }

    s_World->DestroyBody(static_cast<b2Body*>(runtimeBody));
}

void PhysicsSystem::ConsumeCollisionEvents(std::vector<CollisionEvent>& outEvents) {
    outEvents.clear();
    outEvents.swap(s_PendingEvents);
}

void PhysicsSystem::GetDebugShapes(std::vector<PhysicsDebugShape>& outShapes) {
    outShapes.clear();
    if (!s_World) {
        return;
    }
    for (const b2Body* body = s_World->GetBodyList(); body != nullptr;
         body = body->GetNext()) {
        const bool dynamic = body->GetType() == b2_dynamicBody;
        for (const b2Fixture* fixture = body->GetFixtureList(); fixture != nullptr;
             fixture = fixture->GetNext()) {
            const b2Shape* shape = fixture->GetShape();
            if (shape == nullptr || shape->GetType() != b2Shape::e_polygon) {
                continue;
            }
            const auto* polygon = static_cast<const b2PolygonShape*>(shape);
            PhysicsDebugShape debugShape;
            debugShape.Dynamic = dynamic;
            debugShape.Vertices.reserve(polygon->m_count);
            for (int i = 0; i < polygon->m_count; ++i) {
                const b2Vec2 point = body->GetWorldPoint(polygon->m_vertices[i]);
                debugShape.Vertices.emplace_back(point.x, point.y);
            }
            outShapes.push_back(std::move(debugShape));
        }
    }
}

void PhysicsSystem::Update(Scene& scene, float fixedDt) {
    if (!s_World) {
        return;
    }

    auto& registry = scene.GetRegistry();

    for (auto [handle, rigidbody, transform] :
         registry.view<Rigidbody2D, Transform>().each()) {
        if (rigidbody.RuntimeBody == nullptr) {
            CreateBody(registry, handle, rigidbody, transform);
        }
    }

    // Tilemap 以一個 static body 加上每格 fixture 建立碰撞,避免每格一個 body。
    for (auto [handle, tilemap, transform] :
         registry.view<Tilemap, Transform>().each()) {
        if (tilemap.RuntimeBody != nullptr || tilemap.TileSize <= 0.0f ||
            tilemap.Width <= 0 || tilemap.Height <= 0) {
            continue;
        }

        b2BodyDef bodyDef;
        bodyDef.type = b2_staticBody;
        bodyDef.position.Set(transform.Position.x, transform.Position.y);
        bodyDef.angle = transform.Rotation;
        SetBodyEntity(bodyDef, handle);
        b2Body* body = s_World->CreateBody(&bodyDef);
        tilemap.RuntimeBody = body;

        const int expected = tilemap.Width * tilemap.Height;
        const int count = std::min(expected, static_cast<int>(tilemap.Tiles.size()));
        for (int index = 0; index < count; ++index) {
            if (tilemap.Tiles[index] < 0) {
                continue;
            }
            const int row = index / tilemap.Width;
            const int column = index % tilemap.Width;
            const float x = (static_cast<float>(column) - static_cast<float>(tilemap.Width) * 0.5f +
                             0.5f) * tilemap.TileSize;
            const float y = (static_cast<float>(tilemap.Height) * 0.5f -
                             static_cast<float>(row) - 0.5f) * tilemap.TileSize;

            b2PolygonShape shape;
            shape.SetAsBox(tilemap.TileSize * 0.5f, tilemap.TileSize * 0.5f,
                           b2Vec2(x, y), 0.0f);
            b2FixtureDef fixtureDef;
            fixtureDef.shape = &shape;
            fixtureDef.friction = 0.6f;
            body->CreateFixture(&fixtureDef);
        }
    }

    s_BeginPairs.clear();
    s_EndPairs.clear();
    s_World->Step(fixedDt, 8, 3);

    // 以 Entity 對為單位統計接觸 fixture 數量:
    // 0→N = Enter、N→0 = Exit、N→M(N,M>0) 或數量不變 = Stay。
    auto emitEvent = [&](ContactKey key, CollisionPhase phase) {
        const auto [a, b] = DecodeKey(key);
        if (!registry.valid(a) || !registry.valid(b)) {
            return;
        }
        CollisionEvent event;
        event.EntityA = a;
        event.EntityB = b;
        event.Phase = phase;
        event.Trigger = IsTriggerCollider(registry, a) || IsTriggerCollider(registry, b);
        s_PendingEvents.push_back(event);
    };

    std::unordered_map<ContactKey, int> deltas;
    for (const auto& [a, b] : s_BeginPairs) {
        ++deltas[MakeKey(a, b)];
    }
    for (const auto& [a, b] : s_EndPairs) {
        --deltas[MakeKey(a, b)];
    }

    std::vector<ContactKey> touched;
    touched.reserve(deltas.size());
    for (const auto& [key, delta] : deltas) {
        const auto [pairA, pairB] = DecodeKey(key);
        if (!registry.valid(pairA) || !registry.valid(pairB)) {
            continue;
        }
        const auto it = s_ContactCounts.find(key);
        const int before = it != s_ContactCounts.end() ? it->second : 0;
        const int after = std::max(0, before + delta);

        if (after == 0) {
            if (it != s_ContactCounts.end()) {
                s_ContactCounts.erase(it);
            }
        } else if (it != s_ContactCounts.end()) {
            it->second = after;
        } else {
            s_ContactCounts.emplace(key, after);
        }
        touched.push_back(key);

        if (before == 0 && after > 0) {
            emitEvent(key, CollisionPhase::Enter);
        } else if (before > 0 && after == 0) {
            emitEvent(key, CollisionPhase::Exit);
        } else if (before > 0 && after > 0) {
            emitEvent(key, CollisionPhase::Stay);
        }
    }

    // 清除已不存在 Entity(例如 Destroy 後)的殘留接觸記錄。
    for (auto it = s_ContactCounts.begin(); it != s_ContactCounts.end();) {
        const auto [pairA, pairB] = DecodeKey(it->first);
        if (!registry.valid(pairA) || !registry.valid(pairB)) {
            it = s_ContactCounts.erase(it);
        } else {
            ++it;
        }
    }

    for (const auto& [key, count] : s_ContactCounts) {
        (void)count;
        if (std::find(touched.begin(), touched.end(), key) == touched.end()) {
            emitEvent(key, CollisionPhase::Stay);
        }
    }

    for (auto [handle, rigidbody, transform] :
         registry.view<Rigidbody2D, Transform>().each()) {
        (void)handle;
        if (rigidbody.RuntimeBody == nullptr || rigidbody.Type == RigidbodyType::Static) {
            continue;
        }

        const auto* body = static_cast<const b2Body*>(rigidbody.RuntimeBody);
        const b2Vec2 position = body->GetPosition();
        transform.Position.x = position.x;
        transform.Position.y = position.y;
        transform.Rotation = body->GetAngle();
    }
}

} // namespace engine
