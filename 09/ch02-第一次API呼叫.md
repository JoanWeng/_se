# 第 2 章　第一次 API 呼叫：HTTP 就是全部

> **本章你將學會**
>
> 1. 送出一個合法的 Chat Completions 請求，並讀懂回應的每個欄位。
> 2. 用 20 行標準函式庫程式完成呼叫，不依賴任何 SDK。
> 3. 分辨 400、401、429、5xx 的意義，知道哪些能重試。
> 4. 看懂 SDK 幫你加了什麼，以及它沒有改變什麼。
> 5. 把同一支程式接到 OpenAI、DeepSeek、Groq 或本機 Ollama。

---

## 2.1 問題情境：一行程式背後的十件事

多數教學從這行開始：

```python
from openai import OpenAI
client = OpenAI()
print(client.chat.completions.create(
    model="gpt-4o-mini",
    messages=[{"role": "user", "content": "你好"}],
).choices[0].message.content)
```

它會動，但你看不到：

- 請求打到哪個 URL？
- 帶了哪些 header？
- `messages` 被轉成什麼 JSON？
- 回應除了文字還有什麼？
- 出錯時，錯誤碼藏在哪裡？
- 串流是怎麼實作的？

這一章要把這些全部攤開。**SDK 不是魔法，只是對 HTTP 的包裝。** 看懂原始請求和回應，後面所有除錯都會變簡單。

## 2.2 端點與認證

OpenAI 相容 API 的核心端點是：

```
POST {base_url}/chat/completions
```

以 OpenAI 為例，`base_url` 是 `https://api.openai.com/v1`，所以完整網址是：

```
POST https://api.openai.com/v1/chat/completions
```

一個最小的請求長這樣：

```http
POST /v1/chat/completions HTTP/1.1
Host: api.openai.com
Authorization: Bearer sk-xxxxxxxxxxxxxxxx
Content-Type: application/json
Accept: application/json

{
  "model": "gpt-4o-mini",
  "messages": [
    {"role": "user", "content": "用一句話解釋什麼是 API。"}
  ]
}
```

三個關鍵 header：

| Header | 作用 | 常見錯誤 |
| --- | --- | --- |
| `Authorization: Bearer <key>` | 身分認證 | 少了 `Bearer `、金鑰有空白、金鑰過期 |
| `Content-Type: application/json` | 告訴伺服器 body 是 JSON | 送表單格式、JSON 有語法錯誤 |
| `Accept` | 期望的回應格式 | 串流時應為 `text/event-stream` |

### base URL 的坑

不同供應商的 `base_url` 慣例不同：

| 供應商 | base URL | 備註 |
| --- | --- | --- |
| OpenAI | `https://api.openai.com/v1` | 路徑含 `/v1` |
| DeepSeek | `https://api.deepseek.com/v1` | 相容 OpenAI 格式 |
| Groq | `https://api.groq.com/openai/v1` | 路徑含 `/openai/v1` |
| Ollama | `http://localhost:11434/v1` | 本機、無需金鑰驗證 |
| vLLM | `http://localhost:8000/v1` | 自架 |
| Azure OpenAI | `https://<resource>.openai.azure.com/openai/deployments/<deployment>` | 路徑與認證方式不同 |

本書的慣例是：`OPENAI_BASE_URL` **不包含** `/chat/completions`，程式負責接上。這樣換供應商只要改一個環境變數。

## 2.3 請求 JSON 解剖

```json
{
  "model": "gpt-4o-mini",
  "messages": [
    {"role": "system", "content": "你是個簡潔的技術解說員。"},
    {"role": "user", "content": "用一句話解釋什麼是 API。"}
  ],
  "temperature": 0.7,
  "max_tokens": 200
}
```

