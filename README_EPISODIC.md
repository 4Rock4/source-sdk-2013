# HL2/Episodic single-player fixes for Windows x64

This branch contains selected game-code fixes and compatibility workarounds for HL2/Episodic single-player mods on Windows x64. It is not a complete single-player fix pack. GameUI and broader `hl2_expansion` work are maintained separately.

**The fixes have been tested in an HL2/Episodic mod on both Source SDK Base 2013 Multiplayer x64 and the TF2 x64 engine base.** TF2 here means using its engine binaries to run the HL2/Episodic mod.

The fixes were ported from a locally tested Episodic codebase. Final build and runtime validation of this fork are currently in progress.

## Requirements

- Steam running under your Windows user account.
- Source SDK Base 2013 Multiplayer installed through Steam, App ID `243750`.
- Half-Life 2 installed with Episode One and Episode Two content. The supplied `gameinfo.txt` mounts episode content through App ID `220`.
- Team Fortress 2 installed for testing its engine base.
- Visual Studio 2022 with Desktop development with C++, MSVC v143, and a Windows 10 or Windows 11 SDK.
- Python 3.13 or later, as required by the upstream SDK build instructions.

Check that the content paths referenced by [gameinfo.txt](game/mod_episodic/gameinfo.txt) exist on your installation. Its additional `hl2_complete` search paths reflect the tested local setup and are installation-dependent; this repository does not provide those archives.

## Build

Run `src/createallprojects.bat`, open the generated `src/everything.sln`, and build **Client (Episodic)** and **Server (Episodic)** with their dependencies in **Release | win64**. The DLLs are copied to `game/mod_episodic/bin/x64`.

**Each mod author generates the project files locally.** Generated `.sln`, `.vcxproj`, build outputs, and personal IDE settings are not published. Regenerate the projects after changing VPC scripts.

## Launch options

These custom options are implemented by the DLLs built from this branch:

| Engine base | Required compatibility options |
|---|---|
| Source SDK Base 2013 Multiplayer x64 | `-episodic_fix_localtransfer -episodic_fix_physrestore` |
| TF2 x64 | `-episodic_fix_physrestore` |

Use `+cl_localnetworkbackdoor 1` when testing the local-transfer path. Its crash did not reproduce on the tested TF2 engine build, so the SDK-specific LocalTransfer workaround is not needed there.

`-dev` and `-console` are optional development conveniences. The other fixes do not require separate launch switches.

### SDK engine example

Replace the repository and Steam paths with your own:

```powershell
$repoRoot = 'C:\src\source-sdk-2013'
$sdkRoot = 'C:\Steam\steamapps\common\Source SDK Base 2013 Multiplayer'
$modDir = Join-Path $repoRoot 'game\mod_episodic'
Set-Location $sdkRoot
& .\hl2_win64.exe -game $modDir -dev -console -episodic_fix_localtransfer -episodic_fix_physrestore +cl_localnetworkbackdoor 1
```

### TF2 engine example

```powershell
$repoRoot = 'C:\src\source-sdk-2013'
$tf2Root = 'C:\Steam\steamapps\common\Team Fortress 2'
$modDir = Join-Path $repoRoot 'game\mod_episodic'
Set-Location $tf2Root
& .\tf_win64.exe -game $modDir -dev -console -episodic_fix_physrestore +cl_localnetworkbackdoor 1
```

Here, TF2 means using its engine executable and binaries to run the HL2/Episodic mod. Start the appropriate executable explicitly when comparing the two engine bases.

For Visual Studio debugging, use the same executable, working directory, absolute `-game` path, and compatibility options. Each author configures their own debugger settings locally.

The included chapter configurations currently launch `sdk_vehicles` as a test map. You can also enter `map sdk_vehicles` in the console. Original HL2 and episode maps depend on the installed game content and configured search paths.

## Supported binary profiles

