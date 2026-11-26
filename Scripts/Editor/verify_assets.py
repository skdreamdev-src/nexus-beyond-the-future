"""Loads every asset under /Game and reports failures.

Run headless:
  UnrealEditor-Cmd.exe Nexus.uproject -run=pythonscript -script="<abs path>/verify_assets.py" -unattended -nullrhi
Prints NEXUS_VERIFY lines that CI/agents grep for.
"""
import unreal

registry = unreal.AssetRegistryHelpers.get_asset_registry()
registry.search_all_assets(True)
assets = registry.get_assets_by_path("/Game", recursive=True)

checked = 0
failed = []
for data in assets:
    package = str(data.package_name)
    if "__ExternalActors__" in package or "__ExternalObjects__" in package:
        continue
    checked += 1
    obj = unreal.EditorAssetLibrary.load_asset("{}.{}".format(package, data.asset_name))
    if obj is None:
        failed.append(package)

for package in failed:
    unreal.log_warning("NEXUS_VERIFY FAILED {}".format(package))
unreal.log("NEXUS_VERIFY RESULT checked={} failed={}".format(checked, len(failed)))