| 欄位 | 必要 | 說明 |
| --- | --- | --- |
| `model` | 是 | 模型識別碼。不同供應商的名字不通用。 |
| `messages` | 是 | 對話陣列，順序即時間順序。第 3 章會詳細講。 |
| `temperature` | 否 | 取樣隨機性，0–2。第 4 章。 |
| `max_tokens` | 否 | 回應長度上限。新模型可能改名 `max_completion_tokens`。 |
| `tools` | 否 | 可用的工具清單。第 5 章。 |
| `stream` | 否 | 是否用 SSE 串流。第 4 章。 |
| `response_format` | 否 | 要求 JSON 或 JSON Schema。第 4 章。 |

### 一個常見誤解：`messages` 不是「指令」

`messages` 是一個**對話紀錄**，不是函式參數。模型會把它當成「到目前為止發生過的事」，而不是「現在要執行的命令」。這個差別在後面設計 system prompt 與工具結果時很重要。

### 為什麼不用 GET

因為請求要帶一整段對話，而且可能很長。GET 的 URL 長度有限制，內容也會出現在日誌與瀏覽器歷史裡。用 POST + JSON body 是標準做法。

## 2.4 回應 JSON 解剖

真實回應（簡化過）：

```json
{
  "id": "chatcmpl-9xYz...",
  "object": "chat.completion",
  "created": 1730000000,
  "model": "gpt-4o-mini-2024-07-18",
  "choices": [
    {
      "index": 0,
      "message": {
        "role": "assistant",
        "content": "API 是兩個程式之間約定好的介面……"
      },
      "finish_reason": "stop"
    }
  ],
  "usage": {
    "prompt_tokens": 32,
    "completion_tokens": 41,
    "total_tokens": 73
  }
}
```

| 欄位 | 意義 | 你該拿它做什麼 |
| --- | --- | --- |
| `id` | 這次請求的唯一識別碼 | 記錄到 log，報問題時給供應商 |
| `model` | 實際使用的模型版本 | 確認沒有被路由到別的版本 |
| `choices` | 候選回覆陣列 | 通常只有一個；`n>1` 時才有多個 |
| `message.role` | 固定是 `assistant` | 存回歷史時要用 |
| `message.content` | 文字內容 | 顯示給使用者 |
| `finish_reason` | 為什麼停下來 | 控制流程的關鍵 |
| `usage` | token 用量 | 計費、預算、除錯 |

### `finish_reason` 的五種結局

| 值 | 意思 | 處理方式 |
| --- | --- | --- |
| `stop` | 正常結束 | 直接使用 |
| `length` | 達到 `max_tokens` | 回應被截斷；考慮加長或分段 |
| `tool_calls` | 模型要求呼叫工具 | 執行動作，把結果送回（第 5 章） |
| `content_filter` | 被安全過濾 | 告知使用者，不要重試同樣內容 |
| `function_call` | 舊版單一函式呼叫 | 相容用；新 API 多用 `tool_calls` |

**只看 `content` 而不看 `finish_reason`，是新手最常見的 bug。** 回應看起來有內容，其實被截斷了；或 `content` 是 `null`，因為模型要呼叫工具。

## 2.5 用 20 行寫一個 client

不需要 SDK。Python 標準函式庫的 `urllib` 就夠：

```python
import json
import os
import urllib.request

def chat(messages: list[dict], model: str = "gpt-4o-mini") -> dict:
    base = os.environ.get("OPENAI_BASE_URL", "https://api.openai.com/v1")
    key = os.environ["OPENAI_API_KEY"]
    body = json.dumps({"model": model, "messages": messages}).encode()
    req = urllib.request.Request(
        f"{base}/chat/completions",
        data=body,
        headers={
            "Content-Type": "application/json",
            "Authorization": f"Bearer {key}",
        },
        method="POST",
    )
    with urllib.request.urlopen(req, timeout=60) as resp:
        return json.loads(resp.read())

data = chat([{"role": "user", "content": "用一句話解釋什麼是 API。"}])
print(data["choices"][0]["message"]["content"])
```

這 20 行就是 SDK 的核心。剩下的差異是：錯誤處理、重試、型別、串流、逾時。

### 本書的版本

`code/lib/llm.py` 把上面這段工程化：