| Component | Tested Steam build |
|---|---|
| SDK LocalTransfer workaround | Source SDK Base 2013 Multiplayer `17413218`, Windows x64 |
| Legacy VPhysics adapter | Source SDK Base 2013 Multiplayer `17413218`, Windows x64 |
| Legacy VPhysics adapter | Team Fortress 2 `26937511`, Windows x64 |

The build-specific paths validate relevant binary identifiers and instruction bytes before enabling their behavior. Other versions and future engine updates require separate verification.

## Included changes

- **View angles after loading:** preserve the pending absolute view correction in `CBasePlayer::RunNullCommand()`.
- **Pause movement:** use a zero timestep for paused Episodic movement, retaining the existing enabled-noclip exception.
- **Level-transition disconnects:** raise the local single-player string-command quota to `512` and restore its previous value when the session ends, if the workaround's value is still active. This addresses `TooManyCommands`; the source of the command burst has not been diagnosed.
- **SDK LocalTransfer:** apply the supported engine correction in process memory when explicitly enabled.
- **VPhysics save/restore:** adapt affected legacy object-ID reads, world-object mapping, wheel records, and physics object lists.
- **Barnacle restore:** reconstruct missing tongue/prey physics relationships and guard updates when the tongue spring is absent.
- **Field metadata:** correct `CUtlMap` element sizes, x64 task-failure record width, path-target handle types, and world physics object record width.
- **Legacy turrets:** map old numerical `bullet` types to named ammunition when no ammunition name is supplied.

## Why workarounds are needed

The relevant engine and VPhysics implementation source is not part of the public SDK. Game-code defects can be fixed directly, while problems inside those closed components require an upstream correction or a mod-side workaround.

The compatibility paths are opt-in and limited to recognized binaries. The LocalTransfer correction changes process memory, leaving `engine.dll` on disk unchanged. The VPhysics adapter operates through the mod's save/restore integration and does not replace `vphysics.dll`.

This is a practical solution under those constraints. An upstream correction from Valve remains the preferred long-term solution.

## Save compatibility and testing

Use fresh saves created with the rebuilt DLLs for validation. Older saves may already contain incomplete physics data; recovery is not guaranteed. New physics-list records should not be assumed readable by unmodified game DLLs.

Run these checks separately on each supported engine base:

1. Start a local single-player map with the appropriate compatibility options.
2. Save and load, checking position and view direction.
3. Open and close the pause menu during movement and in the air, checking for an additional position jump.
4. Save and load with an airboat or jeep and representative physics objects present.
5. Save and load while a Barnacle is holding prey, checking its tongue and holding behavior.
6. Perform a level transition and check for a string-command-quota disconnect.
7. Save again and check for the previously reported field-type warnings.

Record the engine build, options, map, and results. Compilation alone does not verify runtime or save compatibility.

## Troubleshooting

- **Unsupported binary reported:** compare the engine version with the supported profiles; the build checks intentionally decline unknown layouts.
- **Mod DLL fails to load:** check the x64 executable, both rebuilt DLLs, and the absolute `-game` path.
- **Missing resources:** inspect the `path` console output and the installed content referenced by `gameinfo.txt`.
- **Post-build copy fails:** close the running mod and rebuild the affected project.
- **New headers are missing from Solution Explorer:** regenerate the projects after updating VPC.

## Report a problem

If you encounter crashes, errors, or unexpected behavior with these fixes, please let us know by opening an [issue in this fork](https://github.com/4Rock4/source-sdk-2013/issues). Include your engine build, launch options, steps to reproduce, and any relevant logs.

## References and credit

- [ValveSoftware/source-sdk-2013](https://github.com/ValveSoftware/source-sdk-2013)
- [SaveRestore discussion, issue #629](https://github.com/ValveSoftware/source-sdk-2013/issues/629)
- [LocalTransfer discussion, issue #610](https://github.com/ValveSoftware/source-sdk-2013/issues/610). The SDK LocalTransfer correction is based on the work documented there by **ficool2**.

See the original [README](README.md), [LICENSE](LICENSE), and [third-party notices](thirdpartylegalnotices.txt) for upstream project information.
