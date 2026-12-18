-- M30 動畫/音訊 demo:狀態機 triggers、動畫事件、AudioSource 控制 API。
local Api = {}

function Api.OnCreate(self)
    Log("M30 demo: Walk -> Attack -> Idle, animation events drive sounds")
    SetAnimationTrigger(self, "walk")
    After(1.5, function()
        SetAnimationTrigger(self, "attack")
        PlayAudio(self)
    end)
    After(2.4, function()
        SetAnimationTrigger(self, "stop")
    end)
end

function Api.OnUpdate(self, dt)
end

function Api.OnAnimationEvent(self, clip, eventName)
    Log("Animation event: " .. clip .. " / " .. eventName ..
        " (clip=" .. GetAnimationClip(self) .. ")")
    if eventName == "hit" then
        PlaySound("sounds/click.wav", 0.8, false)
    else
        PlaySound("sounds/click.wav", 0.25, false)
    end
end

function Api.OnDestroy(self)
    StopAudio(self)
    Log("M30 demo destroyed")
end

return Api
