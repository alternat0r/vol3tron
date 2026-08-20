#!/usr/bin/env python3
"""
Rebuilds plugin-catalog/catalog.json from a curated list of known,
publicly-hosted Volatility 3 community plugins.

This does NOT crawl the web for arbitrary plugins - it re-downloads the
exact files listed in SOURCES below, from their original GitHub repos, and
records their size/sha256 so Vol3tron can show that fingerprint to the user
before they enable a downloaded plugin (and warn them if a repo's content
ever changes underneath a stale catalog entry).

Adding a new plugin to the catalog: add an entry to SOURCES with its
metadata and raw-file URL(s), then re-run this script to regenerate
catalog.json with a fresh hash. Nothing here is Vol3tron-specific beyond
the output shape, so this file can be re-run independently of the app.

Usage:
    python fetch_plugin_catalog.py [-o OUTPUT_PATH]

Only the Python standard library is required.
"""

import argparse
import hashlib
import json
import sys
import urllib.error
import urllib.request
from datetime import datetime, timezone
from pathlib import Path

SCHEMA_VERSION = 1

# Curated, hand-verified list of community Volatility 3 plugins. Each
# "files" entry is downloaded relative to the plugin's install folder, so
# multi-file plugins (extra helper modules, symbol files, etc.) can list
# more than one URL and preserve their relative layout.
SOURCES = [
    {
        "id": "daddycocoaman-dumpcerts",
        "plugin_name": "dumpcerts.Dumpcerts",
        "title": "Dumpcerts",
        "description": "Extracts RSA certificates and PKCS#8 keys by scanning ASN.1 structures in process memory.",
        "os": ["windows"],
        "author": "Leron Gray (daddycocoaman)",
        "source_repo": "https://github.com/daddycocoaman/volplugins",
        "homepage": None,
        "files": [
            {"path": "dumpcerts.py", "url": "https://raw.githubusercontent.com/daddycocoaman/volplugins/main/plugins/dumpcerts.py"},
        ],
    },
    {
        "id": "daddycocoaman-pypykatz",
        "plugin_name": "pypykatz.Pypykatz",
        "title": "Pypykatz",
        "description": "Mimikatz-style credential extraction from memory, adapted from the pypykatz project.",
        "os": ["windows"],
        "author": "Leron Gray (daddycocoaman)",
        "source_repo": "https://github.com/daddycocoaman/volplugins",
        "homepage": "https://github.com/skelsec/pypykatz",
        "files": [
            {"path": "pypykatz.py", "url": "https://raw.githubusercontent.com/daddycocoaman/volplugins/main/plugins/pypykatz.py"},
        ],
    },
    {
        "id": "daddycocoaman-symcrypt",
        "plugin_name": "symcrypt.Symcrypt",
        "title": "Symcrypt",
        "description": "Extracts SymCrypt-related cryptographic structures from process memory.",
        "os": ["windows"],
        "author": "Leron Gray (daddycocoaman)",
        "source_repo": "https://github.com/daddycocoaman/volplugins",
        "homepage": None,
        "files": [
            {"path": "symcrypt.py", "url": "https://raw.githubusercontent.com/daddycocoaman/volplugins/main/plugins/symcrypt.py"},
        ],
    },
    {
        "id": "immersivelabs-cobaltstrike",
        "plugin_name": "cobaltstrike.Cobaltstrike",
        "title": "Cobalt Strike Config Extractor",
        "description": "Scans process memory for Cobalt Strike beacon configuration blocks and extracts key fields (C2, sleep/jitter, pipe name, etc.).",
        "os": ["windows"],
        "author": "Immersive Labs",
        "source_repo": "https://github.com/Immersive-Labs-Sec/volatility_plugins",
        "homepage": None,
        "files": [
            {"path": "cobaltstrike.py", "url": "https://raw.githubusercontent.com/Immersive-Labs-Sec/volatility_plugins/main/cobaltstrike/cobaltstrike.py"},
        ],
    },
    {
        "id": "immersivelabs-richheader",
        "plugin_name": "richheader.Richheader",
        "title": "PE Rich Header Extractor",
        "description": "Extracts the PE Rich Header from process memory, useful for toolchain fingerprinting of loaded binaries.",
        "os": ["windows"],
        "author": "Immersive Labs",
        "source_repo": "https://github.com/Immersive-Labs-Sec/volatility_plugins",
        "homepage": None,
        "files": [
            {"path": "richheader.py", "url": "https://raw.githubusercontent.com/Immersive-Labs-Sec/volatility_plugins/main/richheader/richheader.py"},
        ],
    },
    {
        "id": "forensicxlab-anydesk",
        "plugin_name": "anydesk.Anydesk",
        "title": "AnyDesk Trace Parser",
        "description": "Scans, extracts and parses Windows AnyDesk trace files from memory.",
        "os": ["windows"],
        "author": "forensicxlab",
        "source_repo": "https://github.com/forensicxlab/volatility3_plugins",
        "homepage": "https://www.forensicxlab.com/posts/anydesk/",
        "files": [
            {"path": "anydesk.py", "url": "https://raw.githubusercontent.com/forensicxlab/volatility3_plugins/main/anydesk.py"},
        ],
    },
    {
        "id": "forensicxlab-inodes",
        "plugin_name": "inodes.Inodes",
        "title": "Inodes",
        "description": "Extracts inode metadata for each open file, a pushed-further version of the lsof plugin.",
        "os": ["linux"],
        "author": "forensicxlab",
        "source_repo": "https://github.com/forensicxlab/volatility3_plugins",
        "homepage": "https://www.forensicxlab.com/posts/inodes/",
        "files": [
            {"path": "inodes.py", "url": "https://raw.githubusercontent.com/forensicxlab/volatility3_plugins/main/inodes.py"},
        ],
    },
    {
        "id": "forensicxlab-keepass",
        "plugin_name": "keepass.Keepass",
        "title": "KeePass Master Password Recovery",
        "description": "Scans the KeePass process for potential master password recovery following CVE-2023-32784.",
        "os": ["windows"],
        "author": "forensicxlab",
        "source_repo": "https://github.com/forensicxlab/volatility3_plugins",
        "homepage": "https://www.forensicxlab.com/posts/keepass/",
        "files": [
            {"path": "keepass.py", "url": "https://raw.githubusercontent.com/forensicxlab/volatility3_plugins/main/keepass.py"},
        ],
    },
    {
        "id": "forensicxlab-prefetch",
        "plugin_name": "prefetch.Prefetch",
        "title": "Prefetch Parser",
        "description": "Scans, extracts and parses Windows Prefetch files from memory, covering Windows XP through 11.",
        "os": ["windows"],
        "author": "forensicxlab",
        "source_repo": "https://github.com/forensicxlab/volatility3_plugins",
        "homepage": "https://www.forensicxlab.com/posts/prefetch/",
        "files": [
            {"path": "prefetch.py", "url": "https://raw.githubusercontent.com/forensicxlab/volatility3_plugins/main/prefetch.py"},
        ],
    },
    {
        "id": "stelte-evtx",
        "plugin_name": "evtx.Evtx",
        "title": "EVTX Record Scanner",
        "description": "Scans and parses Windows Event Log (.evtx) records recovered from memory.",
        "os": ["windows"],
        "author": "Stelte (Volatility plugin contest submission)",
        "source_repo": "https://github.com/volatilityfoundation/community3",
        "homepage": None,
        "files": [
            {"path": "evtx.py", "url": "https://raw.githubusercontent.com/volatilityfoundation/community3/master/Stelte_Evtx/evtx.py"},
        ],
    },
    {
        "id": "silva-multiyara",
        "plugin_name": "multiyara.MultiYara",
        "title": "Multi-YARA Scanner",
        "description": "Runs curated third-party YARA rule sets (with optional auto-clone/pull of external rule repositories) against a memory image.",
        "os": ["windows", "linux", "mac"],
        "author": "Silva (Volatility plugin contest submission)",
        "source_repo": "https://github.com/volatilityfoundation/community3",
        "homepage": None,
        "files": [
            {"path": "multiyara.py", "url": "https://raw.githubusercontent.com/volatilityfoundation/community3/master/Silva_Multi_Yara/multiyara.py"},
        ],
    },
    {
        "id": "sheffer-docker",
        "plugin_name": "docker.Docker",
        "title": "Docker Container Forensics",
        "description": "Linux-namespace-aware Docker container forensics plugin: enumerates containers and their processes/mounts/network config from a host memory image.",
        "os": ["linux"],
        "author": "Sheffer & Shaked (Volatility plugin contest submission)",
        "source_repo": "https://github.com/volatilityfoundation/community3",
        "homepage": None,
        "files": [
            {"path": "docker.py", "url": "https://raw.githubusercontent.com/volatilityfoundation/community3/master/Sheffer_Shaked_Docker/plugins/docker.py"},
        ],
    },
    {
        "id": "moreira-mountinfo",
        "plugin_name": "mountinfo.Mountinfo",
        "title": "Mountinfo",
        "description": "Reconstructs each Linux process's mount namespace from /proc/<pid>/mountinfo-equivalent kernel structures in memory.",
        "os": ["linux"],
        "author": "Moreira (Volatility plugin contest submission)",
        "source_repo": "https://github.com/volatilityfoundation/community3",
        "homepage": None,
        "files": [
            {
                "path": "mountinfo.py",
                "url": "https://raw.githubusercontent.com/volatilityfoundation/community3/master/Moreira_Mountinfo/vol3_mountinfo_plugin_files/volatility/framework/plugins/linux/mountinfo.py",
            },
        ],
    },
]


