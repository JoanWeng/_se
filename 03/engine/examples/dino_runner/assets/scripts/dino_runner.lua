-- M31 範例專案:Dino Runner(2D 跑酷)
-- 操作:Up / W 跳躍、Down / S 蹲下、R 或點擊 Restart 按鈕重新開始。
-- 使用 SpriteRenderer 動畫、Canvas HUD、TextComponent/UIButton 與音效 API。
local Game = {}

local GROUND_TOP = -0.68
local PLAYER_X = -1.05
local STAND_SCALE = { 0.42, 0.42 }
local DUCK_SCALE = { 0.42, 0.26 }
local STAND_Y = GROUND_TOP + STAND_SCALE[2] * 0.5
local DUCK_Y = GROUND_TOP + DUCK_SCALE[2] * 0.5
local GRAVITY = 9.5
local JUMP_SPEED = 3.4
local BASE_SPEED = 0.76
local MAX_SPEED = 1.75

-- 預先建立的障礙物池;場景中全部放在鏡頭外,由腳本循環啟用。
local POOL = {
    { name = "CactusSmall0", halfW = 0.10, halfH = 0.1333, y = GROUND_TOP + 0.1333, kind = "cactus" },
    { name = "CactusSmall1", halfW = 0.10, halfH = 0.1333, y = GROUND_TOP + 0.1333, kind = "cactus" },
    { name = "CactusLarge0", halfW = 0.14, halfH = 0.2100, y = GROUND_TOP + 0.2100, kind = "cactus" },
    { name = "CactusLarge1", halfW = 0.14, halfH = 0.2100, y = GROUND_TOP + 0.2100, kind = "cactus" },
    { name = "Bird0", halfW = 0.17, halfH = 0.13, y = -0.18, kind = "bird" },
    { name = "Bird1", halfW = 0.17, halfH = 0.13, y = -0.45, kind = "bird" },
}

local player = nil
local scoreText = nil
local messageText = nil
local hintText = nil
local obstacles = {}
local state = "running"
local score = 0
local best = 0
local speed = BASE_SPEED
local verticalSpeed = 0
local grounded = true
local ducking = false
local spawnTimer = 0.35
local obstacleCursor = 1
local nextMilestone = 100
local introTimer = 1.1
local previousJump = false
local previousRestart = false
local currentAnim = ""
local lastScoreShown = -1
local message = ""
local randomSeed = 20260318

local function seededRandom()
    -- 自帶 LCG,讓示範與測試的障礙序列可重現。
    randomSeed = (randomSeed * 1103515245 + 12345) % 2147483648
    return randomSeed / 2147483648
end

local function setMessage(text)
    if text == message then
        return
    end
    message = text
    if messageText then
        SetText(messageText, text)
    end
end

local function refreshHud(force)
    local shown = math.floor(score)
    if not force and shown == lastScoreShown then
        return
    end
    lastScoreShown = shown
    if scoreText then
        SetText(scoreText, string.format("SCORE %05d   BEST %05d", shown, math.floor(best)))
    end
end

local function setAnimation(name)
    if currentAnim == name or not player then
        return
    end
    currentAnim = name
    PlayAnimation(player, name)
end

local function parkObstacle(item)
    item.active = false
    item.x = 10.0
    if item.entity then
        SetPosition(item.entity, 10.0, item.y, 1.0)
    end
end

local function resetGame(withSound)
    state = "running"
    score = 0
    speed = BASE_SPEED
    verticalSpeed = 0
    grounded = true
    ducking = false
    spawnTimer = 0.32
    obstacleCursor = 1
    nextMilestone = 100
    introTimer = 1.0
    lastScoreShown = -1
    for _, item in ipairs(obstacles) do
        parkObstacle(item)
    end
    if player then
        SetPosition(player, PLAYER_X, STAND_Y, 2.0)
        SetScale(player, STAND_SCALE[1], STAND_SCALE[2])
        currentAnim = ""
        setAnimation("Run")
    end
    setMessage("")
    refreshHud(true)
    if withSound then
        PlaySound("sounds/point.wav", 0.35, false)
        Log("Dino Runner restarted")
    end
end

local function spawnObstacle()
    local count = #obstacles
    for offset = 0, count - 1 do
        local index = ((obstacleCursor - 1 + offset) % count) + 1
        local item = obstacles[index]
        if not item.active then
            obstacleCursor = (index % count) + 1
            item.active = true
            item.x = 2.05
            if item.entity then
                SetPosition(item.entity, item.x, item.y, 1.0)
            end
            return item.kind
        end
    end
    return nil
end

