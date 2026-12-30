#!/usr/bin/env python3
"""Builds catalog.json for the Aeth launcher.

  make_catalog.py --source catalog/plugins.json --packages dist/ --base-url URL \
                  [--previous old-catalog.json] --out catalog.json

* Packages are looked up in --packages by name:
    <Name>-<version>-<mac|win|linux>.zip      plug-in package
    <id>-thumb.jpg, <id>-art.jpg              card images (Aeth 1.1 / 1.2+)
    Aeth-<version>-macOS.pkg / Aeth-<version>-Windows-Setup.exe   launcher installers
* A plug-in whose version did not change keeps the files (URL + hash) of the
  previous catalog, so users only get an update when the version goes up.
* A plug-in with "hold": true in the source is not released: people keep the version of the
  previous catalog, a new plug-in stays out of it. --include-held ignores that (install test in CI).
* sequence always grows (the launcher refuses older catalogs).
"""
import argparse, hashlib, json, os, sys, time, urllib.request

PLATFORMS = ("mac", "win", "linux")
LAUNCHER_FILES = {"mac": "Aeth-{v}-macOS.pkg", "win": "Aeth-{v}-Windows-Setup.exe"}


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def package(folder, name, base_url):
    path = os.path.join(folder, name)
    if not os.path.isfile(path):
        return None
    return {"url": base_url.rstrip("/") + "/" + name, "sha256": sha256(path), "size": os.path.getsize(path)}


def load_previous(where):
    if not where:
        return {}
    try:
        if where.startswith("https://"):
            with urllib.request.urlopen(where, timeout=30) as r:
                return json.loads(r.read().decode("utf-8"))
        with open(where, encoding="utf-8") as f:
            return json.load(f)
    except Exception as e:  # first publish: nothing to inherit
        print(f"note: no previous catalog ({e})", file=sys.stderr)
        return {}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--source", required=True)
    ap.add_argument("--packages", required=True)
    ap.add_argument("--base-url", required=True)
    ap.add_argument("--previous")
    ap.add_argument("--out", required=True)
    ap.add_argument("--include-held", action="store_true")
    a = ap.parse_args()

    with open(a.source, encoding="utf-8") as f:
        src = json.load(f)
    prev = load_previous(a.previous)
    prev_plugins = {p["id"]: p for p in prev.get("plugins", [])}

    out = {
        "schema": 1,
        "sequence": max(int(prev.get("sequence", 0)) + 1, int(time.time())),
        "generated": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
    }

    # launcher
    lv = src["launcher"]["version"]
    launcher = dict(src["launcher"])
    launcher["packages"] = {}
    prev_l = prev.get("launcher", {})
    for plat, pattern in LAUNCHER_FILES.items():
        pkg = prev_l.get("packages", {}).get(plat) if prev_l.get("version") == lv else None
        pkg = pkg or package(a.packages, pattern.format(v=lv), a.base_url)
        if pkg:
            launcher["packages"][plat] = pkg
    out["launcher"] = launcher

    plugins = []
    for p in src["plugins"]:
        entry = {k: p[k] for k in p if k != "hold"}
        old = prev_plugins.get(p["id"], {})
        if p.get("hold") and not a.include_held:
            if old:
                plugins.append(old)
            print(f"held back: {p['id']} {p['version']}, people keep {old.get('version', 'nothing')}", file=sys.stderr)
            continue
        same_version = old.get("version") == p["version"]
        entry["packages"] = {}
        for plat in PLATFORMS:
            pkg = old.get("packages", {}).get(plat) if same_version else None      # published once: never changed again
            pkg = pkg or package(a.packages, f"{p['name']}-{p['version']}-{plat}.zip", a.base_url)
            if pkg:
                entry["packages"][plat] = pkg
        for key in ("thumb", "art"):       # thumb: Aeth 1.1 card image, art: Aeth 1.2+ card artwork
            img = package(a.packages, f"{p['id']}-{key}.jpg", a.base_url)
            if img and old.get(key, {}).get("sha256") == img["sha256"]:
                img = old[key]                # unchanged image: keep the old address
            if img is None:
                img = old.get(key)
            if img:
                entry[key] = img
        if not entry["packages"]:
            print(f"warning: {p['id']} has no packages and is hidden from the launcher", file=sys.stderr)
        plugins.append(entry)
    out["plugins"] = plugins
    for key in ("news", "soon"):          # shown by the launcher as they are
        if src.get(key):
            out[key] = src[key]

    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        json.dump(out, f, indent=2, ensure_ascii=False)
        f.write("\n")
    print(f"catalog #{out['sequence']}: " + ", ".join(f"{p['id']} {p['version']} ({'/'.join(p['packages'])})" for p in plugins))


if __name__ == "__main__":
    main()
