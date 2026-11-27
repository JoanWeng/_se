"""第 2 章：第一次 API 呼叫。

執行：
    cd code
    python ch02_hello/main.py
    python ch02_hello/main.py --raw      # 印出完整回應 JSON
    MOCK=1 python ch02_hello/main.py     # 強制離線假回應
"""

from __future__ import annotations

import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from lib.config import load_config  # noqa: E402
from lib.llm import LLMError, chat  # noqa: E402


def main() -> int:
    show_raw = "--raw" in sys.argv
    cfg = load_config()

    print(f"端點：{cfg.base_url}")
    print(f"模型：{cfg.model}")
    print(f"模式：{'mock（離線）' if cfg.mock else 'live'}")
    print("-" * 60)

    messages = [
        {"role": "system", "content": "你是個簡潔的技術解說員，回答不超過三句話。"},
        {"role": "user", "content": "用一句話解釋什麼是 API。"},
    ]

    try:
        response = chat(messages, config=cfg, temperature=0.7, max_tokens=200)
    except LLMError as exc:
        print(f"呼叫失敗：{exc}", file=sys.stderr)
        if exc.retry_after:
            print(f"建議等待：{exc.retry_after} 秒", file=sys.stderr)
        return 1

    choice = response["choices"][0]
    print(choice["message"]["content"])
    print("-" * 60)
    print(f"finish_reason = {choice['finish_reason']}")
    print(f"usage = {json.dumps(response['usage'], ensure_ascii=False)}")

    if show_raw:
        print("-" * 60)
        print(json.dumps(response, ensure_ascii=False, indent=2))

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
