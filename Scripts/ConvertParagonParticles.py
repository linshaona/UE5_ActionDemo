# -*- coding: utf-8 -*-
"""
Batch convert Paragon Cascade particle systems to Niagara (headless).

Run:
  UnrealEditor-Cmd.exe <proj>.uproject -run=pythonscript -script=<this file> -stdout -unattended -nopause -nosplash -nullrhi

Scope:
  /Game/ParagonBoris/FX/Particles/Boris        (excluding */Proto/*)
  /Game/ParagonMinions/FX/Particles/Minions
  /Game/ParagonMinions/FX/Particles/Buffs

Behavior:
  - Creates "<Name>_Converted" NiagaraSystem next to each source (Epic converter naming).
  - Skips systems whose converted asset already exists (safe to re-run).
  - Deletes partially-converted assets on script exceptions.
  - Appends per-asset results to Saved/Logs/CascadeConvertBatch.log
  - A crash-skip list (Saved/Logs/CascadeConvertSkip.txt) is read before each run:
    add a source package path per line to permanently skip it.
"""
import os
import sys
import traceback

import unreal as ue

ENGINE_CONVERTER_PY = r"C:/Program Files/Epic Games/UE_5.8/Engine/Plugins/FX/CascadeToNiagaraConverter/Content/Python"
if ENGINE_CONVERTER_PY not in sys.path:
    sys.path.append(ENGINE_CONVERTER_PY)

import CascadeToNiagaraConverter as Converter  # noqa: E402

ROOTS = [
    "/Game/ParagonBoris/FX/Particles/Boris",
    "/Game/ParagonMinions/FX/Particles/Minions",
    "/Game/ParagonMinions/FX/Particles/Buffs",
]

LOG_PATH = os.path.join(ue.Paths.project_saved_dir(), "Logs", "CascadeConvertBatch.log")
SKIP_PATH = os.path.join(ue.Paths.project_saved_dir(), "Logs", "CascadeConvertSkip.txt")


def log_line(lines, text):
    lines.append(text)
    with open(LOG_PATH, "a", encoding="utf-8") as f:
        f.write(text + "\n")
    ue.log_warning(text)


def get_class_name(asset_data):
    try:
        return str(asset_data.asset_class_path.asset_name)
    except Exception:
        return str(asset_data.asset_class_name)


def find_systems():
    ar = ue.AssetRegistryHelpers.get_asset_registry()
    out = []
    for root in ROOTS:
        for ad in ar.get_assets_by_path(root, recursive=True):
            if get_class_name(ad) != "ParticleSystem":
                continue
            path = str(ad.package_name)
            if "/Proto/" in path or path.endswith(".Proto"):
                continue
            out.append(path)
    return sorted(set(out))


def load_skip_list():
    if not os.path.exists(SKIP_PATH):
        return set()
    with open(SKIP_PATH, "r", encoding="utf-8") as f:
        return {line.strip() for line in f if line.strip()}


def main():
    os.makedirs(os.path.dirname(LOG_PATH), exist_ok=True)
    with open(LOG_PATH, "a", encoding="utf-8") as f:
        f.write("\n=== run started ===\n")

    skip_list = load_skip_list()
    systems = find_systems()
    ue.log_warning("[BatchConvert] %d cascade systems in scope" % len(systems))

    ok = fail = skipped = 0
    for path in systems:
        if path in skip_list:
            skipped += 1
            continue

        converted_path = path + "_Converted"
        try:
            if ue.EditorAssetLibrary.does_asset_exist(converted_path):
                # A previous crashed run can leave an empty system behind; redo those.
                empty = False
                try:
                    ns = ue.load_asset(converted_path)
                    empty = len(ns.get_editor_property("emitter_handles")) == 0
                except Exception:
                    pass
                if empty:
                    try:
                        ue.EditorAssetLibrary.delete_asset(converted_path)
                        log_line([], "REDO (empty leftover) %s" % path)
                    except Exception:
                        pass
                else:
                    log_line([], "SKIP (exists) %s" % path)
                    skipped += 1
                    continue
        except Exception:
            pass

        created = None
        try:
            cascade = ue.load_asset(path)
            if cascade is None:
                fail += 1
                log_line([], "FAIL (load) %s" % path)
                continue

            try:
                results = ue.new_object(ue.ConvertCascadeToNiagaraResults)
            except Exception:
                results = ue.ConvertCascadeToNiagaraResults()

            Converter.convert_cascade_to_niagara(cascade, results)

            if ue.EditorAssetLibrary.does_asset_exist(converted_path):
                created = converted_path
            else:
                pkg_dir = path.rsplit("/", 1)[0]
                base = path.rsplit("/", 1)[1]
                for name in ue.EditorAssetLibrary.list_assets(pkg_dir, recursive=False):
                    if str(name).startswith(base + "_Converted"):
                        created = pkg_dir + "/" + str(name)
                        break

            if created:
                ue.EditorAssetLibrary.save_asset(created, only_if_is_dirty=True)

            success = results.get_editor_property("cancelled_by_python_error") is False and created is not None
            if success:
                ok += 1
                log_line([], "OK %s -> %s" % (path, created))
            else:
                fail += 1
                log_line([], "FAIL (flag) %s" % path)
        except Exception as e:
            fail += 1
            log_line([], "FAIL (exc) %s : %s" % (path, e))
            ue.log_warning("[BatchConvert] traceback:\n%s" % traceback.format_exc())
            if created and ue.EditorAssetLibrary.does_asset_exist(created):
                try:
                    ue.EditorAssetLibrary.delete_asset(created)
                except Exception:
                    pass

    ue.log_warning("[BatchConvert] DONE ok=%d fail=%d skipped=%d (log: %s)" % (ok, fail, skipped, LOG_PATH))
    with open(LOG_PATH, "a", encoding="utf-8") as f:
        f.write("=== run done ok=%d fail=%d skipped=%d ===\n" % (ok, fail, skipped))

    # When launched as a throwaway full-editor instance (-ExecutePythonScript),
    # close the editor when the batch finishes.
    if "-ExecutePythonScript" in ue.SystemLibrary.get_command_line():
        ue.SystemLibrary.quit_editor()


main()
