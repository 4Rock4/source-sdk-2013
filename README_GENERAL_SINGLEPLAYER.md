# General single-player fixes

This branch starts from Valve commit `80092f45d567dd680e798f1f9245e719f5fe2155` and carries selected HL2/Episodic game-code fixes. The active test target is **Windows x64 on the TF2 engine with Rubikon**. This is an initial source-code baseline; transferring the mod resources and the remaining campaign compatibility changes is still pending.

## Included changes

- Preserve a pending absolute view-angle correction in `CBasePlayer::RunNullCommand()`, fixing the wrong view direction after loading a save.
- Use a zero movement timestep while an Episodic game is paused. The existing exception for enabled noclip movement during pause remains active.
- Set the corresponding client-side collapsible flag for zero-offset datatables using the standard static receive proxy. This addresses the reported `DT_AR2Explosion/baseclass` / `CreateDecoders failed` error on the tested TF2 engine.
- Enable HL2 and Episodic project generation in VPC.

These changes were carried over unchanged from the tested `episodic-singleplayer-fixes` branch. This new branch has not yet been built or tested in-game as a complete package. The pause change currently applies to `HL2_EPISODIC` builds.

## Build and test

Use the tools listed in the upstream [README](README.md). Run `src/createallprojects.bat`, open the generated solution, and build **Client (Episodic)** and **Server (Episodic)** with their dependencies in **Release | x64**. Generate the solution and project files locally.

For the current tests, use the existing HL2/Episodic mod resources with their installed Steam game content and launch through `tf_win64.exe` with `-game <mod directory> -rubikon`. Keep each build's fresh test saves separate.

Rubikon's native physics save/restore is used directly. The legacy `-episodic_fix_physrestore` adapter is absent from this branch.

## Current test results and remaining work

In the maintainer's Valve-code control build, with only the receive-table compatibility fix added, vehicles and scanners restored successfully using Rubikon. The old scanner flight-controller fix is therefore not part of this baseline. These results cover the tested scenarios, rather than every map or physics object.

The barnacle tongue also breaks in that control build after swallowing prey. A complete fix is still under investigation and has not been included here. The confirmed fix preventing a barnacle from re-grabbing its own spat debris is separate from the unresolved tongue recovery issue.

Further game-code and campaign compatibility changes will be transferred individually after their need and behavior on Rubikon have been checked.

## Legacy branch

The `episodic-singleplayer-fixes` branch is retained as a reference for the previous standard VPhysics work. Further maintenance of its legacy VPhysics adapter has ended; new physics compatibility work targets Rubikon.

## Reports

Please report crashes, errors, or unexpected behavior in the [fork's issues](https://github.com/4Rock4/source-sdk-2013/issues). Include the code revision, engine build, launch options, map, reproduction steps, and relevant console output.

The upstream [LICENSE](LICENSE), [CONTRIBUTING](CONTRIBUTING), and [third-party notices](thirdpartylegalnotices.txt) apply.
