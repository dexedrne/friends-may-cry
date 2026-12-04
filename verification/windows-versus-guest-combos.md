# Windows Versus guest combos

## Ground-chain update

The companion builder pairs Axel’s short ground opener with the moving companion link and finisher. The opener uses one close-range contact, and all three ground moves use the chakram’s collision group. Axel’s voice cues play on the opener and finisher. The finish keeps up to two units of the clip’s existing horizontal movement per update during windup.

On desktop, the guest’s three contacts dealt 6, 5 and 12 damage in one ground action. The guest displayed the same three motions before the host registered the hits. Run `python verification/check_axel_guest_ground_chain.py HOST_LOG GUEST_LOG` on paired native Versus logs to verify the order and timing.

The host routes a guest's Attack to `atk_combo_g` on the ground and `atk_combo_a` in the air. A second tap during recovery queues one request. Once the current combo action releases the actor and the 45-frame cooldown ends, the host selects ground or air from the actor's state at that moment.

A host dispatch test maintained the native action pointer across 60 frames after a second tap. The first ground attack continued. Clearing the action pointer while the guest was airborne dispatched one aerial follow-up. A neutral sample produced no further attack. A separate Guard sample canceled the pending request.

The Windows host fixture in `make -C pc/native check-settings` calls the companion attack dispatcher directly. It verifies one follow-up after recovery, cancellation by Guard and Reversal, and one buffered attack as Light Dash ends. An Attack that initiates Light Dash from range needs a fresh tap after the approach. The fixture supplies the actor position and action state in place of the game engine.

## Preview 10 fighter movesets

Preview 10 contains the same 28,658-byte action script in the Roxas, Xion and Axel guest models. The SHA-256 of each model's BAR type 3 member is `d1e1cd8c0a222676f53a6d5093c776d6e4632d44dec93755b22d36ce08c73b58`. In that build all three guests select the same `N_PO010_RTN.mset` motion archive.

| Combo phase | Guest motion slot | Campaign Axel player slot |
| --- | ---: | ---: |
| Ground opener | 201 | 604 |
| Ground link | 202 | 608 |
| Ground finisher | 203 | 616 |
| Air opener | 204 | 724 |
| Air link | 205 | 728 |
| Air finisher | 206 | 732 |

Campaign Axel uses a 229-joint player rig with a character-specific motion overlay. The Versus guest uses a 62-joint rig. Matching Axel's campaign attacks on the guest requires retargeting the body and weapon motions and checking contact against the guest's collision groups. Preview 11 implements the six primary Axel combo slots below.

[Guest rig measurements and pose comparison](windows-versus-guest-scale.md)

## Axel in Preview 11

The host and guest select Axel's own motion bank when the Versus guest picks him. His body uses the 62-joint companion rig. The companion script spawns weapon object 0x872, attaches it to wrist joint 35 and synchronizes its motion. The loader gives this object Axel's chakram model and motion bank for the match and restores its object entry when leaving.

The weapon tracks account for the transform from wrist 35 to the grip at joint 51. A frame-by-frame comparison of the packaged models and motion banks measured a maximum disc trajectory difference relative to the grip below 0.00005 units per coordinate. Each guest contact window retained its campaign timing, attack ID and collision group. The fallback air link described during development turned out to have both body and weapon overlay tracks at campaign slot 728 in the release ZIP.

| Move | Guest slot | Campaign slot | Frames |
| --- | --- | --- | ---: |
| Ground opener | 201 | 604 | 32 |
| Ground link | 202 | 608 | 32 |
| Ground finisher | 203 | 616 | 48 |
| Air opener | 204 | 724 | 30 |
| Air link | 205 | 728 | 40 |
| Air finisher | 206 | 732 | 75 |

![Campaign and Versus guest at the first contact window of each attack](axel-versus-six-combos.png)

The damage fixture checked that a guest-owned weapon contact for 17 damage took host HP from 360 to 343. Changing weapon ownership prevented a second deduction. The session cleanup test restored the weapon's original team and object names. A headless two-peer native replay in Station Plaza loaded the replacement guest body and weapon motion banks under the companion filenames. Both Axels landed damage, and the guest displayed attack motion before damage landed. This replay used the native client. Visual timing, collision against a moving opponent and match balance still need a two-PC gameplay pass.

