"""Builds the small "base" package the phone downloads first.

The phone installs two packages: the base (this one) and then the Eminence client's own Data.zip
(release "eminence-dados"), which goes over it. The Eminence Data already holds almost every file of
src/bin/Data, so the base only carries what it lacks: fonts/, config.ini.template and the few
src/bin/Data files that are not in the Eminence package.

Reads only the Eminence zip's table of contents (a few hundred KB, with HTTP Range requests), not
the whole 780 MB file.

Usage: python3 make_base_package.py <owner/repo> <tag> <asset name> <src/bin> <output.zip>
"""
import json
import os
import struct
import sys
import urllib.request
import zipfile


def api_asset_url(repo, tag, name):
    with urllib.request.urlopen(f"https://api.github.com/repos/{repo}/releases/tags/{tag}") as response:
        release = json.load(response)
    for asset in release["assets"]:
        if asset["name"] == name:
            return asset["url"], asset["size"]
    raise SystemExit(f"{name} not found in release {tag}")


def read_range(url, start, end):
    request = urllib.request.Request(url, headers={
        "Accept": "application/octet-stream",
        "Range": f"bytes={start}-{end}",
    })
    with urllib.request.urlopen(request) as response:
        return response.read()


def zip_names(url, size):
    tail = read_range(url, max(0, size - 65558), size - 1)
    at = tail.rfind(b"PK\x05\x06")
    if at < 0:
        raise SystemExit("end of zip directory not found")
    entries, cd_size, cd_offset = struct.unpack("<HII", tail[at + 10:at + 20])
    directory = read_range(url, cd_offset, cd_offset + cd_size - 1)
    names = []
    pos = 0
    for _ in range(entries):
        if directory[pos:pos + 4] != b"PK\x01\x02":
            raise SystemExit("bad central directory entry")
        name_len, extra_len, comment_len = struct.unpack("<HHH", directory[pos + 28:pos + 34])
        raw = directory[pos + 46:pos + 46 + name_len]
        flags = struct.unpack("<H", directory[pos + 8:pos + 10])[0]
        names.append(raw.decode("utf-8" if flags & 0x800 else "cp437"))
        pos += 46 + name_len + extra_len + comment_len
    return names


def main():
    repo, tag, asset, src_bin, output = sys.argv[1:6]
    url, size = api_asset_url(repo, tag, asset)
    have = set()
    for name in zip_names(url, size):
        name = name.replace("\\", "/").strip("/")
        if name.lower().startswith("data/"):
            name = name[5:]
        if name:
            have.add(name.lower())
    print(f"Eminence package lists {len(have)} entries")

    data_dir = os.path.join(src_bin, "Data")
    added = 0
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as out:
        for root, _, files in os.walk(data_dir):
            for file in files:
                if file.lower().endswith(".dll") or file.lower() == "thumbs.db":
                    continue
                full = os.path.join(root, file)
                rel = os.path.relpath(full, data_dir).replace(os.sep, "/")
                if rel.lower() in have:
                    continue
                out.write(full, "Data/" + rel)
                added += 1
        for root, _, files in os.walk(os.path.join(src_bin, "fonts")):
            for file in files:
                full = os.path.join(root, file)
                out.write(full, os.path.relpath(full, src_bin).replace(os.sep, "/"))
        out.write(os.path.join(src_bin, "config.ini.template"), "config.ini.template")
    print(f"base package: {added} Data files not in the Eminence package, {os.path.getsize(output) // 1048576} MB")


if __name__ == "__main__":
    main()
