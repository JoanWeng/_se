-- M28 示範:CircleCollider2D、碰撞圖層、Raycast/Overlap、Lua 事件/計時器
-- 與物理 API(GetVelocity/ApplyImpulse/ApplyForce/SetGravityScale)。
local Demo = {}

function Demo.OnCreate(self)
    local enemies = FindEntitiesByTag("Enemy")
    Log("M28 demo: FindEntitiesByTag(Enemy)=" .. tostring(#enemies))

    local hit = Raycast(0.0, 2.0, 0.0, -1.0, 10.0, self)
    if hit ~= nil then
        Log("M28 demo: Raycast hit " .. GetTag(hit.entity) ..
            " distance=" .. string.format("%.2f", hit.distance))
    else
        Log("M28 demo: Raycast found nothing")
    end

    local overlaps = OverlapCircle(0.0, 0.0, 3.0)
    Log("M28 demo: OverlapCircle count=" .. tostring(#overlaps))

    Listen("M28Ping", function(value)
        Log("M28 demo: event M28Ping=" .. tostring(value))
    end)
    Emit("M28Ping", "hello")

    After(0.75, function()
        Log("M28 demo: After timer fired")
        local ball = FindEntity("BallA")
        if ball then
            ApplyImpulse(ball, 3.0, 6.0)
            Log("M28 demo: ApplyImpulse BallA")
        end
    end)
end

function Demo.OnUpdate(self, dt)
    if m28Logged then
        return
    end
    m28Logged = true
    local ball = FindEntity("BallA")
    if ball then
        local vx, vy = GetVelocity(ball)
        Log("M28 demo: GetVelocity=(" .. string.format("%.2f", vx) .. ", " ..
            string.format("%.2f", vy) .. ")")
        ApplyForce(ball, 0.0, 4.0)
        SetGravityScale(ball, 0.6)
        Log("M28 demo: ApplyForce + SetGravityScale BallA")
    end
end

function Demo.OnCollisionEnter(self, other)
    Log("M28 demo: collision " .. GetTag(self) .. " / " .. GetTag(other))
end

function Demo.OnDestroy(self)
    Log("M28 demo: OnDestroy")
end

return Demo
