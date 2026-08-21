<p align="center">
  <img src="images/logo.png" width="388" alt="Vol3tron logo">
</p>

# Vol3tron

An unofficial Windows GUI front-end for [Volatility 3](https://github.com/volatilityfoundation/volatility3), written in MFC (Visual C++ 2019). Not affiliated with the Volatility Foundation.

Vol3tron doesn't reimplement any memory-forensics logic — it shells out to your existing Volatility 3 install (`vol.exe`, or `python.exe vol.py`), asking it for `-r csv` output, and renders that into a sortable/filterable grid with per-run tabs, a run history, and CSV export.

<p align="center">
  <img src="images/screenshot.png" width="700" alt="Vol3tron main window">
</p>

## Features

- Run any Volatility 3 plugin against a memory image from a native Windows GUI — no command line needed.
- Platform filter (Windows / Linux / macOS / All) narrows the plugin picker to what's actually relevant — auto-selected as soon as an image loads, via a quick, silent `banners.Banners` scan (toggle in Settings).
- Results land in a sortable, live-filterable grid, one per run, each in its own closable tab — run several plugins side by side without losing earlier output.
- Run history panel; double-click a past run to jump back to its tab if it's still open.
- Export the current tab or every open tab to CSV, plain text (aligned monospace table), PDF, or JSON.
- Works with either a pip-installed `vol.exe` launcher or a `python.exe` + `vol.py` source checkout — switch anytime in Settings.
- Third-party plugin manager: import a local `.py` file, or browse a hash-verified JSON catalog and install from it. Every install lands disabled by default, with an explicit trust warning (source, SHA-256) before you enable one — Volatility executes plugin code with your privileges.
- Automatic Python / Volatility 3 environment checks on startup, with one-click fixes (open the Python download page, `pip install volatility3`) when something's missing.
- Loading an image offers to immediately run `windows.info.Info` as a quick sanity check — toggle off anytime in Settings.
- File > Recent Images remembers past images (persisted across restarts) so you don't have to re-browse for one; a missing/moved file is detected and removed from the list automatically.
- Successful runs are cached to disk per (image, plugin, extra args) — re-running the exact same command against the exact same image loads instantly instead of re-invoking Volatility. Toggle in Settings, or Tools > Clear Result Cache to wipe it. Anything that writes files as a side effect (dumpfiles, procdump, moddump, a PID dump) is never cached, so that side effect never gets silently skipped.
- Run > Run All Plugins & Zip... runs every plugin relevant to the current platform against the loaded image, one at a time (checking the cache first), then bundles every successful CSV into a single ZIP for a quick triage pass. Dump-oriented plugins are skipped here since a batch run has no per-plugin place to pick a PID or output folder.
- Launches at a compact 800×600 and resizes (or maximizes) up from there — draggable from anywhere on the window, not just the title bar.
- Confirms before exiting — including via Esc, which an MFC dialog would otherwise close immediately with zero warning — and calls it out explicitly if a plugin is still running.
- Statically linked, portable single `.exe` (~2.6MB): no installer, no VC++ Redistributable, no other files to ship.

## How it compares

| | Vol3tron | Manual `vol.py`/`vol.exe` CLI | [Volatility Workbench](https://www.osforensics.com/tools/volatility-workbench.html) | Web UI ([VolUtility](https://github.com/kevthehermit/VolUtility) / [Evolve](https://github.com/JamesHabben/evolve)) |
|---|---|---|---|---|
| Volatility version | 3 | whatever you invoke (3 or 2) | 3 (v2.1 kept as a legacy option) | **2 only** — neither has picked up Volatility 3¹ |
| Interface | Native Windows GUI | none — terminal only | Native Windows GUI | Browser (self-hosted web app) |
| Setup | Single portable `.exe` (~2.6MB), no installer | Volatility 3 install (pip or source checkout) | Single zip, no installer, no separate Python needed | Python + a web framework, database (VolUtility: MongoDB), and Volatility installed as a library |
| Results view | Sortable, live-filterable grid; multiple runs side by side in their own tabs | raw stdout/CSV, one plugin at a time | Grid view, one command at a time | Table view, results persisted and searchable across images |
| Run history | Dedicated panel; jump back to any past run's tab | shell history only | `.CFG` files avoid reprocessing a run | Stored per image in the database |
| Export | CSV, plain text, PDF, JSON | manual shell redirection | Save to disk | not verified |
| Third-party plugins | Built-in manager — import a local file or a hash-verified catalog, disabled until you explicitly trust one | manual `-p` plugin directory | not verified | not verified |
| Dump a process's memory | Right-click a PID row, pick an output folder | manual `--dump`/`-o` flags | not verified | not verified |
| Copy a result row | Right-click or Ctrl+C | manual copy from the terminal | yes | not verified |
| Env. checks & one-click fixes | Detects missing Python/Volatility, offers to install/download | — | bundles everything needed | not verified |
| Update check | Built-in | — | not verified | not verified |
| Actively maintained | Yes | Yes (Volatility Foundation) | Yes | VolUtility: yes · Evolve: no (last release 2017) |
| Cost | Free, open source (MIT) | Free, open source | Free, open source | Free, open source |

¹ Both VolUtility and Evolve predate Volatility 3 (2020) and still depend on Volatility-2-era internals (e.g. `distorm3`, or Volatility "installed as a library") — Volatility 2 itself is now archived by the Volatility Foundation. "Not verified" above means the tool's own docs didn't say either way, not that the feature is absent — check the linked project if it matters for your workflow.

## Building

Requirements: Visual Studio 2019 with the "Desktop development with C++" workload and the MFC/ATL components.

Open `Vol3tron.sln` and build `Debug|x64` or `Release|x64` in the IDE, or use `build.bat` from a plain command prompt (no need to open Visual Studio at all — it locates MSBuild itself via `vswhere`):

```
build.bat                  Release|x64 build (default)
build.bat Debug             Debug|x64 build
build.bat Release rebuild   clean rebuild of Release|x64
build.bat Debug clean       clean the Debug|x64 output
```

The executable is written to `bin\x64\<Configuration>\Vol3tron.exe`.

**Portability**: Vol3tron links MFC and the CRT statically (`Use of MFC: Static`), so `Vol3tron.exe` has no runtime dependency on `MFC140u.dll`/`VCRUNTIME140.dll`/the VC++ Redistributable — copy the single Release exe (~2.6MB) to any x64 Windows machine and run it, no installer needed. Release also builds with size-optimized codegen (`/O1`, no PDB) to keep that file as small as reasonably possible while staying dependency-free.

## Running it

You need Volatility 3 available somewhere, either:

- **`pip install volatility3`**, which puts `vol.exe` on your `PATH` — this is the default in Settings ("Use vol launcher"), or
- a **git checkout** of the volatility3 repo, in which case pick "Use python.exe with a vol.py script" in Settings and point it at your `python.exe` and `vol.py`.

Then: pick a memory image, pick or type a plugin name (e.g. `windows.pslist.PsList`), and click Run. Results land in a new tab as a sortable grid; the filter box does a live substring search across all columns; right-click a tab (or the Close Tab button) to close it; the History panel keeps every run for the session and double-clicking a row jumps back to that run's tab if it's still open. File > Export Current Tab / Export All Tabs write to CSV, plain text, PDF, or JSON; the PDF and text renderings share the same monospace-aligned columns (long fields are truncated with "..." past 40 characters so one field doesn't blow out the whole table) and, for PDF, paginate automatically with the header row repeated on every page. JSON export writes `{"plugin": "...", "rows": [{...}, ...]}`, one object per row keyed by column header — every value comes out as a string, since that's already all Volatility's own CSV output preserves by the time Vol3tron reads it.

## Third-party plugins

Tools > Manage Plugins opens a manager for third-party Volatility 3 plugins, kept separate from Volatility's own built-ins:

- **Import Local File...** copies a `.py` plugin you already have into Vol3tron's plugin store (`%LOCALAPPDATA%\Vol3tron\Plugins`).
- **Browse Catalog...** fetches a JSON plugin catalog from a URL and lets you install an entry from it. No catalog URL is set by default — paste one into the catalog browser each time, or set a default under Settings > "Plugin catalog URL".
- Every install — local or catalog — lands **disabled**. Checking a catalog-sourced plugin's box shows a warning with its source URL and SHA-256 fingerprint before it's allowed to run; Volatility executes plugin code with your privileges, so only enable ones you trust. Catalog downloads are also checked against the hash recorded when the catalog was built, and you're warned if it doesn't match (the upstream file changed since then).
- Enabled plugins are passed to Volatility via `-p`, rebuilt fresh on every run.

`plugin-catalog/catalog.json` in this repo is a real, hand-curated, hash-verified starter catalog (11 plugins pulled from `volatilityfoundation/community3`, `daddycocoaman/volplugins`, `Immersive-Labs-Sec/volatility_plugins`, and `forensicxlab/volatility3_plugins`); see `plugin-catalog/README.md` for the schema, how to regenerate it, and why two other candidates were removed after actually failing in practice. This repo is currently **private**, so its raw GitHub URL won't work as a catalog source unless you make it public (`raw.githubusercontent.com` 404s without auth on a private repo) — self-host `catalog.json` somewhere public instead, or paste any other URL serving the same JSON shape into the catalog browser.

## Environment checks

On startup (and on demand via Tools > Check Environment), Vol3tron checks whether Python and Volatility 3 are actually runnable with your current Settings:

- **Python** (`<scriptPythonPath> --version`) — if missing, offers to open the official Python download page. Only strictly required for the "python.exe + vol.py" invocation mode, but checked either way since it's also what `pip` used to install `vol.exe`.
- **Volatility 3** — runs the exact command Vol3tron would use for a real plugin (`vol.exe -h`, or `python.exe vol.py -h`) and, if that fails, offers to install it via `pip install volatility3` (vol launcher mode) or points at the Volatility 3 GitHub page (script mode, since a missing/wrong `vol.py` path isn't something pip can fix).

Nothing is ever installed without asking first — same rule as the plugin catalog above.

## Notes

- Volatility's own progress/log output goes to stderr and isn't parsed; only the `-r csv` stdout stream is read. A non-zero exit code or launch failure shows the plugin's stderr in a message box. Since there's no real percentage to report, a marquee progress indicator next to the status bar just shows a run is in flight (rather than the UI having hung) until it completes.
- The "Extra args" field and the Settings "Extra global arguments" field are passed through to the command line as typed — quote values with spaces yourself (e.g. `--pid "1234"`).
- The plugin combo box is pre-populated with common Windows/Linux/Mac plugin names but accepts any plugin name Volatility 3 recognizes.
- Plugins that dump files (`windows.dumpfiles.DumpFiles`, `procdump`, `moddump`, and similar) are passed `-o` pointing at a fresh, timestamped subfolder per run under Settings > "Dumped file output directory" (`%LOCALAPPDATA%\Vol3tron\Dumps` by default), instead of Volatility's own default of dumping into whatever directory Vol3tron happened to be launched from.
- Exiting always asks for confirmation first — via File > Exit, the title bar's Close button, the system menu, or the Esc key (which otherwise closes an MFC dialog immediately with no prompt at all). If a plugin is currently running, the prompt says so explicitly and warns that exiting cancels it and loses its results.

## Feedback

Found a bug, have a suggestion, or an idea for a feature? Feel free to open an issue on [GitHub](https://github.com/alternat0r/vol3tron/issues) — all of it is welcome.

## License

Vol3tron itself is [MIT licensed](LICENSE). That covers this repo's own code only — it doesn't bundle or redistribute Volatility 3 (which has its own, separate license) or any third-party plugin; the plugin catalog just links to plugin authors' own repos, each under whatever license they chose.