def fetch(url: str) -> bytes:
    req = urllib.request.Request(url, headers={"User-Agent": "vol3tron-catalog-fetcher"})
    with urllib.request.urlopen(req, timeout=30) as resp:
        return resp.read()


def build_catalog() -> dict:
    plugins = []
    for entry in SOURCES:
        files = []
        for f in entry["files"]:
            print(f"Fetching {f['url']} ...", file=sys.stderr)
            try:
                data = fetch(f["url"])
            except urllib.error.URLError as exc:
                print(f"  FAILED: {exc}", file=sys.stderr)
                raise SystemExit(f"Could not fetch {f['url']}: {exc}")
            files.append({
                "path": f["path"],
                "url": f["url"],
                "size": len(data),
                "sha256": hashlib.sha256(data).hexdigest(),
            })
        plugins.append({
            "id": entry["id"],
            "plugin_name": entry["plugin_name"],
            "title": entry["title"],
            "description": entry["description"],
            "os": entry["os"],
            "author": entry["author"],
            "source_repo": entry["source_repo"],
            "homepage": entry["homepage"],
            "files": files,
        })

    return {
        "schema_version": SCHEMA_VERSION,
        "generated_at": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "plugins": plugins,
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "-o", "--output",
        default=str(Path(__file__).with_name("catalog.json")),
        help="Path to write catalog.json to (default: alongside this script)",
    )
    args = parser.parse_args()

    catalog = build_catalog()

    out_path = Path(args.output)
    out_path.write_text(json.dumps(catalog, indent=2) + "\n", encoding="utf-8")
    print(f"Wrote {len(catalog['plugins'])} plugins to {out_path}", file=sys.stderr)


if __name__ == "__main__":
    main()
