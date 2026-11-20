"""Emit ready-to-paste MCP payloads for the SFX wiring tasks.

Reads _manifest.csv and prints the exact ObjectTools.set_properties calls for
every cue and blueprint slot described in HANDOFF.md, so an agent executing the
handoff does not have to hand-build 34 JSON payloads (each of which must be a
*string* containing escaped JSON - the single easiest thing to get wrong).

Usage:
    python emit_payloads.py            # all stages
    python emit_payloads.py cue        # F2 only
    python emit_payloads.py bp         # F3 only
    python emit_payloads.py check      # verify slots against the manifest
"""
import csv
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
MANIFEST = os.path.join(ROOT, "GeneratedSFX", "_manifest.csv")

# SoundWave assets live here after F1 import
SFX_ROOT = "/Game/ActionDemo/Audio/SFX"

# ---------------------------------------------------------------------------
# F2: gameplay cue slots  (cue path, property, source wav relpath)
# ---------------------------------------------------------------------------
CUE_JOBS = [
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Player/GC_Combat_HitReact",
     "hitSound", "Player/SFX_Player_Hit_Light_01"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Player/GC_Death",
     "deathSound", "Player/SFX_Player_Death"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Player/GC_Combat_Knockdown_Player",
     "knockdownSound", "Player/SFX_Player_Knockdown"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Player/GC_Combat_Knockup_Player",
     "knockupSound", "Player/SFX_Player_Knockup"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Player/GC_Combat_Revive",
     "reviveSound", "Player/SFX_Player_Revive"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Player/GC_Combat_DrinkPotion",
     "healSound", "Player/SFX_Player_Drink"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Player/GC_PerfectDodge",
     "perfectDodgeSound", "Player/SFX_Player_PerfectDodge"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Player/GC_WeaponSwitchMode",
     "switchSound", "Player/SFX_Player_WeaponSwitch_Blue"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Enemy/Area1/GC_HitReact_Boris",
     "hitSound", "Enemy/Area1_Boris/SFX_Boris_Hit"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Enemy/Area2/GC_HitReact_Crunch",
     "hitSound", "Enemy/Area2_Crunch/SFX_Crunch_Hit"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Enemy/Area2/GC_HitReact_Wraith",
     "hitSound", "Enemy/Area2_Wraith/SFX_Wraith_Hit"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Enemy/GC_HitReact_NormalEnemy",
     "hitSound", "Enemy/Common/SFX_Enemy_Hit_Light"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Enemy/Area1/GC_Combat_Dead_Enemy_Area1_Boss",
     "deathSound", "Enemy/Area1_Boris/SFX_Boris_Death"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Enemy/Area2/GC_Combat_Dead_Crunch",
     "deathSound", "Enemy/Area2_Crunch/SFX_Crunch_Death"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Enemy/Area2/GC_Combat_Dead_Wraith",
     "deathSound", "Enemy/Area2_Wraith/SFX_Wraith_Death"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Enemy/GC_Combat_Dead_Enemy",
     "deathSound", "Enemy/Common/SFX_Enemy_Death"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Enemy/Area1/GC_Combat_Knockdown_Enemy_Area1_Boss",
     "knockdownSound", "Enemy/Area1_Boris/SFX_Boris_Knockdown"),
    # shared by Crunch and Wraith; pick Crunch, see HANDOFF note
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Enemy/Area2/GC_Combat_Knockdown_Enemy_Area2_Boss",
     "knockdownSound", "Enemy/Area2_Crunch/SFX_Crunch_Knockdown"),
    ("/Game/ActionDemo/AbilitySystem/GameplayCue/Enemy/GC_Combat_Knockdown_Enemy",
     "knockdownSound", "Enemy/Common/SFX_Enemy_Knockdown"),
]

