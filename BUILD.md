# Build the source preview

The preview is a source overlay for a matching KH2 native runtime development workspace. Use a workspace containing the runtime build tools and generated KH2 inputs for the same executable version. Keep the workspace's `fl/tools/`, `fl/lifter-rt/`, `fl/lifted/`, and `fl/gen/`, then apply this preview's `fl/Makefile` and `fl/runtime/`. Keep a copy of your existing workspace before replacing files.

The Linux iOS-paths build uses the matching `libkh2lifted.a`, vkd3d, and Vulkan headers. Set `VKD3D_PREFIX` and `VKHEADERS_PREFIX` for custom installations. The build will need the workspace's generated files in `fl/gen/`, including the static motion and mod tables.

```sh
make -C fl -j4 IOS_PATHS=1 GFX_VKD3D=1 GEN_PREBUILT=1 LIFTLIB=/path/to/libkh2lifted.a
run=$(mktemp -d)
mkdir -p "$run/home/Documents" "$run/tmp"
KH_APP_HOME="$run/home" KH_TMPDIR="$run/tmp" \
    KH_EXE=/path/to/kh2fm.exe KHNMC_DATA=/path/to/extracted/kh2/data \
    ./fl/khnmc-iospaths --selftest
```

Extract the [Arena Pack](https://vyvanse.beer/downloads/friends-may-cry-v0.1.0-arena-pack.zip) into the runtime's Documents folder. The runtime looks there for the `rmc`, `looks`, and `logos` directories. Use your own supported Steam executable, baked English data with the base NMC mod, and locally generated lift. The [KH2 runtime project](https://github.com/dexedrne/nmc-recomp) documents the preparation tools and platform requirements.

Current native builds correct the one-frame Larxene action timers from Arena Pack 0.1.0 at load time. To check her dagger combo, run [the Larxene Combo Dummy replay](verification/larxene-combo-dummy.route) and pass its log to `python3 verification/check_larxene_replay.py REPLAY_LOG`.

The native Arena combat suite checks touch Guard and Reversal, CPU reaction windows and damage. Run it with the same game paths as the general self-test and an Arena Pack in the test home.

```sh
KH_APP_HOME="$run/home" KH_TMPDIR="$run/tmp" \
    KH_EXE=/path/to/kh2fm.exe KHNMC_DATA=/path/to/extracted/kh2/data \
    python3 verification/run_arena_combat.py ./fl/khnmc-iospaths
```

## Windows DLL and fixtures

For the combined patch fixture, extract `dll/rmc.ini` from the matching OpenKH preview ZIP into the checkout root, preserving the `dll/` path. Build the Friends DLL and run the Windows source fixtures against the supported Steam executable.

```sh
make -C pc/native EDITION=friends KH_EXE=/path/to/kh2fm.exe all test
make -C pc/native EDITION=roxas KH_EXE=/path/to/kh2fm.exe all test
```

Both editions run the shared Windows combat fixtures. The menu, title, and look fixtures check the features available in the selected edition.

In an OpenKH release, keep `dll/rmc-native.dll` and the standalone `dll/NeverlandFly.dll`. Remove `dll/KH2Moose.dll` and `dll/KH2Tweaks_Refactor.dll` from both the ZIP and `mod.yml`. Their edits are already in the combined DLL. Loading the legacy modules can change Steam code before the combined DLL validates its patch sites. After OpenKH rebuilds the package, start Steam KH2 on Windows and verify that it opens a responding window without an initialization error.


In Windows Network Versus, Roxas, Xion, Axel, Kairi, and Sora score melee hits from their attack row’s authored power in either seat. This uses the native Arena scale. For Xion’s middle swing, attack 128 scores 4 HP and attack 147 scores 2 HP when they land.
Standard offensive spell contacts from these fighters also use the authored-power scale and can exceed the 12 HP melee cap. Cure still uses the engine’s healing amount, up to the Arena HP cap.
Against Riku or Larxene, damaging special spells and standard spells with no positive authored power use a 4 HP fallback. Their Guard blocks standard spells from stock fighters at range and covers other contacts within 240 units.
Riku and Larxene use their authored Arena damage in Network Versus when ordinary Attack and Defense stats calculate zero. Immunity and explicit zero-damage settings still suppress the hit. In Network Versus, Guard checks that Riku’s or Larxene’s contact belongs to the active swing before ending the stance. Blocking a valid contact stops the rest of that swing and leaves its next combo link closed.
A new attack can reach the next stage once the blocked swing’s recovery ends.
In Windows Network Versus, a close Guard block prevents the attacker from dealing damage for 12 active frames. A fresh Attack can queue during recovery for a stock host on the first Steam XInput pad, a scripted host, or a guest. Guard against a distant standard spell and Reversal use their ordinary timing.

In a Windows Arena round, the host's Roxas (his own look or the HD look) gives attacks 201 and 199 the story's values: reaction 3 and knockback 50 against a grounded opponent, reaction 4 and knockback 10 against an airborne one. The joined guest, other fighters, Drive forms and the campaign keep the shared rows. The actor a contact hits is held only in a register inside 3cf600, so the DLL's existing hooks do not get it. A new hook on 3cf600 could read it. The DLL does not add one, to keep the hook count, and reads the opponent's state instead. Versus and Practice have one opponent. In the Gauntlet finale, the first boss's state decides every contact until that boss falls, including contacts on the second boss. The native build reads the actor that was hit.

Attacks built on those private rows also get attack group 0xff in the existing constructor hook (look.c `party_ctor`), so the opponent's hit lock does not hold them back. `settings-test` and `look-test` check that only the four private rows get 0xff, that other rows keep their group, and that other fighters keep the shared rows under both Roxas looks. Both editions build with the same totals. This has not been played in a Windows game.

With Kairi as the Network Versus guest, press **RT + B / R2 + Circle** while grounded to cast Blizzard. On keyboard, use **Right Ctrl + Enter**. A successful cast spends 12 MP. Use this build on both PCs with the current `pc/net/relay.py` so the guest receives the host’s MP and recharge state.

In a Windows Combo Dummy build from current source, hold **LT** and press **R3** while both fighters are grounded to save their positions and facing. Press **R3** by itself to reset to that mark. Hold **LT** and press **R3** again to clear the mark and return to the chosen start gap on the next reset. Leaving Combo Dummy clears the mark.

For an aerial combo drill, hold **L1** and press **R3** to reset and launch the opponent. The air reset uses your saved positions if you have a mark. Otherwise, it starts the opponent at close range. This shortcut is available when both fighters are from the seven-character Versus roster.

In Windows Combo Dummy, cycle **CPU** in **Options / Start** to **Dummy Guard**. The dummy takes the combo, refills HP on recovery, then blocks the first follow-up and any contacts in its 8-frame Guard window. Riku guards for 12 frames. Choose **Combo Dummy** on the CPU row for a passive opponent.

**Dummy Reversal** sidesteps the first follow-up after recovery and avoids hits for 12 frames. **Dummy Mixed** uses Guard and Reversal once each per pair of attempts. **Recovery Guard** opens its block window as soon as the dummy recovers. Its first block also covers other contacts on the same frame.

Windows Practice offers **Expert** and **Master** on the CPU row for Roxas, Xion, Axel, Kairi, Sora, Larxene, and Riku with the shared profile. Expert alternates Guard and Reversal against approaching attacks. Stock companions can counter after a successful defense. Master closes to a shorter range and can act sooner when an opponent’s strike, missed Guard, or missed Reversal enters recovery. Encounters that use the stock boss AI offer Easy, Normal, and Hard.

Expert and Master use Arena damage for both fighters. Authored stock melee damage caps at 12 HP. Standard offensive spells use authored power without the melee cap. Riku and Larxene use their scripted contact scores. A valid scripted melee hit can score when ordinary Attack and Defense calculate zero. Immunity and zero-damage settings still suppress the hit.

A close Guard in Expert or Master also stops the attacker from dealing damage for 12 active combat frames. A stock player can tap Attack during recoil. The tap waits for the strike or hit reaction to finish. Distant standard spells and Reversal leave the attacker free to act.

In Expert and Master, Riku and Larxene can counter a confirmed Guard or Reversal. They wait for Reversal travel to finish before using the special attack. Master Axel closes to 85 units before spending a confirmed ground counter.

In Windows Practice, Riku and Larxene guard standard spells at range and other contacts within 240 units.

On current Windows source, Hard Practice uses both windup windows for Axel’s opener when his Friends motion bank is loaded. The base bank keeps its own opener cue.

### Sora in Practice and Network Versus

The Windows Preview 39 ZIP includes the Sora asset entries. When building from source against an older ZIP, build the current Friends DLL and add [the Sora overlay](pc/sora-practice/mod.yml) as a local OpenKH mod alongside Friends May Cry. OpenKH builds `obj/AR_SORA.mdlx`, `obj/AR_SORA.mset`, and `obj/AR_SORA.a.us` from the stock `P_EX100` files in your local KH2 extraction.

Native Arena Pack 0.1.0 needs those three files to show Sora in the roster. With the app closed, run the installer against your clean English Steam extraction and the app's Documents directory. You can also use a local copy of Documents, then copy the three installed files to the same `rmc/obj/` path on the iPhone.

```sh
python3 fl/tools/install_sora_arena_assets.py /path/to/clean-kh2-data /path/to/Documents
```

The installer checks the three source files against the tested stock archives before writing. Use the original extraction from before applying NMC or other mods. Existing Sora overrides are preserved.

Open **Arena → Practice** or **Combo Dummy** and choose Sora on the player row. In **Network Versus**, both players need the same preview and all three aliases before hosting or joining. Sora uses his base-form moveset in either seat. Preview 39 also offers Sora and Kairi on the Windows Practice CPU row. Kairi’s opponent requires her companion kit. The native source offers Sora as the Practice CPU and in either seat of **Watch CPU Match**.

To add Kairi to the Windows Versus roster in an OpenKH build, stage her native companion model, motion and voice alongside the Windows player look.

```sh
python pc/tools/stage_kairi_versus.py PREVIEW.zip /path/to/native/rmc /path/to/stage
```

Merge the staged files into the full ZIP, including the updated `mod.yml`, and use the updated DLL. The Versus picker needs both the player look and the companion model, motion and effects archives. Use the same build on both PCs for Kairi matches. The host plays on the player rig, and the guest uses the companion rig.

## Standalone rules checks

These checks run from the source preview with a C compiler. The Drive test covers the historical prototypes. The Shadow Counter test covers Arena timing and wire expiry.

```sh
checks=$(mktemp -d)
for fixture in drive-rules shadow-counter-rules; do
    cc -std=c11 -Wall -Wextra -I fl/runtime "proof/$fixture.c" -o "$checks/$fixture" || exit
    "$checks/$fixture" || exit
done
```

## Roxas’s ground chain

Run the native [Friends Are Everything replay](verification/roxas-campaign-ground.route) and [Combo Dummy replay](verification/roxas-combo-dummy.route) in separate, fresh test profiles. Use `KHNMC_CLOCK=frames`, `KHNMC_CLOCK_PACE=free`, `KHNMC_FRAME_MS=2`, `KHNMC_ROUTE_TRACE=2`, `KHNMC_TEST_CHEAT_LOG=1`, and `KHNMC_ROUTE_END=exit`.

Run `python verification/check_roxas_ground_chain.py CAMPAIGN_LOG DUMMY_LOG`. The opener, link, and first finisher use the same motion, attack ID, and knockback setting on one Hollow Bastion enemy and the training dummy. With the Arena starting loadout, Finishing Plus adds a fourth contact to the close string for 35 HP total. To check the loadout difference, repeat the dummy route with Finishing Plus unequipped in a separate test seed. Pass its log as `--without-finishing-plus CONTROL_LOG`. A test campaign profile with Finishing Plus equipped also landed both finishers on one story enemy. Pass that replay as `--equipped-campaign EQUIPPED_LOG` to check all four contacts.

### Roxas’s aerial in story and Arena

Use the same native replay settings with the [Hollow Bastion story route](verification/roxas-campaign-aerial.route) and [Sandlot Air Reset route](verification/roxas-air-reset.route). The dummy route starts at a 150-unit gap and waits 24 frames after Air Reset before jumping. With the stock Arena loadout, 201, 199 and 201 each lift the dummy higher, Lunar Phase no longer connects, and the finisher (133) lands after the dummy comes down. Four contacts take it from 360 to 330 HP. Before attack group 0xff (below), seven aerial contacts took it from 360 to 316.

For the base string, unequip Air Combo Plus (163), Lunar Phase (272) and Finishing Plus (393) in a separate Arena test seed. Motions 724, 728 and 732 land attacks 201, 199 and 133 on one dummy for 6, 6 and 12 HP. The fresh campaign route lands the same three IDs on each of two enemies. The logged knockback values are 50, 50 and 15 in Hollow Bastion, and 10, 10 and 15 on the dummy. A one-frame wait after Air Reset instead of 24 can put the dummy above the second swing. This base-string run predates attack group 0xff and was not repeated.

The opening Friends Are Everything room loads the `P_EX020` party controller. Its script updates the shared reaction and knockback fields for attacks 201 and 199. It selects knockback 50 when there is no target or the target is grounded, and 10 for an airborne non-player target. It skips the update when the target is the player. In a test copy, changing just the two ground-branch knockback constants to 37 made both attacks report 37 in Hollow Bastion. The finisher still reported 15.

Arena does not load `P_EX020`. When Roxas hits an Arena opponent with 201 or 199, the host gives that contact a private copy of the row with the script's values: reaction 3 and knockback 50 against a grounded opponent, reaction 4 and knockback 10 against an airborne one. Sora, companions, Drive forms and the story keep the shared rows.

Arena opponents in the companion slot carry the engine's party hit lock. The Combo Dummy and Arena Axel have class flags 0x4007 (actor +0x6c8). Bit 2 starts a 30-frame timer when a contact counts. While it runs, a contact from another attack group gets no reaction or knockback (3cf600). The Gauntlet bosses (B_EX110, B_EX400) have 0x20413, with bit 2 clear, so their timer never starts. Group 0xff is never held back.

Roxas's body contact (attack 156, no damage) used to start the lock just before 201 landed. The drill logged `lock=3` on all three contacts, and the dummy did not react. Now the host builds Roxas's 201 and 199 in attack group 0xff. The constructor (3cf830) sets the group once: from the row's byte +0x2c when it is non-zero, otherwise from its seventh argument or a fresh group. For 199 and 201 that byte is 0. The existing hook on it writes 0xff after the original returns, under the same gate as the private rows. No hook was added. Other attacks, fighters, seats and the story keep their groups.

To check it against a standing opponent, run the [grounded dummy replay](verification/roxas-grounded-dummy-aerial.route) with the stock seed. Roxas taps Jump, waits 34 frames and attacks on descent. All three contacts logged `lock=0`, reaction 3 and knockback 50 with `air=1,0` (Roxas airborne, dummy grounded). The dummy now stays in its reaction. 201, 199, 201 and two Lunar Phase contacts count as one 5-hit string, 360 to 330 HP. Before, it refilled after each of the three. The Air Reset replay still logged knockback 10 with `air=1,1`, all three applied.

The clean-contact replays aim [250](verification/roxas-grounded-dummy-aerial-clean-201.route) or [340](verification/roxas-grounded-dummy-aerial-clean-199.route) units from the dummy. Roxas stops inside the 12-unit `@goto` radius, 242 or 330 units away, and jumps at once, so 201 or 199 is the first contact. That contact logged `lock=0`, reaction 3 and knockback 50. Read at every contact, the dummy's position shows that contact slid it 40.7 units in both replays, until it stopped or the next 201 or 199 landed, against 30.8 without the private rows, which apply reaction 4 and knockback 10. The later 201 and 199 contacts now apply too: 3 of 3 and 2 of 2.

Other replays, compared with the build before group 0xff:

- Hollow Bastion story route and Level 1 Gauntlet opener: same game events.
- Master Roxas vs Axel in Sandlot (`master-cpu-match.route` before it moved to Beast's Castle Courtyard): 250–83 on time, was 249–28. Of the 41 logged 201/199 reactions, 21 applied and 20 were ignored by the Arena duel rules (`ignored=1`); before, 3 of 38 applied and 15 were locked. For 30 frames after a 201/199 reaction, Axel's lock now holds Roxas's other attacks: body contacts (156) reacted 248 times and were held 222 times, was 469 and 78. Three 201/199 swings clashed with Axel's attacks, none before.
- In that match Roxas reversed 26 times, but no Axel hit landed in the window, so it failed the two-sided Reversal check in `check_master_match.py`. The build before had one such hit, at frame 3899. The two runs part at frame 1171, the first 199 that now reacts. Starting it 1, 2 or 5 frames later plays the same match, frame for frame from the round start.
- The match route now moves the Arena row one step left, from Sandlot to Beast's Castle Courtyard, and passes the check: 272–19 on time, 30 Roxas reversals, one of which avoided an Axel hit (frame 4633). Of its 35 logged 201/199 reactions, 20 applied and 15 were ignored. Coliseum also had one such Roxas Reversal; Struggle Sandlot, Bailey and Station Plaza had none.
- Master Axel vs Roxas (`master-cpu-swapped.route`, Sandlot): same game events, 0–137 by KO.
- Loopback Versus with a standing guest Roxas: the host logged reaction 3, knockback 50 and `lock=0` on all three contacts. The guest played the mirrored hit motions (11 and 10). Both seats ended at 360–310 HP. Loopback timing varies; another run of this build and the build before both ended at 360–322.

Run `python verification/check_roxas_grounded_aerial.py --ground GROUND_LOG --ground-applied GROUND_LOG --air AIR_LOG --campaign CAMPAIGN_LOG` on the full logs (gzip is fine). A contact counts as applied only when its `arena reaction` line shows `lock=0` and `ignored=0`. `--ground-applied` fails unless every grounded 201 or 199 contact in the log applied with reaction 3 and knockback 50. Pass it once for the grounded drill and once per clean-contact replay. The build before group 0xff fails it (0 of 3, 1 of 3 and 1 of 2). Add `--gauntlet LOG` for the [Level 1 Gauntlet opener](verification/roxas-gauntlet-aerial.route), and `--require-reaction` to require the reaction line on every dummy contact.

The Arena combat fixture (`verification/run_arena_combat.py`) checks group 0xff for 199 and 201 from Roxas's body, either weapon and the HD look. It also checks that 133, Sora (also with the HD look), Xion, companions, Drive forms, form and private rows, the Versus guest and the campaign keep their group. It then builds 133, 199 and 201 through the constructor hook with the lifted constructor, so a hook that skips the group step, or runs it before the original, fails. On Windows, `look-test` runs the Arena Roxas hook fixtures in both editions and checks that the seventh constructor argument reaches the original.

## Xion’s ground opener

Complete first-launch setup in the test profile before running the Xion routes. They start at the title screen. Run the [Arena replay](verification/xion-arena-ground.route) and [campaign replay](verification/xion-campaign-ground.route) with `KHNMC_ROUTE_TRACE=1` and `KHNMC_TEST_CHEAT_LOG=1`. Run `python verification/check_xion_ground_opener.py ARENA_LOG CAMPAIGN_LOG` to check the first contact. Both replays landed motion 604 with attack ID 126 and knockback 125.

Play the [close-range Combo Dummy replay](verification/xion-combo-dummy-close.route) and add `--close-combo CLOSE_LOG` to verify the full string. Xion's opener and two hits from motion 612 lead into motion 620 for a single four-hit, 24-damage combo. The finisher uses an earlier collision window in Xion's shared motion bank. The native dummy also ignores campaign follow actions after a hit. The [Light Dash combo replay](verification/xion-combo-dummy-dash.route) starts its dash 370 units away and also lands all four hits for 24 damage. Add `--dash-combo DASH_LOG` to verify that string. To reproduce the gap, change the wait after LT + B from 26 to 32 frames. Xion starts her finisher at the same point in motion 612 in both runs. With the longer wait, attack 147 lands near the end of Roxas’s roll reaction (motion 180). Roxas returns to idle two frames later, 15 frames before the finisher connects. With the 26-frame wait, that hit lands before the roll begins and all four hits count together. The campaign opener replay uses a live field enemy and checks only the first contact.

For the full comparison, run the [campaign ground-chain replay](verification/xion-campaign-ground-chain.route) with `KHNMC_ROUTE_TRACE=2` and `KHNMC_TEST_CHEAT_LOG=1`. Xion approaches from the right and locks on in Hollow Bastion. Run `python verification/check_xion_ground_opener.py CLOSE_LOG CAMPAIGN_LOG --close-combo CLOSE_LOG --campaign-chain` to verify matching motion, attack and knockback for all four contacts on one target in each mode.

To investigate a dropped finisher, compare motion starts with the hit log. In the Station Plaza Xion versus Roxas control, Xion started motion 620 at a gap of 110.7 units while Roxas was in motion 11. The gap reached 141.3 units at phase 9, and the finisher missed in both native Combo Dummy and Network Versus. Motion 616 started later at 70.5 units and landed in both modes. Count the Combo Dummy recap separately from the full sequence of contacts, since Roxas can recover before a later hit.

Set `KHNMC_TEST_CHEAT_LOG=1` and `KHNMC_ROUTE_TRACE=2` to compare `arena hit` rows in the native host log. Each row records the attacker's seat, motion, attack ID, knockback, HP lost and frame after damage is applied. Xion's player motion 612 has two weapon contacts (128 and 147). Her stock Versus companion motion 202 has one contact (159), matching the single attack trigger at frames 12–22. The guest uses a different motion bank and needs a matching animation and collision window for a second contact.

For an experimental companion bank, run `python verification/check_xion_guest_ground_chain.py HOST_LOG GUEST_LOG`. It checks that a single guest attack request lands motion 201, both distinct hits in 202, and motion 203. The guest's snapshots must show the link before the first middle hit and keep it through the second before showing the finisher. Add `--player-link-values` to require the player's 4 and 2 HP contacts and knockback values 75 and 125. Run the match result checker separately to reconcile both HP gauges and the round result.

For native Network Versus logs, run `python verification/check_versus_result.py HOST_LOG GUEST_LOG` to reconcile the host’s health ledger and both clients’ results. Pass `--fighters HOST_FIGHTER GUEST_FIGHTER` with the displayed names to check both seat assignments. Use quotes around names that contain spaces, such as `"Hooded Riku"`. Pass `--require-reconnect` for a reconnect drill. It checks that both clients paused and resumed during round one, health stayed unchanged during the pause, and the timeout allowed for the paused frames. Add `--round-seconds 30` for a 30-second match.

### Xion’s aerial string and Gauntlet transition

Run the [campaign](verification/xion-campaign-aerial.route), [Air Reset](verification/xion-air-reset.route) and [Level 1 Gauntlet](verification/xion-gauntlet-aerial.route) routes on native desktop, each in a fresh profile. Set `KHNMC_ROUTE_TRACE=2`, `KHNMC_TEST_CHEAT_LOG=1`, `KHNMC_ROUTE_END=exit`, `KHNMC_CLOCK=frames`, `KHNMC_CLOCK_PACE=free` and `KHNMC_FRAME_MS=2`. Keep the route probes and damage lines.

```sh
python verification/check_xion_aerial.py CAMPAIGN_LOG DUMMY_LOG --gauntlet GAUNTLET_LOG
```

In Hollow Bastion, Xion lands attacks 131, 132 and 133 on the same enemy. The stock Sandlot dummy starts at 360 HP. After Air Reset, tap Jump and then Attack while the dummy is rising. The four hits score 6, 6, 6 and 3 HP, ending at 339. To compare the campaign finisher, unequip Air Combo Plus (163) and Lunar Phase (272) in an isolated Arena loadout and repeat the dummy route. Pass that log with `--base-dummy`. The three attack IDs then match the campaign and the dummy ends at 336 HP.

In the Gauntlet opener, Xion’s attack 915 takes Axel’s last 4 HP. Confirm the next fight while the finisher is still playing. Attack 917 can contact Axel during the transition. The checker requires the health totals to stay at 20–0 until Larxene starts at 36 HP against Xion’s 20.

### Kairi’s aerial finishers in campaign and Arena

Use the same native replay settings with Kairi’s [campaign](verification/kairi-campaign-aerial.route), [Air Reset dummy](verification/kairi-air-reset.route) and [Gauntlet opener](verification/kairi-gauntlet-aerial.route) routes. For a second campaign run, change the three-frame wait immediately after `@goto 970 520` to 15 frames. For a second dummy run, unequip Air Combo Plus and Lunar Phase in a separate Arena profile.

```sh
python verification/check_xion_aerial.py --fighter Kairi CAMPAIGN_LOG DUMMY_LOG \
    --base-dummy BASE_DUMMY_LOG --crowd-campaign LATER_APPROACH_LOG --gauntlet GAUNTLET_LOG
```

The early approach in Hollow Bastion lands attacks 131, 132 and 133 on one enemy. The later approach lands 131, 132 and 134 on each of two enemies. The base dummy takes the early string for 24 HP. The stock dummy takes four hits for 21 HP. In the Gauntlet, Kairi’s finisher takes Axel’s last 4 HP. Its remaining contacts leave the score frozen until Larxene enters with 36 HP.

An Arena round binds Kairi’s body on its first frame, even while she walks or runs in. Binding still waits for her attacks, jumps and guards to finish. In the [walk-in replay](verification/kairi-gauntlet-walk-in.route), Kairi walks from the first frame and keeps attacking Axel. For each player hit, the game log prints an `attack row` line naming its table.

```sh
python verification/check_kairi_gauntlet_bind.py REPLAY_LOG
python verification/check_kairi_gauntlet_bind.py --attempt 2 RETRY_LOG
```

The round-opening fixtures are not part of the default test targets. Run the native one with `KHNMC_SELFTEST_ONLY=friends` and `--selftest`. On Windows, run `look-test --friends ROOT`, where ROOT contains `dll/rmc/looks` and `FRIENDS_NMC_BODY` names `obj/P_EX100.mset` from the baked data.

The checker requires every contact in the round to use Kairi’s own rows, and 620/129 to push 3 with reaction 7. An unbound round plays Roxas’s string, so 620/129 pushes 15. For the second command, run the [retry route](verification/gauntlet-retry-to-larxene.route). Its retried fight against Axel also begins while Kairi walks in. Its attacks are 16 frames apart, so her string wins the fight and Larxene follows.

### Guest aerials in Network Versus

Use native Station Plaza, one 30-second round, 360 HP and Critical off. After host setup and guest invite entry, append the host field inputs and the [guest route](verification/xion-guest-air.route). Use [Axel hosting Xion](verification/axel-host-xion-air.route), [Axel hosting Roxas](verification/axel-host-roxas-air.route) or [Xion hosting Axel](verification/xion-host-axel-air.route). The host approaches and stands still. The guest locks on, jumps and taps Attack once. Set `KHNMC_ROUTE_TRACE=2` and `KHNMC_TEST_CHEAT_LOG=1` on both clients.

Run `python verification/check_guest_aerial.py HOST_LOG GUEST_LOG --guest Xion`, or pass `Roxas` or `Axel`. The guest must show motions 204, 205 and 206 in the air. Guest Roxas uses the companion rig with Xion’s aerial bank. For Xion or Roxas, the host scores 6, 5 and 12 HP and both clients finish with Axel at 337 HP. Axel’s 204 and 205 score 6 HP each and leave Xion at 348. Before the Jump handoff covered Roxas, he landed first and his aerial connected 114 frames after the tap. It now connects 15 frames after the tap, the same as Xion. In a Windows controller test, use Cross to jump and tap Circle once during ascent.

### Reconnecting during Xion’s guest aerial

Use the native Station Plaza setup above with Axel hosting, Xion joining, 360 HP, one 30-second round and Critical off. Run the test relay on the machine both clients use for their relay connection. Launch both games with `KHNMC_ROUTE_TRACE=2`. Start a fresh relay for each match. For separate machines, pass `--bind` with the relay’s reachable interface address. Pass the seat whose outgoing packets should drop. The relay interrupts that direction for 1.6 seconds when the host reports Axel at 354 HP and Xion at 360.

```sh
python verification/xion_reconnect_relay.py host
```

Use the [Axel host route](verification/axel-host-reconnect.route) and [Xion guest route](verification/xion-guest-reconnect.route) after invite setup. Xion jumps and taps Attack once. During the outage she holds Attack through the get-ready countdown, releases it for 33 frames, then taps again. Repeat with `guest` as the relay argument.

```sh
python verification/check_xion_reconnect.py HOST_LOG GUEST_LOG
```

The checker matches the guest’s two input sequence numbers to the attacks Axel’s client accepted. It requires Attack to be held and suppressed when the guest resumes. A second aerial hit can land during the connection grace period. Only contacts that landed before the pause count toward the aerial. The fresh ground string must deal 6, 5 and 12 HP, and both seats must agree on the result.

## Kairi’s native battle voice

From the repository root, build the Kairi look’s 24 replacement banks using the loose KH2 files and numbered English WAVs decoded from the KH3 `Battle_Kairi` bank. The builder uses FFmpeg and writes into the output folder you choose.

```sh
python3 fl/tools/build_kairi_voice.py /path/to/kh2-loose /path/to/kairi-wavs /path/to/output/kairi
```

Keep the output paths when copying into `Documents/looks/kairi` on iPhone. Names such as `tt0_sora.win32.scd` are the keys KH2 requests. The replacement files contain Kairi’s recordings.

A native Practice replay with Kairi landed ground and aerial hits against the passive Lexaeus dummy. The game resolved the Twilight Town bank from Kairi’s look folder. In the recorded game mix, KH3 Battle_Kairi clips 44, 45 and 37 matched at 13.65, 14.10 and 15.02 seconds (normalized waveform correlations 0.89, 0.94 and 0.86). The strongest match to any recording in the stock Twilight Town Sora bank was 0.36. A separate stock control capture matched Sora at 0.96. [Hear the 2.6-second combat excerpt](verification/kairi-practice-audio.mp3) · [Replay inputs](verification/kairi-battle-voice.route)

For Kairi as the opponent, extract the [native Arena Kairi voice pack](https://github.com/dexedrne/friends-may-cry/releases/download/v0.1.6-preview.24/native-arena-kairi-voice.zip) into the app’s Documents folder and build the native runtime with companion motion support from this revision. Rebuild the pack with `python3 fl/tools/build_kairi_companion_voice.py /path/to/rmc-stock /path/to/kairi-wavs /path/to/output/rmc`. The stock folder must contain the Xion companion’s body motions, effects archive and remastered files.

In the Roxas-versus-Kairi Master CPU replay, Kairi’s clip 44 matched the game mix at 12.41 seconds (correlation 0.85). The strongest Kairi match in the control was 0.34. Damage, Guard, Reversal and Light Dash records matched the control. [Combat audio](verification/kairi-companion-audio.mp3) · [Replay inputs](verification/kairi-companion-voice.route)

Run `python verification/check_kairi_grip.py /path/to/looks/kairi` to check Kairi’s right-hand rig against the installed combo pack. Across 344 poses in nine attack slots, the 22 hand-joint transforms held their grip relative to their parents, and each blade track had the same number of poses as its body track. The opening idle has empty hands. After attacking, Kairi returns to standing with the Keyblade in her right hand. [Native Practice captures](verification/kairi-arena-poses.webp)

In native Combo Dummy, Square guards and R2 + Square reverses. Kairi uses her body bank’s guard motion 692 and reversal motion 814. The 42-step controller replay registered both inputs and scored a 4-damage attack after each recovery against passive Lexaeus. [Replay inputs](verification/kairi-defense.route) · [Guard, Reversal and follow-up captures](verification/kairi-defense.webp)

Kairi also has Guard and Reversal in ordinary Easy, Normal and Hard Practice. Against Hard Roxas, the controller replay starts each defense during a separate attack windup. Check the game log for `arena guard blocked side=0` and `arena reversal avoided hit side=0`. In the verified fight those contacts occurred on frames 832 and 875, with Kairi taking zero damage. [Hard Practice replay inputs](verification/kairi-spar-defense.route)

The [Kairi Light Dash replay](verification/kairi-dash-approach.route) starts 520 units from the stationary Roxas dummy. Kairi locks on, swings once out of range, then uses LT + B to approach. A single B tap after the dash lands her opening slash (motion 604) for 6 damage, leaving Roxas at 354/360 HP. The native replay landed the same hit with post-input waits of 7, 16, 32 and 60 frames. To run the range control, send neutral input in place of LT + B, tap B once at the same time as the opener, then wait 110 frames. Roxas keeps all 360 HP.

After the opener connects, the replay taps B twice more. The opener’s shorter push keeps the dummy in range for motion 612 (4 damage) and finisher 620 (12 damage). Combo Dummy records one three-hit string for 22 damage, leaving Roxas at 338/360 HP before the refill. Check the replay log with `python verification/check_kairi_ground_chain.py /path/to/replay.log`.

The [campaign ground-chain replay](verification/kairi-campaign-ground-chain.route) selects Cycle from Axel’s SWITCH menu and approaches the Hollow Bastion fight from the right. Run it and the Light Dash replay in separate test profiles with `KHNMC_ROUTE_TRACE=2` and `KHNMC_TEST_CHEAT_LOG=1`. Run `python verification/check_kairi_ground_chain.py DUMMY_LOG --campaign CAMPAIGN_LOG --campaign-chain` to check that motions 604, 612 and 620 use the same attack IDs and knockback on one target in each mode. The original [campaign opener replay](verification/kairi-campaign-ground.route) can continue into aerial attacks. Check it with `--contact-trace --campaign CAMPAIGN_LOG`.

## Riku’s ground combo

Run `python verification/check_riku_grip.py` to check the blade’s attachment point through all three raw ground clips. The Windows and native shared motion banks matched byte for byte in this check. In the native close-range replay, Crosscut, Rising Turn and Twilight Break dealt 4, 5 and 7 damage, and the dummy counted a single 16-damage combo. In the capture, the fighters overlap during the finisher, obscuring the weapon hand. [Replay inputs](verification/riku-ground-contacts.route) · [Contact frames](verification/riku-ground-contacts.png)

For the Windows OpenKH build, include both models from `pc/riku-practice/obj`, the shared motion bank in that folder, and `pc/riku-practice/roster/riku-shared.bin`. Apply the [collision staging step](#verify-the-windows-riku-appearance-pack) to the models for both seats. Run `make -C pc/native check-settings` to exercise the sparring AI with the shipped profile. The test supplies contact events, checks the 4/5/7 ground chain and single 6-damage aerial hit, and checks Hard difficulty’s defensive and dash decisions. In Windows Practice, verify that the actual blade makes contact and that both gauges reflect those hits.

Run `python verification/check_riku_hp.py REPLAY_LOG FRAME_DIRECTORY` with full back-buffer PPM dumps from the native ground-combo replay, sampled every two or three presents. It checks the rendered player and foe bars against all three damage events and the dummy refill. At 1920×1080 the 366-pixel foe bar measured 353, 338 and 317 pixels for 356, 351 and 344 HP. It returned to 366 pixels at 360 HP while the player bar stayed full. The 960×640 capture also passed. [Native capture at one-third speed](verification/riku-foe-hp.webp)

In the recorded native opening Gauntlet fight, the top foe gauge used one 150-pixel track. It switched to full orange at 16/24 HP and full red at 8/24 HP. Each tier showed 75 pixels at its midpoint. At zero HP the live fill disappeared and the game recorded the win. [Slowed Gauntlet capture](verification/gauntlet-hp-tiers.webp)

## Windows Larxene sparring

Windows Larxene sparring uses the same `AG_B_EX400` companion assets and `AR_B_EX400.mset` motion bank as Network Versus. The OpenKH preview with Larxene Versus includes those assets and the Arena profile, `roster/B_EX400.bin`. Run `make -C pc/native check-settings` to verify the three contact IDs (1847, 1848, and 1920), four base damage per contact, and Hard’s Guard counter at close range. In Steam, check that the dagger animations connect at the intended spacing and apply damage at the selected difficulty.

## Gauntlet progression

In the [Roxas aerial opener](verification/roxas-gauntlet-aerial.route), the sixth contact defeats Axel at 20–0. A later contact from the same finisher leaves the result locked until Larxene enters at 36 HP. The native Arena combat fixture also exercises the opposite direction on the knockout frame. Once a boss reaches zero HP, its remaining attacks and copies cannot take HP from the player while the result is pending.

In Windows Preview 42, each Level 1 Gauntlet fight has 90 seconds. The clock starts once the fighters load and pauses while the game menu is open or the field is unavailable. The information bar warns at ten seconds. If either finale boss survives the deadline, the result is **Time up**. **Retry gauntlet** starts a fresh 90-second fight against Axel.

Run the native [full-clear route](verification/gauntlet-duo.route) and [defeat-and-retry route](verification/gauntlet-retry.route) with `KHNMC_CLOCK=frames`, `KHNMC_CLOCK_PACE=free` and `KHNMC_FRAME_MS=2` to reproduce the scripted fight timing. Set `KHNMC_TEST_CHEAT_LOG=1`, `KHNMC_ROUTE_TRACE=1` and `KHNMC_ROUTE_END=exit`. Both routes start from the first-launch setup screens, so use a separate test home with fresh game settings for each replay.

Pass the logs to `python verification/check_gauntlet_progression.py CLEAR_LOG RETRY_LOG`. The checker requires wins against Axel and Larxene, then both knockouts in the Marluxia finale. It uses the logged damage to verify that the second boss goes from 28 HP to zero. It also checks the return to title and a fresh 1–0 win against Axel with full starting HP at level one and zero EXP. A loss to Larxene must restart the run at Axel.

Run the [Solo Riku clear](verification/solo-riku-clear.route) and [checkpoint retry](verification/solo-riku-checkpoint.route) with the same clock settings and separate fresh game homes. Use an Arena Pack with the shared Riku kit installed. Run `python verification/check_gauntlet_progression.py --solo-riku CLEAR_LOG RETRY_LOG` to verify the three knockouts, the return to title, and the checkpoint after losing to Larxene.

## Axel’s ground chain

Run the native [Combo Dummy replay](verification/axel-ground-chain.route) with fresh game settings and `KHNMC_TEST_CHEAT_LOG=1`. Check the resulting log with `python verification/check_axel_ground_chain.py REPLAY_LOG`. The first string must record four consecutive contacts before the dummy recovers. The player uses Axel's short opener with reduced push, then the regular moving follow-up and finisher clips.

The close drill scores 5, 5, 12, and 12 HP on the dummy. Full logs record each change to its 360 HP gauge. With route tracing enabled, the checker also matches each scored motion to its attack row, target, and frame.

The [Light Dash approach replay](verification/axel-light-dash-ground-chain.route) starts Axel farther away. Verify it with `python verification/check_axel_ground_chain.py DASH_LOG --after-light-dash`. For the control, remove the `+1 +8 LT+B` chord and the following 26-frame wait. In the Sandlot test, starting 228 units apart and tapping Attack landed the opener, link, and first finisher for 22 HP. The second finisher played and missed. From the same spot, Light Dash closed to 110 units before the first contact and all four swings landed for 34 HP.

Run the [Friends Are Everything ground-chain replay](verification/axel-campaign-ground-chain.route) in an initialized test profile. It starts a new campaign, selects Axel through SWITCH, and locks on in Hollow Bastion. Set `KHNMC_ROUTE_TRACE=2` and `KHNMC_TEST_CHEAT_LOG=1` for both this replay and Combo Dummy. Run `python verification/check_axel_ground_chain.py DUMMY_LOG --compare-campaign CAMPAIGN_LOG` to verify the same motion, attack ID and knockback for the opener, link and first finisher on one enemy.

With Keyblade equipped, the shared three swings took 4, 4, and 8 HP from one Hollow Bastion enemy and 5, 5, and 12 HP from the Sandlot dummy. To measure pushback, two fixed-clock runs sampled each target’s horizontal position at contact and eight game frames later. The opener displaced both targets by less than 0.1 game units. After the first finisher the story enemy moved 53 units and the dummy moved 193. When Axel stopped attacking after the link, the same targets moved 8 and 15 units during those frames. These distances apply to the tested targets, rooms, and starting positions.

The Arena starting loadout has Finishing Plus equipped. The fresh campaign starts with it unequipped. With Finishing Plus equipped in an isolated campaign profile, Axel also landed the second finisher on the same target. Use `--campaign-finishing-plus` with `--compare-campaign` to require all four contacts for that loadout. Unequipping the ability in the Arena test loadout removed the second finisher there too. The original [campaign replay](verification/axel-campaign-ground.route) still works with `--campaign REPLAY_LOG` to check for damage from each of the three shared attacks anywhere in the log.

Run either Axel route with `KHNMC_AXEL_WEAPON=chakrams` and an installed Axel look weapon pack. Pass `--weapon chakrams` to the checker to require the chakram model load and a completed route. The Keyblade control uses `KHNMC_AXEL_WEAPON=keyblade` and `--weapon keyblade`.

#### Axel’s aerial string

Run the native desktop build with fresh, separate test profiles and set `KHNMC_ROUTE_TRACE=2` and `KHNMC_TEST_CHEAT_LOG=1`. The [campaign route](verification/axel-campaign-aerial.route) selects Axel through SWITCH, locks onto a Hollow Bastion enemy, jumps and taps Attack. The [Combo Dummy route](verification/axel-air-reset.route) launches Roxas with LB + R3, then jumps and attacks. Keep the route probe lines in both logs.

```sh
python verification/check_axel_aerial.py campaign CAMPAIGN_LOG --assault-slam
python verification/check_axel_aerial.py dummy DUMMY_LOG --air-combo-plus --lunar-phase
```

The fresh campaign and the Arena seed have different abilities equipped. The controls varied only Air Combo Plus (163) and Lunar Phase (272) within each mode. Repeating each route with those equipment settings yielded the same first aerial motion sequence in both modes.

| Air Combo Plus | Lunar Phase | Aerial motions in order |
| --- | --- | --- |
| Off | Off | 724, 728, 732 |
| On | Off | 724, 728, 724, 732 |
| Off | On | 724, 728, 776 |
| On | On | 724, 728, 724, 776 |

In the fresh campaign, wait 33 frames after the lock-on input and 10 after Jump before tapping Attack. The opener (433), link (431) and Assault slam (435) hit one Hollow Bastion enemy for 7 HP each with either Keyblade or Chakrams. The enemy went from 47 to 40, 33 and 26 HP. The slam check requires attack 435 during motion 732 on the opponent that took both earlier hits. A separate attack 728 can damage another enemy during that motion.

In the stock Air Reset drill, the air link played and missed. Two Assault contacts and two Lunar Phase contacts each took 6 HP before the dummy recovered. With Lunar Phase off, a short jump can bring Axel back to the ground before the slam's disc becomes active at motion frame 43.

To land the slam on the stock dummy, run the [Assault slam drill](verification/axel-air-reset-slam.route). At the starting positions, lock on and save the 150-unit gap with LT + R3. Use LB + R3 for Air Reset, hold Jump for 26 frames and then tap Attack. Finishing Plus allows the slam after Lunar Phase. The earlier swings missed in this drill, and attack 435 took the grounded dummy from 360 to 354 HP. With Finishing Plus unequipped, the same inputs stopped the aerial string after Lunar Phase. Check the log with `python verification/check_axel_aerial.py dummy DUMMY_LOG --assault-slam`.


## Axel’s Guard against Hard Roxas

The [paired Guard replay](verification/axel-hard-guard.route) starts Axel at 360 HP and waits for two Roxas attack windups. For the control run, replace both `+1 +3 X` lines with `+1 +3 -` to keep the timing and send neutral input. Both native runs saw the windups on frames 827 and 872. With neutral input, Axel took two 10-damage hits and ended at 340 HP. With Square, Guard started on frames 828 and 873 and Axel kept all 360 HP. The guarded run produced no damage callbacks, so the replay establishes the health outcome without identifying where the engine rejected contact.

To check Axel’s HUD, use the same Hard Practice setup and leave Axel idle after the field loads. At 800 × 600, the neutral portrait at 360/360 HP and the hurt portrait at 323/360 HP matched the original Axel sheet pixel for pixel. After a combo left him at 64/360 HP, present 1140 showed hurt and present 1170 showed critical. His HP stayed at 64 between those captures. [Four frames from the native Practice replay](verification/axel-practice-expressions.png)

## Master CPU matchup replay

For native Network Versus, run `python verification/check_versus_result.py HOST_LOG GUEST_LOG` after a single round. The default settings are 360 HP and 120 seconds. The checker compares both seats’ winner, score and final HP against the host’s damage, Potion and Cure records and flags an early timeout. The separate socket fixture in `verification/run_arena_combat.py` exercises 256 and 255 HP on each side, an incomplete result reporting a knockout, and the subsequent valid result.

Add `--require-defense guest-guard` to require a blocked contact in that round. Use `host-guard`, `host-reversal`, or `guest-reversal` for the corresponding seat and action. You can repeat the flag for rounds that exercise more than one defense. A stance or sidestep without an incoming hit does not satisfy this check.

For Critical + Once More, pass `--critical` and the selected menu HP with `--hp-preset`. For example, `--critical --hp-preset 40 --round-seconds 30` gives each fighter a maximum of 20 HP. Lethal damage from above 1 HP leaves the fighter at 1 HP, including after healing. A lethal hit from 1 HP can either be protected or end the round according to the combat log.

Add `--require-critical-heal host` or `--require-critical-heal guest` to check that the named seat survived a lethal hit at 1 HP, healed from 1 HP, and survived another lethal hit from above 1 HP in the same round. The checker reconciles the final HP and outcome across both seats.

Add `--rematches 2` when the same pair of logs covers three single-round matches in one session. Keep the host's rematch confirmation lines in the log. The checker validates both confirmations between matches, starting HP, the health ledger, and the result and score for each match. Any required exchange, defense, or reconnect applies to each match.

The [Kairi host route](verification/kairi-sora-versus-host.route) and [Sora guest route](verification/kairi-sora-versus-guest.route) start after joining a native Station Plaza match at 360 HP with a 30-second clock. Sora’s aerial string uses motions 724, 728, 724 and 776. Check the host’s combat log for the opener, link and repeated opener (attacks 201, 199 and 201), the effect finisher’s contacts, and the Guard block on Kairi’s follow-up. Run the result checker with `--round-seconds 30 --require-exchange` to verify both seats’ final HP and score.

For the opposite seats, use the [Sora host route](verification/sora-kairi-versus-host.route) and [Kairi guest route](verification/sora-kairi-versus-guest.route) with the same Station Plaza rules. Sora uses an aerial string and Guard. Kairi attacks, then sends a left and a right stick pulse late in the round. With `KHNMC_ROUTE_TRACE=2`, pass `--round-seconds 30 --require-exchange --require-guest-stick` to the result checker to verify damage in both directions and guest movement on the host.

To compare Sora’s opening aerial string across seats, use Station Plaza at 360 HP for 30 seconds with `KHNMC_ROUTE_TRACE=2` and `KHNMC_TEST_CHEAT_LOG=1`. After the field opens, the host waits 100 frames, walks within 120 units of the guest, and waits 70 frames. Target `MP_KAIRI_RTN` when Sora hosts and `AR_SORA` when Kairi hosts. Sora starts lock-on after that wait as host or after 430 frames in the field as guest. Hold RB for three frames and wait nine. Append the same [aerial inputs](verification/sora-versus-matched-aerial.route) for Sora in each seat. Kairi waits 700 frames after her setup before attacking. After the aerial inputs and Kairi’s wait, each fighter taps B over 205 frames, every nine frames with a three-frame hold. Allow the round to finish on both clients.

```sh
python3 verification/check_sora_aerial_seats.py \
    --sora-host SORA_HOST_LOG KAIRI_GUEST_LOG \
    --sora-guest KAIRI_HOST_LOG SORA_GUEST_LOG
```

The checker verifies both matches, the starting gap, the four mirrored motions, and the ordered contacts on the host. It exits 1 when contacts differ at comparable opening spacing and 2 when the logs cannot support the comparison. Both seats mirrored 724, 728, 724, and 776. At 117.6 units, Sora landed 44 HP as host and 35 HP as guest. The guest missed attack 199 on motion 728 and one application of attack 1583 late in motion 776. Repeat with a 100-unit approach radius to test closer spacing. At measured gaps of 96.7 and 97.2 units respectively, the host landed only the 6-HP opener and the guest landed 41 HP. In that pair the host started the finisher with the fighters separating, while the guest pair stayed near its opening gap. The two Kairi rigs and their hit reactions also differed.

To replay the two-way exchange, use Station Plaza with Xion hosting, Axel joining and one 120-second round at 360 HP. Append the [host field inputs](verification/xion-axel-versus-host.route) and [guest field inputs](verification/xion-axel-versus-guest.route) to the respective title and invite-entry routes. Pass `--require-exchange` to the Versus checker to require positive damage on both sides. In a local UDP replay Xion landed five hits and Axel landed eight. Both finished at 327 HP and both clients reported a draw after 7,200 frames.

For the native guest movement check, use Station Plaza with 360 HP and one 30-second round. Append the field routes to the title and invite-entry inputs. Use [Xion host](verification/xion-axel-stick-host.route) and [Axel guest](verification/xion-axel-stick-guest.route), or [Axel host](verification/axel-xion-stick-host.route) and [Xion guest](verification/axel-xion-stick-guest.route). The guest moves in both directions before the host approaches. Xion’s host route closes the distance again after Axel’s aerial string. Run with `KHNMC_ROUTE_TRACE=2`, then check the logs with `--round-seconds 30 --require-exchange --require-guest-stick --fighters Xion Axel` or `--fighters Axel Xion` as appropriate.

In a separate rendered exchange, Xion had 336 HP and Axel had 330. Each green tier spans 120 HP across 150 pixels. On Xion’s screen the lower player bar measured 120 pixels and the upper opponent bar measured 112. Axel’s screen showed those widths in reverse. [Xion’s HUD](verification/xion-versus-axel-host.webp) · [Axel’s HUD](verification/xion-versus-axel-guest.webp)

Run `verification/master-cpu-match.route` and `verification/master-cpu-swapped.route` with a fresh test save for each. Both use the Arena menu, 360 HP per fighter and a 120-second clock. The first plays in Beast's Castle Courtyard and the second in Sandlot. Validate the native logs with `python verification/check_master_match.py FIRST.log` and `python verification/check_master_match.py --swapped SECOND.log`.

| First slot | Second slot | Arena | Final HP, first / second | Finish | Counter openings with damage / attempted, first | Counter openings with damage / attempted, second |
| --- | --- | --- | --- | --- | --- | --- |
| Roxas | Axel | Beast's Castle Courtyard | 272 / 19 | Time, 7200 frames | 5 / 26 | 6 / 61 |
| Axel | Roxas | Sandlot | 0 / 137 | KO, 4760 frames | 0 / 5 | 10 / 21 |

These two native replays used the same game build, the one with Roxas's 201 and 199 in group 0xff. Every damage entry reconciled with the running HP totals. The fighters use different actor implementations in the two slots, and the two routes use different arenas, so each row measures one configuration.

The counter columns pair each CPU attempt with damage credited to the same Guard or Reversal opening. An attack already in flight can deal damage during a later opening. In an earlier replay experiment, on an older build, keeping the second fighter committed to its counter swing took Axel from 1 damaging opening in 55 attempts to 0 in 29, and he was knocked out after 5298 frames. The reversed matchup produced the same result as before. The published AI retains its defensive cancels.

Master Axel closes to 85 model units for a grounded counter. His ordinary attack range, aerial counter, player controls and weapon collision are unchanged. When that change was made, the same replays (both then in Sandlot) had second-slot Axel land 29 hits and lose 172–120 on time. First-slot Axel dealt damage in three of nine counter openings and lost by KO with Roxas at 140 HP. Second-slot Axel dealt damage during none of his 35 attempted counter openings, so the closer score came from his overall exchanges.

For the native spectator Axel mirror, run `verification/master-cpu-axel-mirror.route` with a fresh save and pass the log to `python verification/check_master_match.py --axel-mirror LOG`. This checks the HP ledger, score, route completion, hits from both seats, and use of Light Dash, Guard and Reversal. In the December 1 headless replay of the phone runtime, first-slot Axel landed 63 hits and second-slot Axel landed 19. The first slot won with 250 of 360 HP after 6,568 frames. The CPU recovery code logged zero spawn repositions. This measures one Master matchup.

## Native Arena Axel

Extract the [Axel companion assets](https://github.com/dexedrne/friends-may-cry/releases/download/v0.1.6-preview.24/native-arena-axel-chakram.zip) into the native runtime’s Documents folder alongside the Arena Pack. With the updated runtime, choosing Axel as the opponent or joining fighter loads his campaign-derived ground and aerial combos and his right chakram. Guard uses companion motion 215. The runtime restores the companion weapon entry when leaving Arena. Older asset installations use the shared companion animations until these files are present.

The host can use the saved Chakrams appearance with Axel. Create the invite with `KHNMC_AXEL_WEAPON=chakrams` and the Axel look’s optional weapon set installed on both clients. The guest can keep the Keyblade preference in their own settings. Both logs should report the same Axel weapon stem loaded, and the result checker should reconcile the match HP and score.

In the headless Master Roxas vs Axel match, both fighters began at 360 HP and fought the full 7,200 frames. The damage ledger ended at Roxas 252, Axel 205. Both used Light Dash and blocked attacks. Axel avoided hits with Reversal. Roxas used Reversal, but the log recorded no hit during his invulnerability window, so this run did not meet the two-sided Reversal check in `verification/check_master_match.py`.

[Axel raising his chakram in Guard, captured during the native match](verification/axel-native-chakram-guard.webp)

## Inspect a Birth by Sleep weapon-hand animation

Use the character's matching PMO model and PAM animation. List the clips, then inspect the joint names for the selected clip. Replace `RightHand` below with the exact joint name from the model.

```sh
python pc/tools/select_bbs_motion.py character.pam
python pc/tools/select_bbs_motion.py character.pam --clip 0 --tracks --model character.pmo
python pc/tools/select_bbs_motion.py character.pam --clip 0 --samples --model character.pmo --joint-chain RightHand > hand.tsv
```

The TSV contains local animation channels in root-to-hand order, sampled on each source frame. Joints without authored channels contribute no rows. Retargeting the pose to a KH2 skeleton and binding the weapon are separate steps.

## Verify the Windows Riku appearance pack

Run `python verification/check_riku_grip.py --package path/to/preview.zip` to compare all four player and four CPU skeletons, check the packaged moveset and contact data, and measure grip drift across the opening combo.

When preparing a Windows preview, stage the eight Riku Arena models with the same collision limits as the native runtime. Run this from the repository root, then put the staged `obj/` files into the full OpenKH ZIP.

```sh
(
    set -e
    work=$(mktemp -d "${TMPDIR:-.}/riku-collision.XXXXXX")
    trap 'rm -f "$work/normalize" "$work/input.mdlx"; rmdir "$work"' EXIT
    cc -std=c11 -O2 pc/tools/normalize_riku_collision.c -o "$work/normalize"
    mkdir -p staging/obj
    for side in AR AG; do
        for look in N_EX940_BTL SOLO_RIKU SOLO_RIKU_KH2 SOLO_RIKU_DARK; do
            model="obj/${side}_${look}.mdlx"
            unzip -p PREVIEW.zip "$model" > "$work/input.mdlx"
            "$work/normalize" "$work/input.mdlx" "staging/$model"
        done
    done
)
```

Four native Practice replays loaded KH3, KH2, Hooded, and Dark Riku respectively. Each landed three hits for 4, 5, and 7 damage against the 360-HP dummy, ending at 344 HP. The replay uses `verification/riku-ground-contacts.route` for KH3 with Sora installed. If Sora is absent, remove one Left press before opening Riku’s appearance picker. For KH2, Hooded, or Dark, press Right once, twice, or three times inside the appearance picker before confirming. The Windows menu uses the player and CPU appearance rows described in the README.
