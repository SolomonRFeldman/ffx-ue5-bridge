# Bot: What the user can take the harness for: the game folder and its git worktrees that are checkouts of the repo (the
# harness refuses any without fahrenheit/mods/ffx-ue5), and the UE5 mods start_ue5 can enable, from the UE5 project the
# harness's harness.local.json names.
import json
import os
import subprocess

MOD_DIR = os.path.join("fahrenheit", "mods", "ffx-ue5")


def checkouts(game):
    listed = subprocess.run(["git", "-C", game, "worktree", "list", "--porcelain"], capture_output=True, text=True)
    if listed.returncode != 0:
        raise OSError(f"git worktree list failed: {listed.stderr.strip()}")
    found, current = [], None
    for line in listed.stdout.splitlines():
        if line.startswith("worktree "):
            current = {"root": os.path.normpath(line.removeprefix("worktree ")), "branch": None}
            found.append(current)
        elif line.startswith("branch ") and current:
            current["branch"] = line.removeprefix("branch refs/heads/")
    return [checkout for checkout in found if os.path.isdir(os.path.join(checkout["root"], MOD_DIR))]


def ue5_mods(game):
    with open(os.path.join(game, "ffx-game-harness", "harness.local.json"), encoding="utf-8") as config:
        project = json.load(config)["ue5_project"]
    mods_dir = os.path.join(os.path.dirname(project), "Mods")
    if not os.path.isdir(mods_dir):
        return []
    return sorted(name for name in os.listdir(mods_dir) if os.path.isfile(os.path.join(mods_dir, name, f"{name}.uplugin")))
