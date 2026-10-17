# Tooling

Portable tools live in `.tools/` (git-ignored). Set up 2026-10-17.

| Tool | Where | Use |
|---|---|---|
| Ghidra 12.1.4 (Ghidra MCP) | `D:\tools\ghidra-mcp\ghidra_12.1.4_PUBLIC` | Main workbench. Persistent projects in `D:\GhidraProjects` (create `NFSU2` for `speed2.exe`, `NFSU2_GC` for `Speed.elf`). |
| GameCubeLoader 1.3.1 (Cuyler36) | `.tools/ghidra-ext/GameCubeLoader`, installed to `%APPDATA%\ghidra\ghidra_12.1.4_PUBLIC\Extensions` | Gekko/Broadway language (paired singles) and DOL/REL loading. Its `extension.properties` says `version=12.1`; the installed copy is bumped to `12.1.4`. Loads after the Ghidra MCP restarts. |
| REA 6.5.0 (WSL) | `~/re/nfsu2/speed2.exe` | Second opinion: cold decompiles and rizin. Sessions are ephemeral; every new session re-analyses `speed2.exe` (about 3 min from WSL's own filesystem). Its snapshots cache answers, not the analysis. Cannot see Windows processes. |
| x64dbg snapshot 2026-05-27 | `.tools/x64dbg/release/x32/x32dbg.exe` | Live debugging of the 32-bit game: breakpoints on `0x406460`, hardware watchpoints on car fields. |
| Python venv: frida-tools 17.24.1, capstone 5.0.7, pefile | `.tools/py` | Frida: script hooks into the running game and log car snapshots before the ASI exists. Capstone: second-opinion disassembly. |
| Dolphin 2609a portable | `.tools/Dolphin-x64` | `DolphinTool extract` pulls `Speed.elf` from the GUGE69 image; the Dolphin debugger can watch the GC rumble calls live. |

## Hashes

- `speed2.exe` (PC v1.2 US): `f9dd86c054878ce6276beb07c1fd61874f7a1e4bf1f241b084c65b73e24168a7`
- x64dbg `snapshot_2026-05-27_12-11.zip`: `d41966dfc5b435a372798245300ca0ab7bb8e48bdbf48512c6fb20fcca427697` (matches the GitHub release digest)
- `GameCubeLoader-1.3.0-921504c-Ghidra_12.1.zip`: `9892f28fc1e7f19bb3fcec7cfb4ad2ab7504503b571d93de8b142a6f7bec8ed0` (matches the GitHub release digest)
- `dolphin-2609a-x64.7z`: `bbfd13bf9e6d2a4164a15c392b1f32a9b18150e5136746b388704608fbb60f76` (from dl.dolphin-emu.org; no published digest checked)

## Not installed

- Cheat Engine: no official portable build, and the installer bundles offers. x64dbg plus Frida cover memory watching.
- ReClass.NET: last release is old; Ghidra structs plus x64dbg cover it.
