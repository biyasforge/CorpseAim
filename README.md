# Necromancy Aim Fix (Corpse Aim)

An SKSE plugin for Skyrim Special Edition / Anniversary Edition: raise-dead spells aim themselves at a corpse they
can raise. While you charge, every body the spell can raise glows; on release the spell goes to the glowing body
nearest your crosshair. The level cap is read live (perks, school power from potions/gear/buffs, dual casting), and
when the crosshair is already on a body the spell is left to the game. Works with vanilla and modded necromancy (any
spell, scroll or staff with a Reanimate effect). No ESP, no edited records.

Status: 1.0.0, released on Nexus as "Necromancy Aim Fix - Reanimate Spells Auto-Target Corpses".
Nexus page text: [nexus/description.bbcode](nexus/description.bbcode). Design: [docs/design.md](docs/design.md).

## Build

Requirements: Windows, Visual Studio 2022 Build Tools (C++ workload), Git, CMake and Ninja.

Run `build.bat`. If `..\tactical-combat` exists, its CommonLibSSE-NG and vcpkg are reused; otherwise they are
downloaded (first build 10-40 minutes). The DLL ends up in `out`, details in `build-log.txt`.

Unit tests (no game needed): `tests\run_tests.bat` (MSVC) or `tests/run_tests.sh` (Linux).

## Install (testing)

Copy `out\CorpseAim.dll` and `config\CorpseAim.ini` to `Data\SKSE\Plugins\` (or pack them as a mod in Vortex).
Log: `Documents\My Games\Skyrim Special Edition\SKSE\CorpseAim.log`.

## License

Copyright (C) 2026 BiyasForge. GPL-3.0-or-later, see [LICENSE.txt](LICENSE.txt).

Third-party: [CommonLibSSE-NG](https://github.com/alandtse/CommonLibVR) (GPL-3.0-or-later with exceptions),
spdlog, xbyak, DirectXTK (via vcpkg), doctest (MIT, tests only).
