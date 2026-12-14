# General single-player fixes

This branch starts from Valve commit `80092f45d567dd680e798f1f9245e719f5fe2155` and carries selected HL2/Episodic game-code fixes and campaign compatibility resources. The active test target is **Windows x64 on the TF2 engine with Rubikon**. Further single-player changes are being reviewed individually.

## Included changes

- Preserve a pending absolute view-angle correction in `CBasePlayer::RunNullCommand()`, fixing the wrong view direction after loading a save.
- Use a zero movement timestep while an HL2 or Episodic single-player game is paused. The existing exception for enabled noclip movement during pause remains active.
- Set the corresponding client-side collapsible flag for zero-offset datatables using the standard static receive proxy. This addresses the reported `DT_AR2Explosion/baseclass` / `CreateDecoders failed` error on the tested TF2 engine.
- Enable HL2 and Episodic project generation in VPC.
- Transmit the active intro camera, preserve blend timestamps, initialize client FOV state, and handle zero-duration FOV transitions.
- Preserve fractional material-control values and server transition times, support material aliases, and read optional model metadata for scene-compatible skins and default prop animations.
- Include the shared Alyx, Vortigaunt, Dog, and `blackout` models and animation dependencies assembled for HL2 and both Episodes.
- Include `game/mod_episodic` resources and mount its custom content relative to `gameinfo.txt`.

The camera and resource changes were carried over from the tested `episodic-singleplayer-fixes` branch. The pause scope and model-metadata guards were adjusted as described below. This new branch has not yet been linked or tested in-game as a complete package.

### Compile-time scope

`HL2_DLL` is also defined by the HL2DM server project. The pause fix therefore uses `HL2_DLL && !HL2MP`, covering HL2 and Episodic single-player builds. The client-side HL2 family macro is `HL2_CLIENT_DLL`.

The added model-metadata readers in `props.cpp` and `MaterialModifyControl.cpp` use common SDK types and optional model keys, so their `HL2_EPISODIC` guards were removed. The existing episode-specific gameplay conditions elsewhere in Valve's code retain their original scope.

## Build and test

Use the tools listed in the upstream [README](README.md). Run `src/createallprojects.bat`, open the generated solution, and build **Client (Episodic)** and **Server (Episodic)** with their dependencies in **Release | x64**. Generate the solution and project files locally.

The mod resources are included in `game/mod_episodic`. Install Half-Life 2 with Episode One and Episode Two content, Source SDK Base 2013 Multiplayer (App ID `243750`), and TF2. Model textures are loaded from the mounted game content. Check the paths in `gameinfo.txt`: its additional `hl2_complete` paths reflect the tested installation and are installation-dependent.

Launch through `tf_win64.exe` with `-game <absolute path to game/mod_episodic> -rubikon`. Keep each build's fresh test saves separate.

Rubikon's native physics save/restore is used directly. The legacy `-episodic_fix_physrestore` adapter is absent from this branch.

## Current test results and remaining work

The affected translation units passed Release x64 compilation in 24 file/configuration combinations: the server changes in HL2, Episodic, HL2DM, and TF2 configurations, and the intro/material client changes in HL2 and Episodic configurations. This checks compilation; a complete DLL build and in-game regression pass for this branch remain pending.

In the maintainer's Valve-code control build, with only the receive-table compatibility fix added, vehicles and scanners restored successfully using Rubikon. The old scanner flight-controller fix is therefore not part of this baseline. These results cover the tested scenarios, rather than every map or physics object.

The barnacle tongue also breaks in that control build after swallowing prey. A complete fix is still under investigation and has not been included here. The confirmed fix preventing a barnacle from re-grabbing its own spat debris is separate from the unresolved tongue recovery issue.

Further game-code and campaign compatibility changes will be transferred individually after their need and behavior on Rubikon have been checked.

## Upstream proposals

The separate `fix/restored-view-angles` and `fix/episodic-pause-movement` branches each contain only their respective player-code fix for upstream review. The camera, models, material controls, mod resources, and Rubikon documentation belong to `general-singleplayer-fixes`.

## Legacy branch

The `episodic-singleplayer-fixes` branch is retained as a reference for the previous standard VPhysics work. Further maintenance of its legacy VPhysics adapter has ended; new physics compatibility work targets Rubikon.

## Reports

Please report crashes, errors, or unexpected behavior in the [fork's issues](https://github.com/4Rock4/source-sdk-2013/issues). Include the code revision, engine build, launch options, map, reproduction steps, and relevant console output.

The upstream [LICENSE](LICENSE), [CONTRIBUTING](CONTRIBUTING), and [third-party notices](thirdpartylegalnotices.txt) apply.
