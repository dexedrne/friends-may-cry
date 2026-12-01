# Windows Versus guest combos in Preview 10

The host routes a guest's Attack to `atk_combo_g` on the ground and `atk_combo_a` in the air. A second tap during recovery queues one request. Once the current combo action releases the actor and the 45-frame cooldown ends, the host selects ground or air from the actor's state at that moment.

A host dispatch test maintained the native action pointer across 60 frames after a second tap. The first ground attack continued. Clearing the action pointer while the guest was airborne dispatched one aerial follow-up. A neutral sample produced no further attack. A separate Guard sample canceled the pending request.

## Fighter movesets

The released ZIP contains the same 28,658-byte action script in the Roxas, Xion and Axel guest models. The SHA-256 of each model's BAR type 3 member is `d1e1cd8c0a222676f53a6d5093c776d6e4632d44dec93755b22d36ce08c73b58`. All three guests select the same `N_PO010_RTN.mset` motion archive.

| Combo phase | Guest motion slot | Campaign Axel player slot |
| --- | ---: | ---: |
| Ground opener | 201 | 604 |
| Ground link | 202 | 608 |
| Ground finisher | 203 | 616 |
| Air opener | 204 | 724 |
| Air link | 205 | 728 |
| Air finisher | 206 | 732 |

Campaign Axel uses a 229-joint player rig with a character-specific motion overlay. The Versus guest uses a 62-joint rig. Matching Axel's campaign attacks on the guest requires retargeting the body and weapon motions and checking contact against the guest's collision groups. The shared inputs alone leave that work open.

[Guest rig measurements and pose comparison](windows-versus-guest-scale.md)

## Axel animation development

The retargeting tool reads the Preview 10 ZIP and writes five pairs of raw body and right-chakram motion tracks. It maps the campaign skeleton to the guest skeleton, preserves guest limb lengths and carries the weapon trajectory from campaign socket 178 to guest socket 51. The inherited air link at guest slot 205 still needs a separate pass.

| Guest slot | Campaign slot | Body and weapon frames |
| --- | --- | ---: |
| 201 | 604 | 32 |
| 202 | 608 | 32 |
| 203 | 616 | 48 |
| 204 | 724 | 30 |
| 206 | 732 | 75 |

All 217 frames retained the campaign joints’ rest-relative rotations on the mapped bones within 0.00001 per matrix element. Across all five clips, the maximum right-chakram trajectory difference relative to the weapon socket was below 0.00004 units per coordinate. Absolute socket positions differ with guest proportions. The opener comparison uses the actual campaign and guest meshes, chakram mesh, and corresponding animation frames.

![Campaign and retargeted guest ground opener with equipped chakram](axel-guest-ground-opener.png)

To reproduce, run `python pc/tools/retarget_axel_guest.py PREVIEW_10.zip OUTPUT_DIRECTORY` with NumPy installed. The exported tracks are development assets. Runtime integration still needs an Axel-specific motion bank and weapon attachment, hit-window verification, and a match on both seats.
