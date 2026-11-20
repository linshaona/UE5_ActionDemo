"""Batch-move flattened SFX SoundWaves into their subfolder structure via MCP."""
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GEN = ROOT / "GeneratedSFX"
SESSION = (Path(__file__).resolve().parents[1] / "mcp_session.txt").read_text().strip()
URL = "http://127.0.0.1:8000/mcp"

MCP_ROOT = "/Game/ActionDemo/Audio/SFX"
# GeneratedSFX subdirectory -> asset subdirectory (identical layout)
SKIP = {"_manifest.csv", "COVERAGE.md", "HANDOFF.md", "HANDOFF_PROMPT.md", "_contact_sheet.png"}


def mcp_call(payload: str) -> str:
    r = subprocess.run(
        ["curl.exe", "-s", "--max-time", "30", "-X", "POST", URL,
         "-H", "Content-Type: application/json",
         "-H", "Accept: application/json, text/event-stream",
         "-H", f"Mcp-Session-Id: {SESSION}",
         "--data-binary", payload],
        capture_output=True, text=True, timeout=40,
    )
    return r.stdout


def move(src: str, dst: str) -> bool:
    body = json.dumps({"jsonrpc": "2.0", "id": 1, "method": "tools/call",
                       "params": {"name": "call_tool", "arguments": {
                           "toolset_name": "editor_toolset.toolsets.asset.AssetTools",
                           "tool_name": "move",
                           "arguments": {"path": src, "new_path": dst}}}})
    out = mcp_call(body)
    try:
        resp = json.loads(out)
        txt = resp["result"]["content"][0]["text"]
        return json.loads(txt).get("returnValue") is True
    except Exception:
        print(f"  RAW: {out[:200]}")
        return False


def main() -> int:
    wavs = sorted(GEN.rglob("*.wav"))
    ok, fail = 0, []
    for w in wavs:
        rel = w.relative_to(GEN).as_posix()          # e.g. Player/SFX_Player_Dodge.wav
        name = w.stem
        dst = f"{MCP_ROOT}/{rel[:-4]}"               # strip .wav
        src = f"{MCP_ROOT}/{name}"
        if move(src, dst):
            ok += 1
        else:
            fail.append(rel)
    print(f"moved ok={ok}/{len(wavs)}")
    for f in fail:
        print("FAIL:", f)
    return 0 if not fail else 1


if __name__ == "__main__":
    sys.exit(main())