Run `python pc/tools/build_axel_guest.py PREVIEW_10.zip STAGING_DIRECTORY` with NumPy installed to reproduce the dedicated assets.

## Axel’s glove in Preview 19

The glove surface moves differently on the two rigs because the same glove vertex has different skin weights. Preview 19 uses the posed vertex on each glove to place the disc relative to Axel’s hand. The comparison sampled every frame of the six attacks and Guard. Across 288 frames, the guest matched the campaign disc position relative to the glove marker within 0.001 KH2 model units. The seven corrections change weapon motion only. Body motion and attack event records matched Preview 18 byte for byte.

[Compare campaign and guest Guard at frames 0, 3, 5 and 7](axel-guest-guard.png).

![Axel’s campaign and Versus grip in all six attacks, rendered from Preview 19](axel-grip-combos.png)

## Companion attack timing

### Xion’s ground chain in Preview 35

The Preview 35 ZIP has one weapon contact in each companion ground slot. The player’s middle swing has two. The Windows DLL retimes the player’s finisher when it opens `friends.bin`. Preview 34 and 35 package identical copies of these motion banks, including the companion's.

| Role | Motion slot | Attack ID | Active motion frames |
| --- | ---: | ---: | --- |
| Campaign, Practice or Versus host | 604 | 126 | 15–23 |
| Campaign, Practice or Versus host | 612 | 128, 147 | 20–32, 38–47 |
| Campaign, Practice or Versus host | 620 | 129 | 10–20 after loading (29–39 in the ZIP) |
| Versus guest | 201 | 158 | 14–20 |
| Versus guest | 202 | 159 | 12–22 |
| Versus guest | 203 | 194 | 14–28 |

Test one tap at close range on the guest to exercise `atk_combo_g`. At 240 units or farther, a tap can start Light Dash. Press again after the approach to start the chain. The scripted desktop matchup landed all four player contacts and all three companion contacts across the seat swap. Windows calculates damage from the game's hit result, so measure Windows HP separately.

### Companion aerial attacks

In the Windows Preview 24 OpenKH package, Roxas and Xion use these Keyblade contact windows. Axel uses the corresponding body or chakram contact. Frames are local to each motion, and both ends are inclusive.

| Attack | Companion slot | Roxas and Xion | Axel |
| --- | ---: | --- | --- |
| Air opener | 204 | 10–18, Keyblade | 0–36, body |
| Air follow-up | 205 | 12–22, Keyblade | 3–41, chakram |
| Air finisher | 206 | 12–34, Keyblade | 43–63, chakram |

The Preview 40 candidate extends Axel’s companion body air hold from frame 53 through frame 63. The disc retains attack 435 and its original contact window. Check a rebuilt ZIP with `python verification/check_axel_companion_audio.py PREVIEW.zip --require-finisher`.

The native Arena uses the same Roxas and Xion companion motion and Keyblade files. A CPU facing either fighter can anticipate a swing in the five frames before its contact window opens. Its opportunity to punish recovery begins after the last active frame. For the aerial finisher that means startup at frames 7–11 and recovery beginning at frame 35. Opponent position, guard, and invulnerability still determine whether a contact deals damage.

In the [native Master replay with Axel facing Roxas](master-cpu-swapped.route), Roxas landed all three aerial motions in sequence. Axel’s HP fell from 282 to 276, 271 and 259. Axel later won with 45 HP after 6,856 combat frames. This replay exercised the native build. Windows verification covered the shipped motion files and collision groups.

## Axel’s battle voice

The companion uses 20 Axel campaign recordings and plays short calls from the body animation on the ground and aerial openers and finishers. The weapon keeps its original sound effects. The filename ends in `xion` because that is the resource name inside the companion audio archive. Axel and Xion have separate copies. [OpenKH motion trigger reference](https://openkh.dev/kh2/file/anb/anb.html)

In the native Roxas vs Axel replay, replacing the voice file alone produced an identical audio capture. Adding the four animation cues produced an audible Axel call at 12.45 seconds that matched campaign recording 6 (normalized correlation 0.93). Both captures had the same damage, Guard, Reversal and Light Dash events. [Listen to the four-and-a-half-second gameplay capture](axel-chakram-audio.mp3).

Run `python verification/check_axel_companion_audio.py PLAYTEST.zip` to check the packaged voice table and all six body and weapon combo slots.
