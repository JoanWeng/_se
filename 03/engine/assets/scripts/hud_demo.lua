-- M29 HUD / Canvas demo:更新分數、血量文字與血條,按鈕由 UISystem 提供點擊狀態。
local Api = {}

local score = 0
local health = 100
local timer = 0.0

local function refresh()
    local scoreText = FindEntity("ScoreText")
    if scoreText then
        SetText(scoreText, "Score: " .. score)
    end
    local healthText = FindEntity("HealthText")
    if healthText then
        SetText(healthText, "Health: " .. health .. "/100")
    end
    local fill = FindEntity("HealthFill")
    if fill then
        SetScale(fill, health / 100.0, 1.0)
    end
end

function Api.OnCreate(self)
    Log("M29 HUD demo: click Heal/Damage buttons in Play mode")
    refresh()
end

function Api.OnUpdate(self, dt)
    timer = timer + dt
    if timer >= 1.5 then
        timer = timer - 1.5
        score = score + 5
    end
    if WasButtonClicked("Heal +10") then
        health = math.min(100, health + 10)
        PlaySound("sounds/click.wav", 0.4, false)
        Emit("hud_changed", "heal", health)
    end
    if WasButtonClicked("Damage -10") then
        health = math.max(0, health - 10)
        PlaySound("sounds/click.wav", 0.3, false)
        Emit("hud_changed", "damage", health)
    end
    refresh()
end

function Api.OnDestroy(self)
    Log("M29 HUD demo destroyed")
end

return Api
