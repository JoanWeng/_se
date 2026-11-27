# MiniAgent 範例程式（Part 1）

對應《從 LLM API 到 Agent》第 2–5 章。**只用 Python 標準函式庫**，不需要 `pip install`。

## 需求

- Python 3.11 以上
- 一個 OpenAI 相容端點（OpenAI、DeepSeek、Groq、Ollama、vLLM 皆可）

## 快速開始

```bash
cd code

# 1. 沒有金鑰也能跑：自動使用 mock
python ch02_hello/main.py

# 2. 接真實模型
export OPENAI_API_KEY="sk-..."
export OPENAI_MODEL="gpt-4o-mini"
python ch02_hello/main.py
```

> 也可以用 `OPENAI_BASE_URL` 指向其他相容服務。例如本機 Ollama：
>
> ```bash
> export OPENAI_BASE_URL="http://localhost:11434/v1"
> export OPENAI_API_KEY="ollama"      # 隨便填，Ollama 不驗證
> export OPENAI_MODEL="qwen2.5:7b"
> ```

## 環境變數

| 變數 | 預設 | 說明 |
| --- | --- | --- |
| `OPENAI_API_KEY` | 空 | 沒有值時自動進入 mock 模式 |
| `OPENAI_BASE_URL` | `https://api.openai.com/v1` | 不含 `/chat/completions` |
| `OPENAI_MODEL` | `gpt-4o-mini` | 請改成你帳號可用的模型 |
| `LLM_TIMEOUT` | `60` | 單次請求逾時秒數 |
| `MOCK` | 自動 | `1` 強制 mock、`0` 強制連線 |

## 範例索引

| 章 | 檔案 | 主題 |
| --- | --- | --- |
| 2 | `ch02_hello/main.py` | 最小 API 呼叫、`--raw` 看完整 JSON |
| 3 | `ch03_repl/main.py` | 多輪對話、歷史滑動視窗 |
| 4 | `ch04_stream/stream.py` | SSE 串流、TTFT 量測 |
| 4 | `ch04_stream/structured.py` | JSON Schema 輸出與驗證重試 |
| 5 | `ch05_tools/tool_loop.py` | Function Calling、平行工具呼叫 |

## 目錄

```
code/
├── lib/
│   ├── config.py   環境變數
│   ├── llm.py      chat / stream_chat / LLMError
│   ├── sse.py      SSE 解析
│   └── mock.py     離線假回應
├── ch02_hello/
├── ch03_repl/
├── ch04_stream/
└── ch05_tools/
```

## 常見問題

**`ModuleNotFoundError: No module named 'lib'`**
請從 `code/` 目錄執行，或直接執行 `python code/ch02_hello/main.py`（腳本會自動把
`code/` 加進 `sys.path`）。

**一直拿到「（mock）」開頭的回覆**
代表沒有讀到 `OPENAI_API_KEY`。用 `echo $OPENAI_API_KEY` 確認，或明確設定 `MOCK=0`
讓程式在沒有金鑰時報錯，而不是安靜地使用假資料。

**429 / rate limit**
本書的 client 不會自動重試。第 12 章會實作退避重試；現在請先讀錯誤訊息與
`Retry-After`，不要無腦重送。