- `build_payload()`：只把有值的參數放進 JSON，避免送 `null`。
- `_request()`：統一 header 與 URL。
- `_read_error()`：把供應商的錯誤 JSON 轉成 `LLMError`。
- `chat()`：非串流。
- `stream_chat()`：串流（第 4 章）。
- mock 模式：沒有金鑰也能回傳同形狀的 JSON。

完整範例在 `code/ch02_hello/main.py`：

```python
response = chat(messages, config=cfg, temperature=0.7, max_tokens=200)
choice = response["choices"][0]
print(choice["message"]["content"])
print(choice["finish_reason"])
print(response["usage"])
```

執行結果（mock 模式）：

```
端點：https://api.openai.com/v1
模型：gpt-4o-mini
模式：mock（離線）
------------------------------------------------------------
API 是兩個程式之間事先約定好的介面：你送出符合格式的請求，
對方回傳可預期的結果。它把「怎麼做」藏在服務裡，只暴露
「可以做什麼」。
------------------------------------------------------------
finish_reason = stop
usage = {"prompt_tokens": 25, "completion_tokens": 33, "total_tokens": 58}
```

加上 `--raw` 可以看到完整 JSON，這在對照供應商差異時很有用：

```bash
python ch02_hello/main.py --raw
```

## 2.6 錯誤處理：哪些能重試，哪些不能

`urllib` 遇到 4xx/5xx 會丟 `HTTPError`。錯誤 body 通常是 JSON：

```json
{
  "error": {
    "message": "Incorrect API key provided: sk-xxx",
    "type": "invalid_request_error",
    "code": "invalid_api_key"
  }
}
```

| 狀態碼 | 意義 | 能重試？ | 你該做什麼 |
| --- | --- | --- | --- |
| 400 | 請求格式錯誤 | ❌ | 檢查 JSON、參數名、模型是否支援該功能 |
| 401 | 金鑰無效或過期 | ❌ | 換金鑰；不要重送 |
| 403 | 無權限（地區、模型、專案） | ❌ | 檢查帳號權限 |
| 404 | 端點或模型不存在 | ❌ | 檢查 base URL 與 model 名稱 |
| 413 | 請求太大 | ❌ | 縮短上下文（第 3 章） |
| 429 | 速率限制或額度用完 | ⚠️ | 看 `Retry-After`；區分「暫時限流」與「沒錢」 |
| 500/502/503 | 供應商內部錯誤 | ✅ | 指數退避重試 |
| 連線逾時 | 網路問題 | ✅ | 重試，但要有上限 |

### 重試的三個原則

1. **只重試可重試的錯誤。** 400 重試一百次也不會變對。
2. **要有上限與退避。** 1s → 2s → 4s，加上隨機抖動，避免同時重送。
3. **注意副作用。** 如果這次呼叫已經觸發了工具（例如寄信），重試可能重複執行。第 12 章會談冪等性。

`code/lib/llm.py` 的 `LLMError` 提供 `retryable` 屬性與 `retry_after`：

```python
try:
    response = chat(messages)
except LLMError as exc:
    if exc.retryable:
        wait = float(exc.retry_after or 2)
        ...
    else:
        raise
```

本書 Part 1 **不自動重試**，目的是讓你看見錯誤。第 12 章才會加上完整的退避策略。

## 2.7 SDK 到底做了什麼

以官方 Python SDK 為例：

```python
from openai import OpenAI

client = OpenAI()  # 讀 OPENAI_API_KEY、OPENAI_BASE_URL
resp = client.chat.completions.create(
    model="gpt-4o-mini",
    messages=[{"role": "user", "content": "你好"}],
    timeout=30,
)
print(resp.choices[0].message.content)
print(resp.usage.total_tokens)
```

它幫你做了：

