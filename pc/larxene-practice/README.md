# Larxene Practice

Larxene is the next fighter to develop after the core six. Her playable Windows Practice and iPhone Arena profiles use the same motion bank, `AR_B_EX400.mset`. Five raw animation slots shipped with one-frame action durations. The corrected profile reads their lengths from the animation headers. Her 14 contact records are unchanged.

| Action | Motion slot | Duration in frames |
| --- | ---: | ---: |
| Ground opener | 1024 | 60 |
| Ground follow-up | 1025 | 60 |
| Ground finisher | 1026 | 10 |
| Launcher | 1027 | 50 |
| Limit | 1029 | 10 |

For Windows Preview 21, replace `roster/B_EX400.bin` in the installed mod with the file in this directory, then rebuild in OpenKH.

## Dagger contacts

All 14 contact records match the attack IDs, hit windows, bones and shapes in the released Windows motion bank and model. The opener activates two spheres on bone 171 from frames 20–42. The second swing starts on bone 96 at frames 8–28, then enables bones 96, 110 and 171 at frames 34–44. The launcher uses bone 171 first and bone 110 second. One swing awards damage once even when several spheres touch the target.

The diagram uses the raw animation poses in clip coordinates, including their travel. Actual reach also depends on KH2's actor movement and the opponent's hurtboxes. [View the three ground attacks](../../verification/larxene-ground-contacts.png).

## Playable Practice replay

On iPhone, open Arena → Practice, select the player row and choose Larxene. In the native headless replay, a single Attack started her opener at frame 647. KH2 reported attack ID 1847 and the dummy fell from 360 to 356 HP. A second tap during the opener started the next swing at frame 707. That swing missed in this run. The dummy recorded one hit and recovered to 360. R2 + Square then started Reversal at frame 781, and L2 + Circle started Light Dash at frame 809. [Replay inputs](../../verification/larxene-combo-dummy.route).

## Next playtest

Play Larxene against the Combo Dummy at both starting distances. Check whether each dagger reaches the target when its hit window opens, whether a follow-up can be queued, and when Guard becomes available after the finisher. Verify idle stance, hand alignment and lightning recovery on hardware before promoting her into the campaign roster.

## Birth by Sleep prototype idea

Try Aqua after Larxene. Start with one Keyblade swing and one spell, such as Cartwheel into a short-range Blizzard. Keep Attack, Guard and Reversal on the campaign inputs. First verify the donor animation against Aqua’s skeleton, attach the Keyblade to her hand, and measure the spell’s first active frame, range and recovery against a stationary dummy. A working import and a playable Aqua are still open work.
