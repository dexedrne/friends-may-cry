# Friends May Cry

Friends May Cry builds on the full Roxas May Cry campaign and combat. It adds playable Xion and Axel with their own movesets, character switching in Friends Are Everything, and Arena. The Windows OpenKH preview includes offline Arena Practice. The native build carries the newer Arena modes.

**[Download OpenKH ZIP 0.1.4](https://vyvanse.beer/downloads/friends-may-cry-v0.1.4-openkh.zip)** (1.23 GiB)

## Install with OpenKH

1. Set up OpenKH Mods Manager for the Steam PC release of KH2 Final Mix. Install Panacea and extract your game data in the setup wizard. [OpenKH Mods Manager documentation](https://openkh.dev/tool/GUI.ModsManager/)
2. Back up your saves. Add the ZIP as a local mod. It includes the Roxas May Cry base, so disable standalone Roxas May Cry, older Friends builds, and their separate overlays.
3. Enable Friends May Cry and select **Mod Loader → Build and Run**. Use a fresh save slot for the preview.
4. Pick **Friends Are Everything** to play as Roxas, Xion, or Axel. Open **Arena** on the title screen for Practice, Combo Dummy, or Network Versus setup. Offline practice has 20 fighter selections.

This is a Steam PC preview. Windows gameplay and live multiplayer still need a hands-on pass. The OpenKH ZIP SHA-256 is `064df71ad9351638b40d85f23788d9da6807ca1fb0d50776442298d9bda88a00`.

### OpenKH 0.1.4

The ZIP contains every file path from Roxas May Cry 1.2.9 and 1.3.0, with a combined Windows DLL and updated tables, title art, and character assets. The campaign keeps RMC combat, difficulty settings, Holo-Missions, late-game and ending content, and postgame.

- Arena is a title-screen entry. Practice opens with a Normal CPU by default. Combo Dummy opens with a passive opponent.
- Practice starts with 360 HP for each fighter. The HUD uses the same health as Practice.
- Combo Dummy refills its HP when depleted and runs without a timer. CPU sparring has optional round limits. R3 resets HP and positions.
- In **Combo Dummy → Options / Start**, choose **Close** or **Dash Range** on the **Start gap** row. The dummy holds its starting position until the first damaging hit, when the game takes over its motion for launches and knockback. **R3** restores the chosen spacing.
- Timed Practice pauses its clock while the game menu is open. When you reset with **R3**, custom fighters require a fresh press for held combat buttons.
- Custom Practice fighters attack with B and jump with A.

Build the [Windows DLL source](pc/native/) against your supported Steam executable with `make -C pc/native KH_EXE=/path/to/kh2fm.exe all check-settings check-character check-branches`.

## Native runtime edition

[Download Native Arena Pack 0.1.0](https://vyvanse.beer/downloads/friends-may-cry-v0.1.0-arena-pack.zip) (900 MiB) · [Source preview ZIP](https://vyvanse.beer/downloads/friends-may-cry-v0.1.0-source.zip)

The Arena Pack contains the mod assets for Friends Are Everything and Arena. It requires a matching Friends May Cry native build and a supported Steam copy of KH2 Final Mix.

### Install the native pack

1. Use the [build guide](BUILD.md) to prepare a matching runtime and your own English KH2 game data.
2. Close the native app and back up its Documents folder, including Saves. Extract the ZIP and place its `rmc`, `looks`, and `logos` folders in Documents. Move the old copies of just those three folders aside first.
3. Open Friends May Cry and choose **Arena** from the title screen.

The ZIP SHA-256 is `3b1d0bf3afea7914a79198316efc009832aefb9651842c52f930c8f778923ccc`.

### Native Arena modes

- **Network Versus** for one-on-one matches with configurable HP up to 360.
- **Practice** with a combo dummy, saved positions, air resets, and defensive responses.
- **Watch CPU Match** with adjustable difficulty.
- **Level 1 Gauntlet** and **Solo Riku** for single-player challenges.

**B** confirms and attacks. **A** cancels and jumps. The ongoing goal is for each fighter to feel the same in campaign and Arena, with consistent movement, input timing, and movesets. The current development build has passed 114 Arena checks on Linux. Full campaign and Arena parity, online guest verification, and iPhone verification are still in progress.

Read the [build guide](BUILD.md) for dependencies and two standalone rules tests.

## Related projects

- [Roxas May Cry](https://github.com/dexedrne/roxas-may-cry) is the separate OpenKH PC campaign. Version 1.3.0 has two playable looks, Roxas and unhooded KH3 Xion, with the same Roxas moveset.
- [KH2 native runtime](https://github.com/dexedrne/nmc-recomp) covers the underlying runtime for iPhone, macOS, and Linux.
- [Kingdom Hearts projects on vyvanse.beer](https://vyvanse.beer/kh-mods/)

Kingdom Hearts belongs to its respective owners.