local function gameOver()
    state = "gameover"
    if score > best then
        best = score
    end
    ducking = false
    if player then
        SetScale(player, STAND_SCALE[1], STAND_SCALE[2])
        SetPosition(player, PLAYER_X, STAND_Y, 2.0)
    end
    currentAnim = ""
    setAnimation("Hit")
    PlaySound("sounds/hit.wav", 0.75, false)
    setMessage("GAME OVER  -  PRESS R OR CLICK RESTART")
    refreshHud(true)
    Log(string.format("Dino Runner game over: score=%d best=%d", math.floor(score), math.floor(best)))
end

function Game.OnCreate(self)
    player = FindEntity("Dino")
    scoreText = FindEntity("ScoreText")
    messageText = FindEntity("MessageText")
    hintText = FindEntity("HintText")
    obstacles = {}
    for _, template in ipairs(POOL) do
        local item = {}
        for key, value in pairs(template) do
            item[key] = value
        end
        item.entity = FindEntity(template.name)
        item.active = false
        item.x = 10.0
        obstacles[#obstacles + 1] = item
        parkObstacle(item)
    end
    resetGame(false)
    setMessage("DINO RUNNER  -  UP / W TO JUMP")
    Log("Dino Runner ready: Up/W jump, Down/S duck, R restart")
end

function Game.OnUpdate(self, dt)
    local jumpDown = Input.IsKeyDown("Up") or Input.IsKeyDown("W")
    local duckDown = Input.IsKeyDown("Down") or Input.IsKeyDown("S")
    local restartDown = Input.IsKeyDown("R")
    local jumpPressed = jumpDown and not previousJump
    local restartPressed = restartDown and not previousRestart
    local restartClicked = WasButtonClicked("Restart")
    previousJump = jumpDown
    previousRestart = restartDown

    if restartClicked or restartPressed or (state == "gameover" and jumpPressed) then
        resetGame(true)
        return
    end

    if state ~= "running" then
        refreshHud(false)
        return
    end

    if introTimer > 0.0 then
        introTimer = introTimer - dt
        if introTimer <= 0.0 then
            setMessage("")
        end
    end

    speed = math.min(MAX_SPEED, speed + 0.012 * dt)
    score = score + (6.5 + speed * 4.5) * dt
    while score >= nextMilestone do
        PlaySound("sounds/point.wav", 0.35, false)
        nextMilestone = nextMilestone + 100
    end

    if grounded then
        ducking = duckDown
        if jumpPressed then
            grounded = false
            ducking = false
            verticalSpeed = JUMP_SPEED
            PlaySound("sounds/jump.wav", 0.5, false)
        end
    end

    if not grounded then
        verticalSpeed = verticalSpeed - GRAVITY * dt
        local _, y = GetPosition(player)
        y = y + verticalSpeed * dt
        if y <= STAND_Y then
            y = STAND_Y
            verticalSpeed = 0.0
            grounded = true
        end
        SetPosition(player, PLAYER_X, y, 2.0)
        SetScale(player, STAND_SCALE[1], STAND_SCALE[2])
    elseif ducking then
        SetPosition(player, PLAYER_X, DUCK_Y, 2.0)
        SetScale(player, DUCK_SCALE[1], DUCK_SCALE[2])
    else
        SetPosition(player, PLAYER_X, STAND_Y, 2.0)
        SetScale(player, STAND_SCALE[1], STAND_SCALE[2])
    end

    if not grounded then
        setAnimation("Jump")
    elseif ducking then
        setAnimation("Duck")
    else
        setAnimation("Run")
    end

    local playerCenterY = ducking and DUCK_Y or STAND_Y
    local playerHalfH = ducking and 0.11 or 0.19
    local playerHalfW = ducking and 0.17 or 0.15

    spawnTimer = spawnTimer - dt
    if spawnTimer <= 0.0 then
        spawnObstacle()
        local gap = (0.95 + seededRandom() * 0.55) * (BASE_SPEED / speed)
        spawnTimer = gap
    end

    for _, item in ipairs(obstacles) do
        if item.active then
            item.x = item.x - speed * dt
            if item.x < -2.05 then
                parkObstacle(item)
            else
                if item.entity then
                    SetPosition(item.entity, item.x, item.y, 1.0)
                end
                local dx = math.abs(item.x - PLAYER_X)
                local dy = math.abs(item.y - playerCenterY)
                if dx < item.halfW + playerHalfW and dy < item.halfH + playerHalfH then
                    gameOver()
                    return
                end
            end
        end
    end

    refreshHud(false)
end

function Game.OnDestroy(self)
    Log("Dino Runner destroyed")
end

return Game
