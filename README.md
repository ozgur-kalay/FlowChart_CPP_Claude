# FlowChart

A Windows desktop app for drawing flowcharts: nodes, junctions, questions,
groups (which can be nested), text and notes, joined by connectors. Charts
are organised into projects and saved automatically.

Version 1.0.0. Written in C++20 with raylib.

**Proprietary software. All rights reserved.** No use, copying, modification
or distribution without written permission from the owner. See
[LICENSE](LICENSE).

## Building (Windows)

You need:

- MSYS2 UCRT64 with Clang (`C:/msys2/ucrt64/bin/clang++.exe`)
- CMake and Ninja
- A static raylib build. CMake expects it at
  `C:/Development/GameEngines/raylib/build/raylib` (with `Debug/`, `Release/`
  and `include/` inside). Point it elsewhere with `-DRAYLIB_ROOT=<folder>`.

Debug build:

```
cmake --preset debug
cmake --build --preset debug
```

Output: `build/debug/FlowChart.exe`. A dev build keeps its settings and
imported fonts inside the repository folder.

## Making the installer

Install Inno Setup 7 (https://jrsoftware.org/isdl.php) once, then:

```
cmake --preset installer
cmake --build --preset installer --target installer
```

Output: `build/installer/FlowChart-Setup-<version>.exe`. It installs for the
current user (no admin needed) into `%LOCALAPPDATA%\Programs\FlowChart`. The
installed app keeps its settings and imported fonts in `%APPDATA%\FlowChart`.

## Third-party components

nlohmann/json (MIT) and raylib (zlib). See
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
