"""第 3 章：多輪對話 REPL。

示範「模型沒有記憶，歷史是你每次送進去的」。

指令：
    /history  顯示目前送出的 messages
    /reset    清空歷史
    /quit     離開
"""

from __future__ import annotations

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from lib.config import load_config  # noqa: E402
from lib.llm import LLMError, chat  # noqa: E402

SYSTEM_PROMPT = (
    "你是一個耐心、精確的 Python 助教。"
    "不確定的事情要說不確定，不要編造 API。"
)

MAX_MESSAGES = 20  # 不含 system，保留最近 20 則


def trim(messages: list[dict[str, str]], limit: int = MAX_MESSAGES) -> list[dict[str, str]]:
    """最簡單的滑動視窗：保留 system，其餘只留最近 limit 則。"""
    system = [m for m in messages if m["role"] == "system"]
    rest = [m for m in messages if m["role"] != "system"]
    return system + rest[-limit:]


def main() -> int:
    cfg = load_config()
    messages: list[dict[str, str]] = [{"role": "system", "content": SYSTEM_PROMPT}]

    print(f"MiniAgent REPL（{'mock' if cfg.mock else cfg.model}）")
    print("輸入訊息開始對話；/history、/reset、/quit 為指令。")

    while True:
        try:
            user = input("\n你 > ").strip()
        except (EOFError, KeyboardInterrupt):
            print()
            break

        if not user:
            continue
        if user == "/quit":
            break
        if user == "/reset":
            messages = [{"role": "system", "content": SYSTEM_PROMPT}]
            print("（歷史已清空）")
            continue
        if user == "/history":
            for index, message in enumerate(messages):
                content = message.get("content") or ""
                print(f"{index:02d} {message['role']:9s} {content[:70]}")
            continue

        messages.append({"role": "user", "content": user})
        messages = trim(messages)

        try:
            response = chat(messages, config=cfg, temperature=0.3, max_tokens=400)
        except LLMError as exc:
            print(f"（錯誤）{exc}")
            messages.pop()  # 失敗的使用者訊息不要留在歷史裡
            continue

        reply = response["choices"][0]["message"].get("content") or ""
        messages.append({"role": "assistant", "content": reply})

        usage = response["usage"]
        print(f"\n助理 > {reply}")
        print(
            f"（本輪 tokens：prompt={usage['prompt_tokens']}, "
            f"completion={usage['completion_tokens']}, "
            f"history={len(messages)} 則）"
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
