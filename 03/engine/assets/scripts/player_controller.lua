-- 示範可操作角色:A/D 或左右方向鍵移動,並切換 Walk/Idle 動畫。
local speed = 0.9
local wasMoving = nil

local Player = {}

function Player.OnCreate(entity)
    Log("PlayerController ready (A/D or Left/Right to move)")
end

function Player.OnUpdate(entity, dt)
    local direction = 0.0
    if Input.IsKeyDown("A") or Input.IsKeyDown("Left") then
        direction = direction - 1.0
    end
    if Input.IsKeyDown("D") or Input.IsKeyDown("Right") then
        direction = direction + 1.0
    end

    local moving = direction ~= 0.0
    if moving then
        local x, y, z = GetPosition(entity)
        x = math.max(-1.15, math.min(1.15, x + direction * speed * dt))
        SetPosition(entity, x, y, z)
    end

    if moving ~= wasMoving then
        PlayAnimation(entity, moving and "Walk" or "Idle")
        if moving then
            PlaySound("sounds/click.wav", 0.35, false)
        end
        wasMoving = moving
    end
end

return Player
