# VolPluginPSP

A lightweight PSP XMB (VSH) plugin (only tested in **6.61 PRO-C Infinite**) that lets you control volume and screen brightness using the D-Pad while on the base XMB screen.

## Features

- **Base XMB Only**: Toggle works exclusively on the main XMB screen (disabled in games, Music/Video/Photo players, Browser, OSK, VSH Menu, and other sub-systems). Leaving the base XMB automatically exits Volume Control Mode.
- **Persistent On-Screen Display**: While Volume Control Mode is enabled, an overlay stays visible at the bottom of the screen showing the volume level (`0–30` or `MUTE`) and screen brightness (`10%–100%`).
- **XMB Input Isolation**: D-Pad directions and `HOME` are blocked from moving the XMB cursor while Volume Control Mode is active.

## Controls

| Button | Action (Base XMB Only) |
| --- | --- |
| **PlayStation (`HOME`)** | Toggle **Volume Control Mode** ON / OFF |
| **D-Pad Left / Right** | Decrease / Increase Volume (`0` – `30`) |
| **Hold D-Pad Left (5s)** | Jump to **Full Mute** |
| **Hold D-Pad Right (5s)** | Jump to **Full Volume** (`30/30`) |
| **D-Pad Up / Down** | Increase / Decrease Brightness (`10%` – `100%`) |

## Installation (6.61 PRO-C Infinite)

1. Download or build `vol_xmb.prx`.
2. Copy `vol_xmb.prx` to `ms0:/seplugins/vol_xmb.prx` (or `ef0:/seplugins/vol_xmb.prx` on PSP Go).
3. Add the following line to `seplugins/vsh.txt`:
   ```text
   ms0:/seplugins/vol_xmb.prx 1
   ```
   *(Use `ef0:/seplugins/vol_xmb.prx 1` for PSP Go internal storage.)*
4. Open the PRO VSH Menu (`SELECT`) and choose **Reset VSH**.

## Building from Source

See [SETUP.txt](SETUP.txt) for instructions on installing PSPSDK and dependencies locally inside this folder, then run:

```bash
source ./env.sh
make
```
