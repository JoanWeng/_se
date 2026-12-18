# Dino Runner 範例專案(M31)

這是一個可直接用 `Runtime` 執行、也可用 `Sandbox` 開啟編輯的完整 2D 小遊戲專案。

## 內容

- `scenes/dino_runner.json`:場景(相機、背景/地面、恐龍、障礙物池、Canvas HUD 與 Restart 按鈕)
- `assets/scripts/dino_runner.lua`:遊戲邏輯(跳躍/蹲下、障礙物生成、碰撞、分數、最佳成績、重開)
- `assets/textures/`:像素風恐龍 spritesheet、仙人掌、翼龍、夕陽背景與地面
- `assets/sounds/`:跳躍、得分、撞擊音效
- `assets/fonts/DejaVuSans.ttf`、`assets/shaders/`:HUD 文字與 Rendering 所需資源

## 操作

- `Up` / `W`:跳躍
- `Down` / `S`:蹲下(閃避高飛翼龍)
- `R` 或點擊右上角 `Restart` 按鈕:重新開始

## 執行

在 `03/engine` 目錄下:

```bash
./build/bin/Runtime --scene examples/dino_runner/scenes/dino_runner.json
```

也可把此資料夾複製到別處,從資料夾內執行(路徑會自動找同目錄 `assets/`):

```bash
cd examples/dino_runner
../../build/bin/Runtime --scene scenes/dino_runner.json
```

或在 Sandbox 的 `Demos > Dino Runner Demo (M31)` 一鍵載入,按 `Play` 後操作。
