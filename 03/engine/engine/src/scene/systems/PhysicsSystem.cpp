#include <engine/scene/systems/PhysicsSystem.h>

#include <engine/Log.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>

#include <box2d/box2d.h>

#include <algorithm>
#include <memory>

namespace engine {

namespace {

std::unique_ptr<b2World> s_World;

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

void CreateBody(entt::registry& registry, entt::entity handle, Rigidbody2D& rigidbody,
                const Transform& transform) {
    b2BodyDef bodyDef;
    bodyDef.type = ToBodyType(rigidbody.Type);
    bodyDef.position.Set(transform.Position.x, transform.Position.y);
    bodyDef.angle = transform.Rotation;
    bodyDef.fixedRotation = rigidbody.FixedRotation;
    bodyDef.gravityScale = rigidbody.GravityScale;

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
    body->CreateFixture(&fixtureDef);
}

} // namespace

void PhysicsSystem::Init(const glm::vec2& gravity) {
    if (s_World) {
        return;
    }

    s_World = std::make_unique<b2World>(b2Vec2(gravity.x, gravity.y));
    ENGINE_CORE_INFO("Physics2D initialized (gravity {:.2f}, {:.2f})", gravity.x,
                     gravity.y);
}

void PhysicsSystem::Shutdown() {
    if (s_World) {
        s_World.reset();
        ENGINE_CORE_INFO("Physics2D shutdown");
    }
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
        (void)handle;
        if (tilemap.RuntimeBody != nullptr || tilemap.TileSize <= 0.0f ||
            tilemap.Width <= 0 || tilemap.Height <= 0) {
            continue;
        }

        b2BodyDef bodyDef;
        bodyDef.type = b2_staticBody;
        bodyDef.position.Set(transform.Position.x, transform.Position.y);
        bodyDef.angle = transform.Rotation;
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

    s_World->Step(fixedDt, 8, 3);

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
