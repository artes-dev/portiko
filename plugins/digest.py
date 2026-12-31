#!/usr/bin/env python3
"""Example external extension. Copy this file into the user extensions directory."""
import hashlib
import json
import sys
from pathlib import Path

request = json.load(sys.stdin)
if request["version"] != 1:
    sys.exit("Unsupported Bloodfile protocol")
base = Path(request["directory"])
for name in request["selection"]:
    path = base / name
    if path.is_file() and not path.is_symlink():
        with path.open("rb") as data:
            print(hashlib.file_digest(data, "sha256").hexdigest(), name)
if not request["selection"]:
    print("Select one or more files first.")