# ---------------------------------------------------------------------------
# F3: projectile / damage actor slots
# property availability verified with list_properties:
#   BP_Shockwave                     -> waveSound only
#   BP_BorisSlamImpact               -> mute/hit/blocked + explosion
#   BP_ExploreProjectile_Remote      -> mute/hit/blocked + explosion + strikeLaunch
#   BP_ExploreProjectile_Middle      -> mute/hit/blocked + explosion
#   BP_Wave                          -> mute/hit/blocked only
# ---------------------------------------------------------------------------
BP_JOBS = [
    ("BP_EnemyProjectile_Normal", "muzzleSound", "Common/SFX_Energy_Muzzle_01"),
    ("BP_EnemyProjectile_Normal", "hitImpactSound", "Common/SFX_Energy_Hit_01"),
    ("BP_EnemyProjectile_Normal", "blockedImpactSound", "Common/SFX_Energy_Hit_Wall"),
    ("BP_EnemyProjectile_Heavy", "muzzleSound", "Common/SFX_Energy_Muzzle_02"),
    ("BP_EnemyProjectile_Heavy", "hitImpactSound", "Common/SFX_Energy_Hit_02"),
    ("BP_EnemyProjectile_Heavy", "blockedImpactSound", "Common/SFX_Energy_Hit_Wall"),
    ("BP_EnemyProjectile_Fast", "muzzleSound", "Enemy/Area2_Wraith/SFX_Wraith_Fire_02"),
    ("BP_EnemyProjectile_Fast", "hitImpactSound", "Common/SFX_Energy_Hit_02"),
    ("BP_ExploreProjectile_Middle", "muzzleSound", "Common/SFX_Energy_Muzzle_02"),
    ("BP_ExploreProjectile_Middle", "explosionSound", "Common/SFX_Explosion_Medium"),
    ("BP_ExploreProjectile_Remote", "strikeLaunchSound", "Common/SFX_Strike_Launch"),
    ("BP_ExploreProjectile_Remote", "explosionSound", "Common/SFX_Explosion_Small"),
    ("BP_ExploreProjectile_Remote", "muzzleSound", "Common/SFX_Energy_Muzzle_02"),
    ("BP_Wave", "muzzleSound", "Player/SFX_Player_Wave_Cast"),
    ("BP_Shockwave", "waveSound", "Player/SFX_Player_Shockwave"),
    ("BP_RemoteATKWave", "muzzleSound", "Enemy/Area1_Boris/SFX_Boris_Roar_Cone"),
    ("BP_BorisSlamImpact", "explosionSound", "Enemy/Area1_Boris/SFX_Boris_Slam"),
]


def asset_ref(rel):
    """GeneratedSFX/Player/X.wav -> /Game/.../SFX/Player/X.X"""
    name = rel.split("/")[-1]
    return f"{SFX_ROOT}/{rel}.{name}"


def cdo_ref(asset_path):
    """.../GC_Foo -> .../GC_Foo.Default__GC_Foo_C"""
    name = asset_path.split("/")[-1]
    return f"{asset_path}.Default__{name}_C"


def bp_cdo_ref(bp_name):
    return f"/Game/ActionDemo/Gameobject/{bp_name}.Default__{bp_name}_C"


def emit(tool, ref, prop, value):
    values = json.dumps({prop: value})
    payload = {
        "jsonrpc": "2.0", "id": 1, "method": "tools/call",
        "params": {
            "name": "call_tool",
            "arguments": {
                "toolset_name": "editor_toolset.toolsets.object.ObjectTools",
                "tool_name": tool,
                "arguments": {"instance": {"refPath": ref}, f"values": values},
            },
        },
    }
    return json.dumps(payload, ensure_ascii=False)


def stage_cue():
    print("# ---- F2: gameplay cue slots ----")
    for path, prop, rel in CUE_JOBS:
        ref = cdo_ref(path)
        print(f"\n# {path.split('/')[-1]} . {prop}  <-  {rel}")
        print(emit("set_properties", ref, prop, asset_ref(rel)))


def stage_bp():
    print("# ---- F3: projectile / damage actor slots ----")
    for bp, prop, rel in BP_JOBS:
        ref = bp_cdo_ref(bp)
        print(f"\n# {bp} . {prop}  <-  {rel}")
        print(emit("set_properties", ref, prop, asset_ref(rel)))


def stage_check():
    """Report which source wavs are referenced and which manifest entries are unused."""
    used = {rel for _p, _pr, rel in CUE_JOBS} | {rel for _b, _pr, rel in BP_JOBS}
    manifest = []
    if os.path.exists(MANIFEST):
        with open(MANIFEST, encoding="utf-8") as f:
            for row in csv.DictReader(f):
                manifest.append(row["file"][:-4].replace("\\", "/"))
    missing = sorted(used - set(manifest))
    unused = sorted(set(manifest) - used)

    print(f"cue slots      : {len(CUE_JOBS)}")
    print(f"bp slots       : {len(BP_JOBS)}")
    print(f"distinct wavs  : {len(used)}")
    print(f"manifest total : {len(manifest)}")
    if missing:
        print("\nERROR - referenced but not in manifest:")
        for m in missing:
            print("  -", m)
    if unused:
        print(f"\nnot wired by F2/F3 ({len(unused)}) - expected to be montage-notify targets:")
        for u in unused:
            print("  -", u)
    return 1 if missing else 0


def main():
    what = sys.argv[1] if len(sys.argv) > 1 else "all"
    if what in ("all", "cue"):
        stage_cue()
    if what in ("all", "bp"):
        print()
        stage_bp()
    if what in ("all", "check"):
        print()
        return stage_check()
    return 0


if __name__ == "__main__":
    sys.exit(main())
