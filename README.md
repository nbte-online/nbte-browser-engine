# nbte-browser-engine — the WebKit engine for the NBT Evo browser

Українською: [README.uk.md](README.uk.md).

Status: **alpha.** Runs in the ID6 emulator. Not run on a car yet.

`wkscreen` is the page engine behind the **Browser** app of [nbte.online](https://nbte.online) (BMW NBT Evo ID5/ID6
head unit, QNX 6.5, ARMv7). It is QtWebKit 5.212 on a static Qt 5.15, JavaScript without JIT, drawn straight into a
screen window. The Browser app starts it and talks to it through files in `/dev/shmem/browser/`.

This repository holds **our port only**: the build script, our patches, the QNX 6.5 headers and runtime we wrote, and
the engine program. Qt, QtWebKit, LLVM, ICU, OpenSSL and libxml2 are fetched from their upstream tarballs by sha256.
The ready binary is in the [releases](../../releases). Licenses: `LICENSE` (our files, MIT) and `NOTICE.md` (what
the binary contains).

## What is in it

| Path | What |
|---|---|
| `build.sh` | the cross build, in resumable stages: `./build.sh --status` |
| `patches/` | our edits to qtbase and QtWebKit, applied after fetch |
| `qnx-include/`, `netsurf-qnx/` | C/POSIX headers with the QNX 6.5 ABI (values measured on the unit, `probe/*.txt`) |
| `qnxrt/` | process entry, emulated TLS, DNS, link stubs maker, compiler wrappers |
| `qt-mkspec/` | the Qt mkspec for QNX 6.5 ARMv7 with clang |
| `shell/wkscreen.cpp` | the engine program: page, toolbar, controller ring, touch, track pad cursor, video through the unit's player |
| `shell/dashmux.h` | joins a DASH video and audio stream into one MP4 for the unit's player |
| `probe/` | small test programs for the unit's libc, threads, C++ runtime, ICU |

## Build

You need macOS or Linux with nix, and copies of these libraries **from your own unit** in `fwlibs/`:
`libc.so.3 libm.so.2 libsocket.so.3 libz.so.2` (and, if you have them, `libEGL.so.1 libGLESv2.so.1 libscreen.so.1`).
They are only used to make link stubs and are never published.

```bash
for p in clang lld llvm; do nix build --out-link toolchain/$p nixpkgs#llvmPackages_21.$p; done
./build.sh                       # all stages; it resumes after a failure
mkdir -p shell/bscreen && cd shell/bscreen && ../../out/qt/bin/qmake ../wkscreen.pro && make
```

Upload a rebuilt binary to the unit **under a new file name** (QNX caches executable images; a binary overwritten in
place crashes at start) and point `exe=` in the Browser's `engine.conf` at it.

A clean build from this repository has not been tried yet on another machine. Issues are welcome.

## Settings (environment)

| Variable | Default | What |
|---|---|---|
| `WK_LANG` | `en_US` | page language |
| `WK_STORE` | — | folder for cookies and local storage, kept across restarts |
| `WK_MEMORY_MB` | — | memory limit of the process |
| `WK_VIDEO_HEIGHT` | 480 | the highest video height picked from a DASH manifest |
