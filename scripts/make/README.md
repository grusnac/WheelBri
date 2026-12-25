# scripts/make

Build and test shortcuts for MSYS2 UCRT64, run from the repo root. Each script's header says the same in more
detail. A new script sources `common.sh` and gets a line here.

| Script | What |
|---|---|
| `app.sh` | incremental build + start the app as you left it (its own options may follow, as `--target T`). `--test` runs all tests first and starts nothing on a failure, `--test-failed` only the last run's failed ones, `--no-start`, `--as-user` (needs `wheelbri-helper --console`), `--config FILE` |
| `rebuild.sh` | clean rebuild |
| `ui.sh` | the window only |
| `shim.sh [--off] <game folder>` | put or remove the shim |
| `shim-x86.sh` | 32-bit shim |
| `setup-msvcrt.sh` | the installer, against msvcrt |
| `logi.sh` | Logitech SDK stand-in DLL |
| `drivers.sh` | the drivers |
| `all.sh` | everything |
| `package.sh` | the Windows package (installer) |
| `clean-pc.sh` | removes everything WheelBri put on the PC |
| `measure.sh` | CPU, memory, handles, from outside |
| `g923-capture.sh` | guided USB capture and decode of a real G923 (`tools/g923-capture/README.md`) |
| `shots.sh` | the docs' app screenshots from the real window: `--scene`, `--list`, `--to-docs` |
| `release.sh` | next version: bump, changelog, commit, tag, push. `--minor`, `--major`, `--dry-run` |
