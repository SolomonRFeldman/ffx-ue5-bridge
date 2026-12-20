# Bot: What the user can take the harness for: the main checkout and its git worktrees that are checkouts of the repo (the
# harness refuses any without fahrenheit/mods/ffx-ue5), and the UE5 mods start_ue5 can enable, from the UE5 project the
# harness's harness.local.json names.
import json
import os
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
MOD_DIR = os.path.join("fahrenheit", "mods", "ffx-ue5")


# Bot: The checkout the harness keeps its settings and runs in, also when this one is a worktree of it.
def main_checkout():
    found = subprocess.run(["git", "-C", HERE, "rev-parse", "--path-format=absolute", "--git-common-dir"], capture_output=True, encoding="utf-8")
    if found.returncode != 0:
        raise SystemExit(f"{HERE} isn't in a git checkout: {found.stderr.strip()}")
    return os.path.normpath(os.path.dirname(found.stdout.strip()))


def checkouts(main_root):
    listed = subprocess.run(["git", "-C", main_root, "worktree", "list", "--porcelain"], capture_output=True, encoding="utf-8")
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


def ue5_mods(main_root):
    with open(os.path.join(main_root, "ffx-game-harness", "harness.local.json"), encoding="utf-8") as config:
        project = json.load(config)["ue5_project"]
    mods_dir = os.path.join(os.path.dirname(project), "Mods")
    if not os.path.isdir(mods_dir):
        return []
    return sorted(name for name in os.listdir(mods_dir) if os.path.isfile(os.path.join(mods_dir, name, f"{name}.uplugin")))
