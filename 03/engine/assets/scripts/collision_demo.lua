-- M26 示範:CrateA 落到地面觸發 OnCollision*;CrateB 進入 GemTrigger 觸發
-- OnTrigger*,以 FindEntity/Destroy 移除 Bonus、Destroy 自己並 Spawn 新實體。
local Demo = {}

local function TagOf(entity)
    if entity == nil then
        return "<nil>"
    end
    return GetTag(entity)
end

function Demo.OnCreate(self)
    Log("CollisionDemo OnCreate: " .. TagOf(self) .. " has Rigidbody2D=" ..
        tostring(HasComponent(self, "Rigidbody2D")))
end

function Demo.OnCollisionEnter(self, other)
    local tag = TagOf(self)
    Log("OnCollisionEnter: " .. tag .. " hit " .. TagOf(other))
    if TagOf(other) == "Ground" then
        local x, y, z = GetPosition(self)
        local sx, sy = GetScale(self)
        SetPosition(self, x, y + 0.02, z)
        SetScale(self, sx, sy * 0.75)
        PlaySound("sounds/click.wav", 0.3, false)
    end
end

function Demo.OnCollisionStay(self, other)
end

function Demo.OnCollisionExit(self, other)
    Log("OnCollisionExit: " .. TagOf(self) .. " left " .. TagOf(other))
end

function Demo.OnTriggerEnter(self, other)
    Log("OnTriggerEnter: " .. TagOf(self) .. " entered " .. TagOf(other))
    PlaySound("sounds/click.wav", 0.45, false)

    local bonus = FindEntity("Bonus")
    if bonus then
        Destroy(bonus)
        Log("FindEntity('Bonus') + Destroy queued")
    end

    local x, y, z = GetPosition(self)
    Destroy(self)

    local marker = Spawn("LuaSpawn", x, y, z)
    SetTag(marker, "SpawnedByLua")
    Log("Spawn + SetTag: " .. TagOf(marker))
end

return Demo
