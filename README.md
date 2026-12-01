# Friends May Cry

Friends May Cry builds on the full Roxas May Cry campaign and combat. It adds playable Xion and Axel with their own movesets, character switching in Friends Are Everything, and Arena. The Windows Arena playtest includes Practice, Combo Dummy, Level 1 Gauntlet, and Network Versus.

**[Download OpenKH ZIP 0.1.5](https://vyvanse.beer/downloads/friends-may-cry-v0.1.5-openkh.zip)** (1.23 GiB)

[Download the Windows Arena playtest ZIP](https://vyvanse.beer/downloads/friends-may-cry-playtest.zip). The playtest gives the Versus guest Axel’s three-hit ground and air combos from Friends Are Everything, with his right chakram. Tap Attack during a swing to queue one follow-up. Guard, Reversal, or Jump cancels that follow-up. Both fighters’ facing and combat motions synchronize on the guest. Use the updated relay on the host. Both Versus health bars synchronize at 40, 80, 120, and 360 HP. Results show final HP in host–guest order. In Preview 20, hold LT / L2 and press B / Circle for Light Dash. Attack at range also starts Light Dash. Press Attack again at close range for the ground or aerial combo. B attacks, A jumps, Square guards and R2 + Square triggers Reversal. In custom Practice, moving while pressing Square dodges. On a Windows guest keyboard, Enter attacks, Space jumps and Right Shift guards. Install the same playtest ZIP on both PCs for Network Versus.

Windows Preview 22 includes Larxene’s dagger combo, custom fighter hit recovery, and sparring CPU changes in the main playtest ZIP. Hold LT + B (L2 + Circle) for Light Dash. Tap Attack during a ground swing to queue the next hit. With Riku, jump and tap Attack for Falling Cut. Combo Dummy offers Close and Dash Range starting gaps.

The [Preview 22 Windows CPU update](https://github.com/dexedrne/friends-may-cry/releases/download/v0.1.6-preview.22/rmc-native.dll) lets Hard Roxas, Xion and Axel sparring partners use Light Dash from range and react to nearby attack wind-ups with Guard or Reversal. Replace `dll/rmc-native.dll` in the installed mod and rebuild in OpenKH.

**Press R3 during a Combo Dummy spell to reset and cast again immediately.** R3 ends pending spells from both fighters so delayed hits from the previous attempt clear with the drill. Both fighters return to their starting positions, face each other, and refill HP and MP. R3 ends MP Charge and clears the previous actions and active hits from the fighters and the player’s equipped weapons. Leaving the Gauntlet picker restores your Practice fighter.

**Level 1 Gauntlet.** Open **Arena → Level 1 Gauntlet**, select Roxas, Xion, or Axel, and choose **Start gauntlet**. Start with 20 HP against Axel in Sandlot. **Next fight** restores up to 5 HP before Larxene in Station Plaza and the final fight against Marluxia and Larxene together. Defeat both bosses to clear the gauntlet. **Retry gauntlet** restarts at fight one after a loss.

The Windows ZIP includes the Versus guest shortcut fix. Releasing L1 with a shortcut held requires a fresh press for attack, jump, Guard or Reversal.

In Windows Versus, pressing **Square / X** makes the Versus guest face the opponent and hold position through Guard. Preview 19 aligns Axel’s chakram with his posed glove during Guard and all six campaign combo attacks. [Compare Axel’s Guard poses](verification/axel-guest-guard.png). Hold **R2 / RT** first, then press **Square / X** for Reversal. In custom roster Practice, Reversal steps sideways and you can attack after 12 frames. Moving dodge steps away. Windows Arena credits weapon hits from either hand while the weapon belongs to the fighter.

Windows menu and combat tests cover HP carryover, retry, incoming damage, and defeating the final bosses in either order. A native gameplay replay cleared the exact Sandlot encounter and returned to the title screen with 4 HP. A hands-on Windows run is still pending.

[Compare Axel’s campaign and Versus combo poses](verification/axel-grip-combos.png).

## Install with OpenKH

1. Set up OpenKH Mods Manager for the Steam PC release of KH2 Final Mix. Install Panacea and extract your game data in the setup wizard. [OpenKH Mods Manager documentation](https://openkh.dev/tool/GUI.ModsManager/)
2. Back up your saves. Add the ZIP as a local mod. It includes the Roxas May Cry base, so disable standalone Roxas May Cry, older Friends builds, and their separate overlays.
3. Enable Friends May Cry and select **Mod Loader → Build and Run**. Use a fresh save slot for the preview.
4. Pick **Friends Are Everything** to play as Roxas, Xion, or Axel. Open **Arena** on the title screen for Level 1 Gauntlet, Practice, Combo Dummy, or Network Versus setup. Offline practice has 20 fighter selections.

This is a Steam PC preview. Windows gameplay and live multiplayer still need a hands-on pass. The OpenKH ZIP SHA-256 is `78140da6aa7b05687f2fcc297450543c89bb6783d24b6a74d171ee273ebc7675`.

### Try Network Versus on a LAN

1. On one PC with Python 3, copy `relay.py` from the playtest ZIP or download [relay.py](https://raw.githubusercontent.com/dexedrne/friends-may-cry/main/pc/net/relay.py). Open PowerShell in that folder. Run `py -3 relay.py --bind 192.168.1.40`, replacing the example with that PC’s LAN IPv4 address. Keep the relay running during the match. Its port is UDP 39751.
2. On **each** PC, close the game and Mods Manager. In PowerShell, set `$env:KHNMC_COOP_RELAY = "192.168.1.40"` using the same address. Launch Mods Manager from that PowerShell window so the game inherits the setting. Build and run the mod.
3. On the host, open **Arena → Network Versus**, choose a fighter and rules, then **Host / Join → Host arena**. Share the 16-digit invite. The second player chooses a fighter, opens **Join by code**, and enters the invite. Choose **Enter arena** on both PCs.

### OpenKH 0.1.5

The ZIP contains every file path from Roxas May Cry 1.2.9 and 1.3.0, with a combined Windows DLL and updated tables, title art, and character assets. The campaign keeps RMC combat, difficulty settings, Holo-Missions, late-game and ending content, and postgame.

- Arena is a title-screen entry. Practice opens with a Normal CPU by default. Combo Dummy opens with a passive opponent.
- Network Versus defaults to 360 HP and 120 seconds. Both players need 0.1.5 or later for the 360 HP rule. The host supplies both health bars. The 40, 80, and 120 HP rules remain available. Network play requires a configured relay.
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

**B / Circle** confirms and attacks. **A / Cross** cancels and jumps. Press **X / Square** to Guard. Hold **RT / R2** and press **X / Square** for Reversal. The ongoing goal is for each fighter to feel the same in campaign and Arena, with consistent movement, input timing, and movesets. The current development build has passed 114 Arena checks on Linux. Full campaign and Arena parity, online guest verification, and iPhone verification are still in progress.

Read the [build guide](BUILD.md) for dependencies and two standalone rules tests.

## Related projects

- [Roxas May Cry](https://github.com/dexedrne/roxas-may-cry) is the separate OpenKH PC campaign. Version 1.3.0 has two playable looks, Roxas and unhooded KH3 Xion, with the same Roxas moveset.
- [KH2 native runtime](https://github.com/dexedrne/nmc-recomp) covers the underlying runtime for iPhone, macOS, and Linux.
- [Kingdom Hearts projects on vyvanse.beer](https://vyvanse.beer/kh-mods/)

Kingdom Hearts belongs to its respective owners.
