"""Bulk-set SoundClass/Attenuation on all imported SFX SoundWaves; set Looping on the charge loop.

Usage: python -I bulk_set_sfx.py           # all 85 waves + loop flag
       python -I bulk_set_sfx.py saveonly  # just save everything
"""
import json
import subprocess
import sys
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
SESSION = (TOOLS / "mcp_session.txt").read_text().strip()
URL = "http://127.0.0.1:8000/mcp"
GEN = TOOLS.parent / "GeneratedSFX"

SFX_ROOT = "/Game/ActionDemo/Audio/SFX"
SC_SFX = "/Game/ActionDemo/Audio/SC_SFX.SC_SFX"
ATT = "/Game/ActionDemo/Audio/ATT_Combat3D.ATT_Combat3D"
LOOP_WAVE = "Player/SFX_Player_Charge_Loop"

_id = 1000


def mcp(toolset: str, tool: str, args: dict):
    global _id
    _id += 1
    body = json.dumps({"jsonrpc": "2.0", "id": _id, "method": "tools/call",
                       "params": {"name": "call_tool", "arguments": {
                           "toolset_name": toolset, "tool_name": tool, "arguments": args}}})
    r = subprocess.run(
        ["curl.exe", "-s", "--max-time", "60", "-X", "POST", URL,
         "-H", "Content-Type: application/json",
         "-H", "Accept: application/json, text/event-stream",
         "-H", f"Mcp-Session-Id: {SESSION}",
         "--data-binary", body],
        capture_output=True, text=True, timeout=70)
    out = r.stdout.strip()
    if not out:
        raise RuntimeError(f"empty response for {tool}")
    resp = json.loads(out)
    if "error" in resp:
        raise RuntimeError(resp["error"])
    return json.loads(resp["result"]["content"][0]["text"]).get("returnValue")


def set_props(ref_path: str, values: dict) -> bool:
    return mcp("editor_toolset.toolsets.object.ObjectTools", "set_properties",
               {"instance": {"refPath": ref_path},
                "values": json.dumps(values)}) is True


def get_props(ref_path: str, props: list):
    return mcp("editor_toolset.toolsets.object.ObjectTools", "get_properties",
               {"instance": {"refPath": ref_path}, "properties": props})


def main() -> int:
    wavs = sorted(GEN.rglob("*.wav"))
    fail = []
    for i, w in enumerate(wavs, 1):
        rel = w.relative_to(GEN).as_posix()[:-4]        # Player/SFX_Player_Dodge
        name = w.stem
        obj = f"{SFX_ROOT}/{rel}.{name}"
        values = {"soundClassObject": SC_SFX, "attenuationSettings": ATT}
        if rel == LOOP_WAVE:
            values["bLooping"] = True
        try:
            if not set_props(obj, values):
                fail.append((rel, "set returned false"))
                continue
            got = mcp("editor_toolset.toolsets.object.ObjectTools", "get_properties",
                      {"instance": {"refPath": obj},
                       "properties": ["soundClassObject", "attenuationSettings"]})
            if isinstance(got, str):
                got = json.loads(got)
            sc = got.get("soundClassObject", {}).get("refPath", "") if isinstance(got, dict) else ""
            at = got.get("attenuationSettings", {}).get("refPath", "") if isinstance(got, dict) else ""
            if SC_SFX not in sc or ATT not in at:
                fail.append((rel, f"readback sc={sc} at={at}"))
            if rel == LOOP_WAVE:
                loop = mcp("editor_toolset.toolsets.object.ObjectTools", "get_properties",
                           {"instance": {"refPath": obj}, "properties": ["bLooping"]})
                if isinstance(loop, str):
                    loop = json.loads(loop).get("bLooping")
                if loop is not True:
                    fail.append((rel, f"bLooping={loop}"))
        except Exception as e:
            fail.append((rel, str(e)[:120]))
        if i % 10 == 0:
            print(f"  {i}/{len(wavs)}")
    print(f"set ok={len(wavs)-len(fail)}/{len(wavs)}")
    for f in fail:
        print("FAIL:", f)

    # save in batches
    assets = [f"{SFX_ROOT}/{w.relative_to(GEN).as_posix()[:-4]}" for w in wavs]
    for i in range(0, len(assets), 20):
        chunk = assets[i:i+20]
        mcp("editor_toolset.toolsets.asset.AssetTools", "save_assets",
            {"asset_paths": chunk})
        print(f"saved {min(i+20, len(assets))}/{len(assets)}")
    return 1 if fail else 0


if __name__ == "__main__":
    sys.exit(main())
