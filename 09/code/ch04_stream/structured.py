"""第 4 章：結構化輸出（JSON Schema）與驗證後重試。

執行：
    cd code
    python ch04_stream/structured.py
"""

from __future__ import annotations

import json
import sys
from pathlib import Path
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from lib.config import load_config  # noqa: E402
from lib.llm import LLMError, chat  # noqa: E402

BOOK_SCHEMA: dict[str, Any] = {
    "type": "object",
    "properties": {
        "title": {"type": "string", "description": "書名"},
        "author": {"type": "string", "description": "作者"},
        "year": {"type": "integer", "description": "出版年"},
        "tags": {"type": "array", "items": {"type": "string"}},
    },
    "required": ["title", "author", "year", "tags"],
    "additionalProperties": False,
}

TYPES = {
    "string": str,
    "integer": int,
    "number": (int, float),
    "boolean": bool,
    "array": list,
    "object": dict,
}


def validate(value: Any, schema: dict[str, Any]) -> list[str]:
    """極簡驗證器：只檢查 required、type 與 array items。"""
    errors: list[str] = []
    expected = schema.get("type")
    if expected in TYPES and not isinstance(value, TYPES[expected]):
        return [f"預期 {expected}，實際是 {type(value).__name__}"]

    if expected == "object":
        for key in schema.get("required", []):
            if key not in value:
                errors.append(f"缺少必要欄位：{key}")
        for key, sub_schema in (schema.get("properties") or {}).items():
            if key in value:
                errors.extend(f"{key}.{e}" for e in validate(value[key], sub_schema))

    if expected == "array" and schema.get("items"):
        for index, item in enumerate(value):
            errors.extend(f"[{index}].{e}" for e in validate(item, schema["items"]))

    return errors


def ask_for_book(cfg, messages: list[dict[str, str]]) -> str:
    response = chat(
        messages,
        config=cfg,
        temperature=0,
        max_tokens=300,
        response_format={
            "type": "json_schema",
            "json_schema": {"name": "book", "strict": True, "schema": BOOK_SCHEMA},
        },
    )
    return response["choices"][0]["message"].get("content") or ""


def main() -> int:
    cfg = load_config()
    messages = [
        {"role": "system", "content": "你只輸出符合 schema 的 JSON，不要加任何說明文字。"},
        {"role": "user", "content": "用 JSON 描述《現代軟體工程》這本書，作者是陳鍾誠，2026 年出版。"},
    ]

    for attempt in range(1, 3):
        try:
            raw = ask_for_book(cfg, messages)
        except LLMError as exc:
            print(f"呼叫失敗：{exc}", file=sys.stderr)
            return 1

        try:
            data = json.loads(raw)
        except json.JSONDecodeError as exc:
            errors = [f"不是合法 JSON：{exc}"]
        else:
            errors = validate(data, BOOK_SCHEMA)

        if not errors:
            print(json.dumps(data, ensure_ascii=False, indent=2))
            print(f"\n第 {attempt} 次嘗試即通過驗證。")
            return 0

        print(f"第 {attempt} 次輸出不合格：{errors}")
        messages.append({"role": "assistant", "content": raw})
        messages.append(
            {
                "role": "user",
                "content": "上面的輸出有錯：" + "；".join(errors) + "。請只輸出修正後的 JSON。",
            }
        )

    print("重試兩次仍失敗，應停止並記錄，而不是無限重試。", file=sys.stderr)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
