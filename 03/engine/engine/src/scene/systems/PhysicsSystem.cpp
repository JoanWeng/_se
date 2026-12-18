#include <engine/scene/systems/PhysicsSystem.h>

#include <engine/Log.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>

#include <box2d/box2d.h>

#include <algorithm>
#include <cmath>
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

void ApplyCollisionFilter(b2FixtureDef& fixtureDef, int layer, u32 mask) {
    const int clampedLayer = std::clamp(layer, 1, 8);
    fixtureDef.filter.categoryBits =
        static_cast<std::uint16_t>(1u << (clampedLayer - 1));
    fixtureDef.filter.maskBits = static_cast<std::uint16_t>(mask & 0xFFu);
}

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

    if (const BoxCollider2D* collider = registry.try_get<BoxCollider2D>(handle)) {
        b2PolygonShape shape;
        shape.SetAsBox(collider->Size.x * 0.5f, collider->Size.y * 0.5f,
                       b2Vec2(collider->Offset.x, collider->Offset.y), 0.0f);

        b2FixtureDef fixtureDef;
        fixtureDef.shape = &shape;
        fixtureDef.density = collider->Density;
        fixtureDef.friction = collider->Friction;
        fixtureDef.restitution = collider->Restitution;
        fixtureDef.isSensor = collider->IsTrigger;
        ApplyCollisionFilter(fixtureDef, collider->Layer, collider->Mask);
        body->CreateFixture(&fixtureDef);
    }

    if (const CircleCollider2D* collider = registry.try_get<CircleCollider2D>(handle)) {
        b2CircleShape shape;
        shape.m_radius = std::max(0.001f, collider->Radius);
        shape.m_p.Set(collider->Offset.x, collider->Offset.y);

        b2FixtureDef fixtureDef;
        fixtureDef.shape = &shape;
        fixtureDef.density = collider->Density;
        fixtureDef.friction = collider->Friction;
        fixtureDef.restitution = collider->Restitution;
        fixtureDef.isSensor = collider->IsTrigger;
        ApplyCollisionFilter(fixtureDef, collider->Layer, collider->Mask);
        body->CreateFixture(&fixtureDef);
    }
}

bool IsTriggerCollider(entt::registry& registry, entt::entity handle) {
    const auto* box = registry.try_get<BoxCollider2D>(handle);
    const auto* circle = registry.try_get<CircleCollider2D>(handle);
    return (box != nullptr && box->IsTrigger) ||
           (circle != nullptr && circle->IsTrigger);
}

class RaycastCallback : public b2RayCastCallback {
public:
    RaycastCallback(entt::entity ignore, bool includeTriggers)
        : m_IncludeTriggers(includeTriggers), m_Ignore(ignore) {}

    float ReportFixture(b2Fixture* fixture, const b2Vec2& point,
                        const b2Vec2& normal, float fraction) override {
        if (fixture == nullptr) {
            return -1.0f;
        }
        if (!m_IncludeTriggers && fixture->IsSensor()) {
            return -1.0f;
        }
        const entt::entity entity = BodyEntity(fixture->GetBody());
        if (entity == entt::null || entity == m_Ignore) {
            return -1.0f;
        }
        if (fraction < m_BestFraction) {
            m_BestFraction = fraction;
            m_Hit.Entity = entity;
            m_Hit.Point = {point.x, point.y};
            m_Hit.Normal = {normal.x, normal.y};
            m_Hit.Trigger = fixture->IsSensor();
        }
        return fraction;
    }

    bool m_IncludeTriggers = false;
    float m_BestFraction = 1.0f;
    entt::entity m_Ignore = entt::null;
    RaycastHit m_Hit;

private:
};

struct OverlapResult {
    std::vector<entt::entity> Entities;
};

class OverlapCallback : public b2QueryCallback {
public:
    OverlapCallback(const glm::vec2& center, float radius, bool includeTriggers)
        : m_IncludeTriggers(includeTriggers) {
        m_Shape.m_p.Set(center.x, center.y);
        m_Shape.m_radius = std::max(0.001f, radius);
    }