| 功能 | 說明 | 本書是否實作 |
| --- | --- | --- |
| 認證 | 自動讀環境變數、加 `Bearer` | ✅ |
| 序列化 | dict → JSON、回應 → 物件 | ✅（回傳 dict） |
| 型別 | `ChatCompletion` 等 dataclass／Pydantic | ❌（教學用 dict 更透明） |
| 重試 | 429/5xx 自動退避 | 第 12 章 |
| 串流 | `stream=True` 回傳迭代器 | 第 4 章 |
| 逾時 | 連線與讀取分開設定 | ✅（單一逾時） |
| 錯誤 | 把 HTTP 錯誤轉成例外型別 | ✅（`LLMError`） |
| 多供應商 | 換 `base_url` 即可 | ✅ |

**SDK 沒有做的事**：它不會幫你決定要不要呼叫工具、不會幫你管理上下文、不會幫你判斷回應是否正確。那些是 Agent 的工作，也是本書的主體。

## 2.8 接上其他供應商

因為多數供應商都提供 OpenAI 相容層，切換通常只要改三個環境變數：

```bash
# DeepSeek
export OPENAI_BASE_URL="https://api.deepseek.com/v1"
export OPENAI_MODEL="deepseek-chat"

# Groq
export OPENAI_BASE_URL="https://api.groq.com/openai/v1"
export OPENAI_MODEL="llama-3.3-70b-versatile"

# 本機 Ollama
export OPENAI_BASE_URL="http://localhost:11434/v1"
export OPENAI_API_KEY="ollama"
export OPENAI_MODEL="qwen2.5:7b"
```

但「相容」不等於「完全相同」。常見差異：

| 差異 | 影響 |
| --- | --- |
| 模型名稱不同 | 換供應商一定要換 `model` |
| `max_tokens` 上限不同 | 設太大會被 400 拒絕 |
| 是否支援 `tools` | 不支援就只能用 prompt 模擬（第 5 章） |
| 是否支援 `response_format` | 不支援就要自己解析與驗證 |
| `usage` 欄位可能缺漏 | 成本估算要寫 fallback |
| 串流 chunk 格式略有差異 | 解析器要容忍缺欄位 |

Anthropic 與 Gemini 的原生 API 格式不同（端點、角色名稱、工具 schema 都不同），第 5 章會做對照。本書主線用 OpenAI 相容層，因為它是目前最通用的「共同語言」。

## 2.9 重點回顧

1. 一次呼叫就是一個 `POST /chat/completions`，帶 `Authorization` 與 JSON body。
2. 請求的核心是 `model` 與 `messages`；其他都是可選的控制參數。
3. 回應要看 `choices[0].message.content`、`finish_reason` 與 `usage`，不能只看文字。
4. `finish_reason` 告訴你「為什麼停」，是控制流程的依據。
5. 400/401/404 不要重試；429/5xx/網路錯誤才考慮退避重試。
6. SDK 是便利層，不是協定；看懂 HTTP 就能自己實作，也能跨供應商。
7. 「OpenAI 相容」是共通語言，但模型名稱、參數上限、功能支援仍有差異。

## 2.10 練習

1. **（觀察）** 執行 `python ch02_hello/main.py --raw`，把完整回應 JSON 貼出來，標出 `finish_reason`、`usage`、`model` 三個欄位。
2. **（修改）** 把 `max_tokens` 改成 5，觀察 `finish_reason` 變成什麼，以及內容是否被截斷。
3. **（錯誤）** 故意把金鑰改錯一個字元，記錄狀態碼與錯誤訊息。再故意把模型名稱改錯，比較兩者差異。
4. **（跨供應商）** 用 Ollama 或 DeepSeek 跑同一支程式，列出你改了哪些環境變數。
5. **（實作）** 不看本書的 `lib/llm.py`，自己用 `urllib` 寫一個 `chat()`，加上 429 時讀取 `Retry-After` 的邏輯。

> 下一章：為什麼模型「記得」上一句話？答案會讓你重新思考整個對話系統的設計。

---

[← 第 1 章：什麼是 Agent](ch01-什麼是Agent.md)　｜　[回目錄](README.md)　｜　[第 3 章：訊息、角色與上下文 →](ch03-訊息角色與上下文.md)
