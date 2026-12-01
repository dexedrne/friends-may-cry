# Axel scale in Windows Preview 9

The Friends Are Everything player model and the Network Versus guest model both measure 165.97 KH2 model units tall in their bind poses. Measurements use vertices referenced by visible mesh triangles in the released OpenKH ZIP.

| Bind-pose height | Roxas | Xion | Axel |
| --- | ---: | ---: | ---: |
| Campaign player (229 joints) | 169.54 | 155.98 | 165.97 |
| Versus guest (62 joints) | 169.45 | 158.17 | 165.97 |

Both guest object entries select the N_PO010_RTN motion set. The Axel guest uses the same entry as Xion with its model replaced by MP_AXEL_RTN. OpenKH baked each clip against each guest model. The ranges below compare mesh heights at corresponding frames, including the hands and hair.

| Guest clip | Frames compared | Axel as a percentage of Roxas height | Axel as a percentage of Xion height |
| --- | ---: | ---: | ---: |
| Idle (slot 0) | 93 | 97.1–98.5% | 105.2–105.7% |
| Ground opener (slot 201) | 42 | 88.2–99.0% | 99.7–109.7% |
| Air opener (slot 204) | 17 | 89.5–93.3% | 102.5–109.9% |

The figures show body geometry at a common camera scale. In-game actor scaling, weapon attachments, and hitboxes require separate checks.

![Roxas, Xion and Axel at matching idle, ground attack and air attack frames](windows-versus-guest-scale.png)

[Windows Preview 9 release](https://github.com/dexedrne/friends-may-cry/releases/tag/v0.1.6-preview.9)
