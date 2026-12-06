#!/usr/bin/env python3
"""Pack module/ plus the built libthoreq.so into a KernelSU module zip.

Usage: package_module.py <libthoreq.so> <out.zip>
Deterministic: fixed timestamps, sorted entries.
"""
import os
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FILES = ["module.prop", "customize.sh", "post-fs-data.sh", "action.sh", "uninstall.sh",
         "audio_effects.xml"]


def add(z, name, data, mode):
    info = zipfile.ZipInfo(name, date_time=(2026, 1, 1, 0, 0, 0))
    info.external_attr = mode << 16
    info.compress_type = zipfile.ZIP_DEFLATED
    z.writestr(info, data)


def main():
    lib, out = sys.argv[1], sys.argv[2]
    with zipfile.ZipFile(out, "w") as z:
        for name in FILES:
            data = open(os.path.join(ROOT, "module", name), "rb").read()
            add(z, name, data, 0o755 if name.endswith(".sh") else 0o644)
        add(z, "libthoreq.so", open(lib, "rb").read(), 0o644)
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
