# Vol3tron plugin catalog

`catalog.json` is a curated index of publicly-available, community-written Volatility 3 plugins. Vol3tron's Plugin Manager fetches this file to let you browse and install third-party plugins instead of hunting for them yourself.

Once this repo is pushed to GitHub, Vol3tron points at the raw file, e.g.:

```
https://raw.githubusercontent.com/<owner>/<repo>/<branch>/plugin-catalog/catalog.json
```

That URL (or any other URL serving the same JSON shape) is configurable in Vol3tron's Settings — nothing is hardcoded to this specific repo.

## Format

```jsonc
{
  "schema_version": 1,
  "generated_at": "2026-08-20T13:07:04Z",
  "plugins": [
    {
      "id": "forensicxlab-prefetch",       // stable id, used as the local install folder name
      "plugin_name": "prefetch.Prefetch",   // the name Volatility 3 invokes on the CLI
      "title": "Prefetch Parser",
      "description": "...",
      "os": ["windows"],
      "author": "forensicxlab",
      "source_repo": "https://github.com/forensicxlab/volatility3_plugins",
      "homepage": "https://www.forensicxlab.com/posts/prefetch/",
      "files": [
        { "path": "prefetch.py", "url": "https://raw.githubusercontent.com/...", "size": 17217, "sha256": "..." }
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
