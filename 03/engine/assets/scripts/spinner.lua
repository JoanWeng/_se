-- 示範用 Entity 行為腳本:繞著起始位置漂浮並旋轉。
local time = 0.0
local baseX, baseY = 0.0, 0.0

local Spinner = {}

function Spinner.OnCreate(entity)
    baseX, baseY = GetPosition(entity)
    Log("Spinner script started")
end

function Spinner.OnUpdate(entity, dt)
    time = time + dt
    SetPosition(entity,
        baseX + math.sin(time * 1.2) * 0.16,
        baseY + math.cos(time * 1.7) * 0.08,
        2.0)
    SetRotation(entity, time * 2.0)
end

return Spinner
