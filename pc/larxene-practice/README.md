# Larxene Practice

Larxene is the next fighter to develop after the core six. Her playable Windows Practice and iPhone Arena profiles use the same motion bank, `AR_B_EX400.mset`. Five raw animation slots shipped with one-frame action durations. The corrected profile reads their lengths from the animation headers. Her 14 contact records are unchanged.

| Action | Motion slot | Duration in frames |
| --- | ---: | ---: |
| Ground opener | 1024 | 60 |
| Ground follow-up | 1025 | 60 |
| Ground finisher | 1026 | 10 |
| Launcher | 1027 | 50 |
| Limit | 1029 | 10 |

Windows Preview 22 includes both files in the [full playtest ZIP](https://vyvanse.beer/downloads/friends-may-cry-playtest.zip). For an existing Preview 21 installation, extract the two hotfix files into the installed Friends May Cry mod folder, keeping their `dll/` and `roster/` paths, then rebuild in OpenKH. The DLL lets a queued follow-up track the opponent after a confirmed dagger hit. [Download the Windows hotfix](https://github.com/dexedrne/friends-may-cry/releases/download/v0.1.6-preview.21/larxene-practice-hotfix.zip).

## Dagger contacts

All 14 contact records match the attack IDs, hit windows, bones and shapes in the released Windows motion bank and model. The opener activates two spheres on bone 171 from frames 20–42. The second swing starts on bone 96 at frames 8–28, then enables bones 96, 110 and 171 at frames 34–44. The launcher uses bone 171 first and bone 110 second. One swing awards damage once even when several spheres touch the target.

The diagram uses the raw animation poses in clip coordinates, including their travel. Actual reach also depends on KH2's actor movement and the opponent's hurtboxes. [View the three ground attacks](../../verification/larxene-ground-contacts.png).

## Playable Practice replay

On iPhone, open Arena → Practice, select the player row and choose Larxene. From Close spacing, tap Attack three times to queue both follow-ups. When a hit connects, the next queued swing turns and steps toward an opponent sliding out of reach. A missed opener gets ordinary recovery.

The native replay recorded KH2 attack IDs 1847, 1848 and 1920 on frames 666, 704 and 705. The dummy’s HP fell from 360 to 356, 352 and 348 before recovery. Repeating the attack inputs from Dash Range (520 units) produced no damage. [Close-spacing replay inputs](../../verification/larxene-combo-dummy.route).

Square on the third frame of the ten-frame finisher leaves the attack intact. Pressing Square again on the first recovery frame starts Guard and its animation immediately. To check this timing and the three-hit HP sequence, run `python verification/check_larxene_replay.py REPLAY_LOG` on the native replay log.

Once Larxene returns to idle or enters Guard, the next Attack starts with the opening dagger slash. The restart replay taps Attack once, lets it recover, attacks again, guards, then attacks a third time. Each isolated slash uses slot 1024. [Combo restart replay](../../verification/larxene-combo-restart.route).

In Hard Practice against Roxas, press Square as he starts a swing to block it. Use R2 + Square on his next windup to reverse. In the native controller replay, Guard blocked on frame 832 and Reversal avoided contact on frame 874. Larxene kept all 360 HP. [Replay the two defenses](../../verification/larxene-spar-defense.route).

A successful Guard also leaves Larxene free to attack on the next frame in Windows Practice. Press B to start the opener and tap B twice more to queue her dagger follow-ups. In the native Hard Roxas replay, all three attacks landed after a block. Larxene finished at 360 HP and Roxas at 348 HP. [Guard into dagger combo replay](../../verification/larxene-guard-counter.route)

## Next playtest

On the phone, check whether each dagger visually meets the target when its hit window opens and whether Guard feels responsive after the finisher. Verify idle stance, hand alignment and lightning recovery on hardware before promoting her into the campaign roster.

## Birth by Sleep prototype idea

Try Aqua after Larxene. Start with one Keyblade swing and one spell, such as Cartwheel into a short-range Blizzard. Keep Attack, Guard and Reversal on the campaign inputs. First verify the donor animation against Aqua’s skeleton, attach the Keyblade to her hand, and measure the spell’s first active frame, range and recovery against a stationary dummy. A working import and a playable Aqua are still open work.

To inspect an extracted Birth by Sleep animation set, run `python pc/tools/select_bbs_motion.py path/to/Aqua.pam`. It lists the clip index, recorded name, frame count, frame rate and animated bone count. Use `--clip INDEX --out swing.pam` on that same command to copy one animation for rig verification. Paths here are examples. Pair the result with the corresponding character PMO before retargeting. The selection tool preserves the source clip’s channel data. Keyblade attachment, contacts, spell effects and recovery still need testing in KH2.

Use `--clip INDEX --tracks --model path/to/Aqua.pmo` to label each animated channel with the joint at the same index in the donor skeleton. The clip and model must have the same bone count. Joint names follow the stored bone indices, including when they differ from file order. Confirm the hand, wrist and weapon motion visually because different rigs can have the same joint count.

The [Blizzard-to-Keyblade practice replay](../../verification/blizzard-keyblade-practice.route) gives the prototype a KH2 baseline. With Roxas locked on at close range, Blizzard spent MP and struck the 360-HP dummy twice. The first contact dealt 3 damage on frame 623 and the second dealt 6 on frame 627. After the dummy refilled, pressing Attack landed a 6-damage Keyblade swing on frame 695. These are separate attacks with recovery between them. The replay uses the current Roxas rig and KH2 spell.

Use `--clip INDEX --keys` to export the donor motion as tab-separated joint indices, channels, source frames and decoded values. Add `--model path/to/Aqua.pmo` to include joint names. This preserves the timing of sparse keys, including wrist rotations recorded in radians. Each constant channel has one row at frame zero. [OpenKH PAM format](https://openkh.dev/bbs/file/type/pam.html).

Use `--clip INDEX --samples` to inspect an animated channel on every source frame. The export interpolates between recorded keys and holds the nearest value outside their range. Add `--model path/to/Aqua.pmo` to see joint names. The values are local translation, rotation and scale channels. Finding the Keyblade tip in world space also requires the donor skeleton and weapon attachment.
