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

## Next playtest

Play Larxene against the Combo Dummy at both starting distances. Check whether each dagger reaches the target when its hit window opens, whether a follow-up can be queued, and when Guard becomes available after the finisher. Verify idle stance, hand alignment and lightning recovery on hardware before promoting her into the campaign roster.

## Birth by Sleep prototype idea

Try Aqua after Larxene. Start with one Keyblade swing and one spell, such as Cartwheel into a short-range Blizzard. Keep Attack, Guard and Reversal on the campaign inputs. First verify the donor animation against Aqua’s skeleton, attach the Keyblade to her hand, and measure the spell’s first active frame, range and recovery against a stationary dummy. A working import and a playable Aqua are still open work.
