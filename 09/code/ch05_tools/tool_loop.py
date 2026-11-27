"""第 5 章：Function Calling 與工具迴圈。

模型不會真的執行函式；它輸出「要呼叫哪個工具、參數是什麼」，
由我們的程式執行，再把結果用 role="tool" 送回模型。

執行：
    cd code
    python ch05_tools/tool_loop.py
"""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path
from typing import Any, Callable

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from lib.config import load_config  # noqa: E402
from lib.llm import LLMError, chat  # noqa: E402

TOOLS: list[dict[str, Any]] = [
    {
        "type": "function",
        "function": {
            "name": "get_weather",
            "description": "查詢指定城市目前的天氣。當使用者問天氣、溫度、下雨時使用。",
            "parameters": {
                "type": "object",
                "properties": {
                    "city": {"type": "string", "description": "城市名稱，例如：台北"},
                },
                "required": ["city"],
                "additionalProperties": False,
            },
        },
    },
    {
        "type": "function",
        "function": {
            "name": "calculate",
            "description": "計算一個數學算式。當需要精確算術時使用，不要心算。",
            "parameters": {
                "type": "object",
                "properties": {
                    "expression": {
                        "type": "string",
                        "description": "只含數字與 + - * / ( ) 的算式，例如：12*7",
                    },
                },
                "required": ["expression"],
                "additionalProperties": False,
            },
        },
    },
]


def get_weather(city: str) -> dict[str, Any]:
    return {"city": city, "temperature_c": 26, "condition": "多雲", "source": "mock-weather"}


def calculate(expression: str) -> dict[str, Any]:
    if not re.fullmatch(r"[0-9+\-*/(). ]+", expression):
        raise ValueError("算式只能包含數字與 + - * / ( )")
    result = eval(expression, {"__builtins__": {}}, {})  # noqa: S307（已用正規式限制字元）
    return {"expression": expression, "result": result}


REGISTRY: dict[str, Callable[..., dict[str, Any]]] = {
    "get_weather": get_weather,
    "calculate": calculate,
}


def run_tool(name: str, raw_arguments: str) -> dict[str, Any]:
    if name not in REGISTRY:
        return {"error": f"未知工具：{name}"}
    try:
        arguments = json.loads(raw_arguments or "{}")
    except json.JSONDecodeError as exc:
        return {"error": f"參數不是合法 JSON：{exc}"}
    try:
        return REGISTRY[name](**arguments)
    except TypeError as exc:
        return {"error": f"參數不符合 schema：{exc}"}
    except Exception as exc:  # 工具內部的任何錯誤都要回饋給模型
        return {"error": f"{type(exc).__name__}: {exc}"}


def main() -> int:
    cfg = load_config()
    messages: list[dict[str, Any]] = [
        {"role": "system", "content": "你可以使用工具。需要外部資訊或精確計算時就呼叫工具。"},
        {"role": "user", "content": "台北現在天氣如何？順便幫我算 12*7。"},
    ]

    for step in range(1, 6):
        print(f"\n=== step {step} ===")
        try:
            response = chat(
                messages,
                config=cfg,
                tools=TOOLS,
                tool_choice="auto",
                temperature=0,
                max_tokens=500,
            )
        except LLMError as exc:
            print(f"API 失敗：{exc}", file=sys.stderr)
            return 1

        choice = response["choices"][0]
        message = choice["message"]
        tool_calls = message.get("tool_calls") or []

        if not tool_calls:
            print("最終回答：")
            print(message.get("content") or "（空回應）")
            return 0

        print(f"模型要求呼叫 {len(tool_calls)} 個工具：")
        messages.append(message)  # 一定要把 assistant 的 tool_calls 存進歷史

        for call in tool_calls:
            function = call["function"]
            name = function["name"]
            arguments = function.get("arguments") or "{}"
            print(f"  - {name}({arguments})  id={call['id']}")

            result = run_tool(name, arguments)
            print(f"    結果：{json.dumps(result, ensure_ascii=False)}")

            messages.append(
                {
                    "role": "tool",
                    "tool_call_id": call["id"],
                    "content": json.dumps(result, ensure_ascii=False),
                }
            )

    print("\n達到最大步數，停止。這是預算護欄，不是錯誤。", file=sys.stderr)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
