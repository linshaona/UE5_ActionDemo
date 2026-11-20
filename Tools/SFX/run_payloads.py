"""Execute a list of MCP set_properties jobs with readback verification + save.

Usage: python -I run_payloads.py <stage>
  stage = cue | bp
Reads the payload lines emitted by emit_payloads.py (same directory), executes
each via curl against the MCP endpoint, verifies the property non-None via
get_properties, then saves all touched assets.
"""
import json
import re
import subprocess
import sys
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
SESSION = (TOOLS / "mcp_session.txt").read_text().strip()
URL = "http://127.0.0.1:8000/mcp"

_id = 5000


def mcp_raw(payload: str) -> str:
    r = subprocess.run(
        ["curl.exe", "-s", "--max-time", "60", "-X", "POST", URL,
         "-H", "Content-Type: application/json",
         "-H", "Accept: application/json, text/event-stream",
         "-H", f"Mcp-Session-Id: {SESSION}",
         "--data-binary", payload],
        capture_output=True, text=True, timeout=70)
    return r.stdout.strip()


def parse_payloads(stage: str):
    script = Path(__file__).parent / "emit_payloads.py"
    out = subprocess.run([sys.executable, str(script), stage],
                         capture_output=True, text=True).stdout
    jobs = []
    current_comment = None
    for line in out.splitlines():
        line = line.strip()
        if line.startswith("# ") and "<-" in line:
            current_comment = line[2:]
        elif line.startswith("{"):
            jobs.append((current_comment, line))
    return jobs


def main() -> int:
    stage = sys.argv[1] if len(sys.argv) > 1 else "cue"
    jobs = parse_payloads(stage)
    ok, fail = 0, []
    touched = set()
    for comment, payload in jobs:
        try:
            resp = json.loads(mcp_raw(payload))
            args = resp["result"]["content"][0]["text"]
            ret = json.loads(args).get("returnValue")
            if ret is not True:
                fail.append((comment, f"set returned {ret} / {args[:150]}"))
                continue
            # extract refPath + property for readback
            inner = json.loads(payload)["params"]["arguments"]["arguments"]
            ref = inner["instance"]["refPath"]
            values = json.loads(inner["values"])
            props = list(values.keys())
            rb_raw = json.loads(mcp_raw(json.dumps({
                "jsonrpc": "2.0", "id": 99, "method": "tools/call",
                "params": {"name": "call_tool", "arguments": {
                    "toolset_name": "editor_toolset.toolsets.object.ObjectTools",
                    "tool_name": "get_properties",
                    "arguments": {"instance": {"refPath": ref},
                                  "properties": props}}}})))
            rb = json.loads(rb_raw["result"]["content"][0]["text"]).get("returnValue")
            if isinstance(rb, str):
                rb = json.loads(rb)
            bad = []
            for p in props:
                v = rb.get(p)
                # object-reference props read back as dict with refPath or 'None'
                if v is None or (isinstance(v, str) and v == "None") or v == {}:
                    bad.append(p)
                if isinstance(v, dict) and v.get("refPath", "None") == "None":
                    bad.append(p)
            if bad:
                fail.append((comment, f"readback None for {bad}"))
            else:
                ok += 1
                touched.append if False else None
                asset = ref.split(".Default__")[0]
                touched_set = getattr(main, "_touched", None)
            # collect asset path
            main._touched = getattr(main, "_touched", set())
            main._touched.add(ref.split(".Default__")[0])
        except Exception as e:
            fail.append((comment, str(e)[:150]))

    print(f"{stage}: ok={ok}/{len(jobs)}")
    for f in fail:
        print("FAIL:", f)

    if getattr(main, "_touched", None):
        assets = sorted(main._touched)
        for i in range(0, len(assets), 10):
            chunk = assets[i:i+10]
            mcp_raw(json.dumps({"jsonrpc": "2.0", "id": 98, "method": "tools/call",
                                "params": {"name": "call_tool", "arguments": {
                                    "toolset_name": "editor_toolset.toolsets.asset.AssetTools",
                                    "tool_name": "save_assets",
                                    "arguments": {"asset_paths": chunk}}}}))
            print(f"saved {min(i+10, len(assets))}/{len(assets)}")
    return 1 if fail else 0


if __name__ == "__main__":
    sys.exit(main())
