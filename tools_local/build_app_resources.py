"""Build the PET and Intercept artwork for the microSD resource bundle."""
import importlib.util
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
APPS = ("pet-v2", "intercept")


def module(name, path):
    directory = str((ROOT / path).parent)
    if directory not in sys.path:
        sys.path.insert(0, directory)
    spec = importlib.util.spec_from_file_location(name, ROOT / path)
    result = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(result)
    return result


def build(destination):
    gray = module("pet_gray", "tools_local/pet/gray_assets.py")
    gray.require_current()
    for name in ("graphics", "home", "habitat", "breathing", "farewell", "collection"):
        gray.build(name, destination / f"pet-v2/{name}.bin")
    module("intercept_pack", "tools_local/intercept/build_resource_pack.py").build(destination / "intercept/graphics.bin")