    bool ReportFixture(b2Fixture* fixture) override {
        if (fixture == nullptr) {
            return true;
        }
        if (!m_IncludeTriggers && fixture->IsSensor()) {
            return true;
        }
        const entt::entity entity = BodyEntity(fixture->GetBody());
        if (entity == entt::null) {
            return true;
        }
        const b2Shape* shape = fixture->GetShape();
        if (shape == nullptr) {
            return true;
        }
        b2Transform identity;
        identity.SetIdentity();
        if (b2TestOverlap(shape, 0, &m_Shape, 0, fixture->GetBody()->GetTransform(),
                          identity)) {
            if (std::find(m_Entities.begin(), m_Entities.end(), entity) ==
                m_Entities.end()) {
                m_Entities.push_back(entity);
            }
        }
        return true;
    }

    bool m_IncludeTriggers = false;
    b2CircleShape m_Shape;
    std::vector<entt::entity> m_Entities;
};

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
            if (shape == nullptr) {
                continue;
            }
            if (shape->GetType() == b2Shape::e_polygon) {
                const auto* polygon = static_cast<const b2PolygonShape*>(shape);
                PhysicsDebugShape debugShape;
                debugShape.Dynamic = dynamic;
                debugShape.Vertices.reserve(polygon->m_count);
                for (int i = 0; i < polygon->m_count; ++i) {
                    const b2Vec2 point = body->GetWorldPoint(polygon->m_vertices[i]);
                    debugShape.Vertices.emplace_back(point.x, point.y);
                }
                outShapes.push_back(std::move(debugShape));
            } else if (shape->GetType() == b2Shape::e_circle) {
                const auto* circle = static_cast<const b2CircleShape*>(shape);
                PhysicsDebugShape debugShape;
                debugShape.Dynamic = dynamic;
                constexpr int kSegments = 16;
                debugShape.Vertices.reserve(kSegments);
                for (int i = 0; i < kSegments; ++i) {
                    const float angle = 6.28318530718f * static_cast<float>(i) /
                                        static_cast<float>(kSegments);
                    const b2Vec2 local(circle->m_p.x + std::cos(angle) * circle->m_radius,
                                       circle->m_p.y + std::sin(angle) * circle->m_radius);
                    const b2Vec2 point = body->GetWorldPoint(local);
                    debugShape.Vertices.emplace_back(point.x, point.y);
                }
                outShapes.push_back(std::move(debugShape));
            }
        }
    }
}

bool PhysicsSystem::Raycast(const glm::vec2& origin, const glm::vec2& direction,
                            float maxDistance, RaycastHit& outHit,
                            entt::entity ignoreEntity, bool includeTriggers) {
    outHit = {};
    if (!s_World || maxDistance <= 0.0f) {
        return false;
    }
    const float length = std::sqrt(direction.x * direction.x + direction.y * direction.y);
    if (length <= 1e-6f || !std::isfinite(length)) {
        return false;
    }
    const b2Vec2 dir(direction.x / length, direction.y / length);
    RaycastCallback callback(ignoreEntity, includeTriggers);
    const b2Vec2 point1(origin.x, origin.y);
    const b2Vec2 point2(origin.x + dir.x * maxDistance, origin.y + dir.y * maxDistance);
    s_World->RayCast(&callback, point1, point2);
    if (callback.m_Hit.Entity == entt::null) {
        return false;
    }
    outHit = callback.m_Hit;
    outHit.Distance = callback.m_BestFraction * maxDistance;
    return true;
}

std::vector<entt::entity> PhysicsSystem::OverlapCircle(const glm::vec2& center,
                                                       float radius,
                                                       bool includeTriggers) {
    std::vector<entt::entity> result;
    if (!s_World || radius <= 0.0f) {
        return result;
    }
    b2AABB aabb;
    aabb.lowerBound.Set(center.x - radius, center.y - radius);
    aabb.upperBound.Set(center.x + radius, center.y + radius);
    OverlapCallback callback(center, radius, includeTriggers);
    s_World->QueryAABB(&callback, aabb);
    result = std::move(callback.m_Entities);
    return result;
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
