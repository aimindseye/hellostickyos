#!/bin/bash
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
python3 - "$root" <<'PY'
import configparser
from pathlib import Path
import re
import sys

root = Path(sys.argv[1])
failures = []
checks = 0


def check(condition, message):
    global checks
    checks += 1
    if not condition:
        failures.append(message)


def read(path):
    return (root / path).read_text(encoding="utf-8")


config = configparser.RawConfigParser()
config.read(root / "platformio.ini", encoding="utf-8")
check(config["platformio"]["default_envs"] == "sticky",
      "The default PlatformIO environment must be sticky.")
for env in ("sticky", "gh_release_sticky"):
    check(config[f"env:{env}"]["extends"] == "sticky_common",
          f"{env} must inherit the Sticky board configuration.")
check("-DFREEINK_DEVICE_STICKY=1" in config["sticky_common"]["build_flags"].splitlines(),
      "The shared Sticky build must select the Sticky device.")
for path in (
    "freeink-sdk/libs/ui/FreeInkUI/include/FreeInkApp.h",
    "freeink-sdk/libs/display/FreeInkDisplay/library.json",
):
    check((root / path).is_file(), f"The vendored FreeInk SDK is missing {path}.")

guides = (
    "child-guide.md", "parent-guide.md", "sd-card.md", "build-and-test.md", "release-notes.md"
)
index = read("docs/README.md")
for guide in guides:
    check(f"](hellostickyos/{guide})" in index, f"The documentation index does not link to {guide}.")

for file in ("README.md", "README.es.md", "USER_GUIDE.md", "SECURITY.md", "docs/README.md",
             *(f"docs/hellostickyos/{guide}" for guide in guides)):
    for target in re.findall(r"\]\(([^\s)]+)\)", read(file)):
        if re.match(r"(?:[a-z]+:|#)", target):
            continue
        path = (root / file).parent / target.split("#", 1)[0]
        check(path.exists(), f"{file} contains a broken link to {target}.")

build = read("docs/hellostickyos/build-and-test.md")
check("https://github.com/aimindseye/hellostickyos.git" in build,
      "The build guide must clone HelloStickyOS.")
for env in ("sticky", "gh_release_sticky"):
    check(re.search(rf" -e {env}\b", build), f"The build guide does not show how to build {env}.")
    check(f".pio/build/{env}/firmware.bin" in build,
          f"The build guide does not name the firmware binary for {env}.")

shelf = read("src/apps_local/Shelf.cpp")
table = re.search(r"constexpr shelf::Item kGames\[\]\s*=\s*\{(.*?)\n\};", shelf, re.S)
game_line = re.search(r"^The shelf has (.+)\.$", read("docs/hellostickyos/child-guide.md"), re.M)
listed_games = re.split(r",\s+(?:and\s+)?|\s+and\s+", game_line[1]) if game_line else []
shelf_games = re.findall(r'\{\s*"([^"]+)"', table[1]) if table else []
check(bool(shelf_games) and [game.upper() for game in listed_games] == shelf_games,
      "The child guide's Games Shelf list differs from the firmware.")

security = read("SECURITY.md")
for route in ("security", "issues"):
    check(f"https://github.com/aimindseye/hellostickyos/{route}" in security,
          f"The security policy must direct {route} reports to HelloStickyOS.")

for message in failures:
    print(f"FAIL docsclaims  {message}")
print(f"{checks} checks, {len(failures)} failed")
sys.exit(bool(failures))
PY
