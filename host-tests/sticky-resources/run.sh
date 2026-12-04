#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/../.."
PYTHONPATH="$PWD/tools_local" python3 - <<'PY'
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch
from zipfile import ZipFile

import build_app_resources
import sticky_sd_resources

pet_packs = tuple(f"pet-v2/{name}.bin" for name in (
    "graphics", "home", "habitat", "breathing", "farewell", "collection"
))
app_files = (*pet_packs, "intercept/graphics.bin")
resource_files = (
    *(f"apps/{path}" for path in app_files),
    "fonts/Noto Serif/Noto Serif_14.cpfont",
    "languages/fonts/Interface_10.cpfont",
    "THIRD-PARTY-NOTICES.txt",
    "SOURCES.json",
    "licenses/PET.txt",
)
legacy_files = (
    "apps/reading-adventure-v2/graphics.bin",
    "apps/reading-adventure-v2/story.bin",
    "apps/reading-adventure/graphics.bin",
    "fonts/Noto Serif JP/Noto Serif JP_14.cpfont",
)


def write(path):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b"art")


with TemporaryDirectory() as temporary:
    work = Path(temporary)
    builders = {
        "pet_gray": SimpleNamespace(
            require_current=lambda: None, build=lambda name, path: write(path)),
        "intercept_pack": SimpleNamespace(build=write),
    }
    generated = work / "generated"
    with patch.object(build_app_resources, "module", side_effect=lambda name, path: builders[name]):
        build_app_resources.build(generated)
    assert build_app_resources.APPS == ("pet-v2", "intercept")
    assert {path.relative_to(generated).as_posix() for path in generated.rglob("*.bin")} == set(app_files)

    source = work / "upstream.zip"
    with ZipFile(source, "w") as archive:
        for path in (*resource_files, *legacy_files):
            archive.writestr(path, path.encode())
    with patch.object(sticky_sd_resources, "fetch", return_value=source):
        bundle = sticky_sd_resources.build(work / "sticky.zip", work)
        header = work / "ResourcePacks.h"
        ota = work / "ota"
        sticky_sd_resources.ota(ota, header, work)
    with ZipFile(bundle) as archive:
        assert set(archive.namelist()) == {*resource_files, "README-STICKY.txt"}
        for path in resource_files:
            assert archive.read(path) == path.encode()
    assert {path.name for path in ota.iterdir()} == {
        *(f"pet--{Path(path).name}" for path in pet_packs), "intercept--graphics.bin"
    }
    assert "reading-adventure" not in header.read_text(encoding="utf-8")
print("PASS: local, offline, and OTA resource paths preserve PET and Intercept without Reading Quest")
PY
