"""第 4 章：串流輸出與首字延遲（TTFT）。

執行：
    cd code
    python ch04_stream/stream.py
"""

from __future__ import annotations

import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from lib.config import load_config  # noqa: E402
from lib.llm import LLMError, stream_chat  # noqa: E402


def main() -> int:
    cfg = load_config()
    messages = [
        {"role": "system", "content": "你是技術講師，用三個段落解釋概念。"},
        {"role": "user", "content": "解釋 LLM 的串流輸出為什麼能降低等待感。"},
    ]

    started = time.perf_counter()
    first_token_at: float | None = None
    usage: dict[str, int] | None = None
    finish_reason: str | None = None

    try:
        for chunk in stream_chat(messages, config=cfg, temperature=0.5, max_tokens=300):
            if chunk.get("usage"):
                usage = chunk["usage"]

            choices = chunk.get("choices") or []
            if not choices:
                continue

            choice = choices[0]
            if choice.get("finish_reason"):
                finish_reason = choice["finish_reason"]

            text = (choice.get("delta") or {}).get("content")
            if text:
                if first_token_at is None:
                    first_token_at = time.perf_counter()
                print(text, end="", flush=True)
    except LLMError as exc:
        print(f"\n串流失敗：{exc}", file=sys.stderr)
        return 1

    ended = time.perf_counter()
    print("\n" + "-" * 60)
    if first_token_at is not None:
        print(f"TTFT（首字延遲）：{(first_token_at - started) * 1000:.0f} ms")
    print(f"總耗時：{(ended - started) * 1000:.0f} ms")
    print(f"finish_reason = {finish_reason}")
    if usage:
        print(f"usage = {usage}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
