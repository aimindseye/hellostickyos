#!/usr/bin/env python3
"""
HelloSticky OS SD Pack Validator & Sync Tool
Validates /sd/decks/*.tsv, /sd/tutor/grade6/*.json, /sd/dicts/*.txt, and /sd/config/parent.json
and optionally syncs the sd/ tree straight onto a mounted microSD card on macOS.
"""
import argparse
import csv
import json
import os
import shutil
import sys

def validate_sd_tree(sd_root: str) -> None:
    errors = []
    # Validate JSON files
    for root, _, files in os.walk(sd_root):
        for fn in files:
            path = os.path.join(root, fn)
            if fn.endswith(".json"):
                try:
                    with open(path, "r", encoding="utf-8") as f:
                        json.load(f)
                except Exception as e:
                    errors.append(f"Invalid JSON {path}: {e}")
            elif fn.endswith(".tsv"):
                with open(path, "r", encoding="utf-8") as f:
                    rows = list(csv.reader(f, delimiter="\t"))
                    if len(rows) < 2 or rows[0][:2] != ["front", "back"]:
                        errors.append(f"Bad TSV header/rows in {path}")
                    for idx, r in enumerate(rows[1:], start=2):
                        if len(r) < 2 or len(r[0]) > 220 or len(r[1]) > 260:
                            errors.append(f"E-ink card length warning in {path} line {idx}")

    wordle_path = os.path.join(sd_root, "dicts", "grade6_vocab.txt")
    if os.path.exists(wordle_path):
        with open(wordle_path, "r", encoding="utf-8") as f:
            for line in f:
                w = line.strip()
                if w and len(w) != 5:
                    errors.append(f"Non-5-letter Wordle entry: {w}")

    if errors:
        print("Validation issues found:")
        for e in errors:
            print("  -", e)
        sys.exit(1)
    print("OK: All HelloSticky OS SD Pack files passed schema & e-ink length checks.")

def sync_to_sd(sd_root: str, target_mount: str) -> None:
    if not os.path.isdir(target_mount):
        print(f"Error: target mount {target_mount} does not exist.")
        sys.exit(1)
    for item in os.listdir(sd_root):
        src = os.path.join(sd_root, item)
        dst = os.path.join(target_mount, item)
        if os.path.isdir(src):
            shutil.copytree(src, dst, dirs_exist_ok=True)
        else:
            shutil.copy2(src, dst)
    print(f"Synced HelloSticky OS SD Pack -> {target_mount}")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Validate & sync HelloSticky OS SD Pack")
    parser.add_argument("--sd-dir", default="./sd", help="Path to local sd/ directory")
    parser.add_argument("--mount", default="", help="Optional mounted SD card path (e.g., /Volumes/STICKY_SD)")
    args = parser.parse_args()
    validate_sd_tree(args.sd_dir)
    if args.mount:
        sync_to_sd(args.sd_dir, args.mount)
