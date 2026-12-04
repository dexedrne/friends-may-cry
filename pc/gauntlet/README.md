# Level 1 Gauntlet Sandlot

The staged Windows room adds battle program `0x7e` to `ard/us/tt04.ard`. It spawns Larxene as the second boss. The Arena runtime supplies Marluxia through the usual opponent slot. All Preview 12 battle programs keep their original instructions, including the empty program 2. The other campaign room members match Preview 12 byte for byte.

On entry to the final encounter, the Windows runtime selects battle program `0x7e` in the disposable Arena save. Sandlot is world 2, room 4. Its battle program is the little-endian 16-bit field at save offset `0x32a`. Choose Arena → Solo challenges → Level 1 Gauntlet and select Start. The Windows encounter controller tracks both bosses separately.

To reproduce the staged room, run the following from the repository root with the full Windows Preview 12 ZIP and the native Arena Pack's room.

```sh
python pc/tools/build_gauntlet_room.py PREVIEW_12.zip /path/to/rmc/arena-duo-tt04.ard pc/gauntlet/ard/us/tt04.ard
```

The staged file has SHA-256 `3c40f6e549e2f02efb2fe79efa50b57e8f9c5b06c0466327958b5ff84cde0e8e`.

## Gameplay verification

A headless native replay used a disposable Arena seed with program 126 selected and its checksum recalculated. The native final-room override loaded the exact staged Windows room. The player cleared Axel in Sandlot, Larxene in Station Plaza, and the two-boss finale in Sandlot. The final room trace reported battle program `0x7e`. Larxene reached 0 HP first. Marluxia kept fighting until his HP reached 0. The result recorded a player win with 4 HP remaining and the route returned to the title screen. The recorded inputs are in [gauntlet-duo.route](../../verification/gauntlet-duo.route).

The retry replay checks that the player survives Larxene’s first strike with at least 8 HP. It then loses to Larxene in Station Plaza, restarts against Axel with 20 HP and zero EXP, then defeats Axel and returns to Station Plaza for a fresh fight. [Replay inputs](../../verification/gauntlet-retry.route).

In an 800×600 render of the first fight, Axel’s 24 HP occupied three successive 8 HP tiers. At 20, 12 and 4 HP, the live fill measured 75 of 150 pixels in green, orange and red respectively. At 16 and 8 HP, the next color filled all 150 pixels. The foe track was empty at zero. Roxas stayed at 20 HP with a full green bar below MP. The pale section in the capture shows the most recent damage. [Frame captured at 4 HP](../../verification/gauntlet-hud-4hp.png).

In current native and Windows builds, each hit from Axel deals at most 5 damage. An earlier native render at 2853×2007 used a 12-damage cap and shows the player falling from 20 HP to 8 HP. The orange player bar occupied 155 of 544 pixels below MP, and Axel’s full green bar stayed at the top. [Earlier opening-hit capture](../../verification/gauntlet-opening-hit.webp).

With Xion entering fight two at full health, the first strike that previously dealt 31 damage now took her from 20 HP to 8. Left idle, she lost to the next strike 115 frames later. Retry restored 20 HP and zero EXP against Axel. She defeated him again and returned to Station Plaza.

As playable Axel or Kairi on native, use Light Dash to close on the opening boss and chase again after knockback. Both cleared the opening fight with six 4-damage contacts and their full 20 HP. To replay as Kairi, add one Right press and its nine-frame wait after the second Right in the fighter picker. [Axel’s opener replay](../../verification/gauntlet-axel-opener.route)
