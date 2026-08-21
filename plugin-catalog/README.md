# Vol3tron plugin catalog

`catalog.json` is a curated index of publicly-available, community-written Volatility 3 plugins. Vol3tron's Plugin Manager fetches this file to let you browse and install third-party plugins instead of hunting for them yourself.

Nothing is hardcoded to this repo — Vol3tron's catalog URL (Settings, or typed directly into the catalog browser) can point at any URL serving this JSON shape, e.g. a public repo's raw file:

```
https://raw.githubusercontent.com/<owner>/<repo>/<branch>/plugin-catalog/catalog.json
```

This particular repo is currently **private**, so that pattern doesn't resolve for it (`raw.githubusercontent.com` requires auth on private repos, which Vol3tron's downloader doesn't send) — no default catalog URL is set in Vol3tron because of that. If you make the repo public, or self-host `catalog.json` somewhere public, that's a real working catalog URL to set as the default.

## Format

```jsonc
{
  "schema_version": 1,
  "generated_at": "2026-08-20T13:07:04Z",
  "plugins": [
    {
      "id": "forensicxlab-keepass",        // stable id, used as the local install folder name
      "plugin_name": "keepass.Keepass",     // the name Volatility 3 invokes on the CLI
      "title": "KeePass Master Password Recovery",
      "description": "...",
      "os": ["windows"],
      "author": "forensicxlab",
      "source_repo": "https://github.com/forensicxlab/volatility3_plugins",
      "homepage": "https://www.forensicxlab.com/posts/keepass/",
      "files": [
        { "path": "keepass.py", "url": "https://raw.githubusercontent.com/...", "size": 5066, "sha256": "..." }
      ]
    }
  ]
}
```

`files` is a list rather than a single URL so a plugin that needs more than one module can list each one; they're downloaded preserving the given relative `path` under the plugin's own install folder. `size`/`sha256` are computed at catalog-build time from the actual bytes fetched, so Vol3tron can show a fingerprint before the plugin is enabled, and flag it if a later download doesn't match (the upstream repo changed since the catalog was built).

## Regenerating the catalog

`fetch_plugin_catalog.py` re-downloads every file listed in its `SOURCES` list and rebuilds `catalog.json` with fresh sizes/hashes. It does not crawl the web for new plugins on its own — that's deliberate, so nothing gets added to the catalog without a human deciding it belongs there. To add a plugin: add an entry to `SOURCES` in the script, then re-run it.

```
python fetch_plugin_catalog.py
```

Only the Python standard library is required.

## Curation notes

Every entry here was found via a search for real, existing Volatility 3 community plugin repositories (`volatilityfoundation/community3`, `daddycocoaman/volplugins`, `Immersive-Labs-Sec/volatility_plugins`, `forensicxlab/volatility3_plugins`) and verified to contain an actual downloadable `.py` plugin file — not just a write-up or slide deck. A few repo entries were deliberately left out: some community3 submissions are PDF/PPTX write-ups with no accompanying code, and one (`Gerhart_Hyper_V`) depends on closed-source DLL/SYS files the author distributes separately and patches volatility3's own framework files rather than dropping in as a plugin, which doesn't fit this catalog's "self-contained, drop-in plugin" model.

Two entries that *were* in this catalog got removed after actually failing in practice: `forensicxlab-anydesk` and `forensicxlab-prefetch` both do `from volatility3.plugins.windows import filescan` at their own top level. With the currently-supported volatility3 release (2.28.0), loading either one via `-p` (Volatility's external-plugin-directory flag, which eagerly imports every `.py` file in the directory before running anything) triggers a circular-import `AttributeError` in volatility3's own `poolscanner`/`pool.py` module pair — and since `-p` imports the whole directory up front, one broken plugin blocks *every* plugin run, not just its own. Verified directly: `windows.filescan.FileScan` and `windows.poolscanner.PoolScanner` both import fine as normal built-in plugins (no `-p` involved), so this is specifically about how `-p` external loading interacts with a plugin that pulls in `filescan` at import time — not a broken plugin file in the ordinary sense, and not something Vol3tron can work around. No other entry in this catalog imports `filescan`, `poolscanner`, or anything from that dependency chain. If you want to re-add these, confirm they work against whatever volatility3 version is current at the time first.
