"""Aggregate local Codex usage counters. Never export chat content or tool arguments."""

import argparse
import json
from datetime import datetime
from pathlib import Path


def aggregate(source, first, last=None):
    baseline = current = {}
    turn = 0
    times = []
    counts = dict(usage_updates=0, tool_calls=0, user_messages=0)
    for line in source:
        event = json.loads(line)
        x = event.get("payload", {})
        if event["type"] == "event_msg" and x.get("type") == "task_started":
            turn += 1
            if turn == first:
                baseline = current.copy()
        if last and turn > last:
            break
        if event["type"] == "event_msg" and x.get("type") == "token_count" and x.get("info"):
            usage = x["info"]["total_token_usage"]
            if usage != current and turn >= first:
                counts["usage_updates"] += 1
                times.append(datetime.fromisoformat(event["timestamp"].replace("Z", "+00:00")))
            current = usage
        if turn >= first:
            counts["tool_calls"] += int(x.get("type") in ("function_call", "custom_tool_call"))
            counts["user_messages"] += int(
                event["type"] == "event_msg"
                and (
                    x.get("type") == "user_message"
                    or (
                        x.get("type") == "item_completed"
                        and x.get("item", {}).get("type", "").lower() == "usermessage"
                    )
                )
            )
            if event["type"] == "event_msg" and x.get("type") == "task_started":
                times.append(datetime.fromisoformat(event["timestamp"].replace("Z", "+00:00")))
    if not times or not counts["usage_updates"]:
        raise ValueError("No usage records in requested turns")
    values = {
        k: v - baseline.get(k, 0)
        for k, v in current.items()
        if k
        in (
            "input_tokens",
            "output_tokens",
            "cached_input_tokens",
            "cache_write_input_tokens",
            "total_tokens",
        )
    }
    values["uncached_input_tokens"] = values["input_tokens"] - values["cached_input_tokens"]
    if values["input_tokens"] + values["output_tokens"] != values["total_tokens"] or min(values.values()) < 0:
        raise ValueError("Invalid cumulative counters")
    return dict(
        start_utc=times[0].isoformat(),
        through_utc=times[-1].isoformat(),
        elapsed_s=(times[-1] - times[0]).total_seconds(),
        **counts,
        **values
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("log", type=Path)
    p.add_argument("--first", type=int, required=True, help="First included turn, 1-based")
    p.add_argument("--last", type=int)
    args = p.parse_args()
    with args.log.open() as f:
        print(json.dumps(aggregate(f, args.first, args.last), indent=2))
