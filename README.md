# Stamina Warning Mod (TotK 1.4.3)

A lightweight native `exlaunch`-compatible (`subsdk9`) code plugin mod for **The Legend of Zelda: Tears of the Kingdom (v1.4.3)**, built for `totk-pc-recomp` (v0.5.0+).

## Features
- **Audio chime:** Plays a single crisp in-game alert chime (`mc_HeartAlert_L`) when remaining stamina crosses below the configured threshold.
- **Tactile controller rumble:** Triggers a strong double-beat controller rumble (`Large` preset).
- **Visual stamina wheel feedback:** Pulses the stamina wheel scale (`1.65×` / `1.45×`) and briefly tints it yellow/gold via `Pa_StaminaGauge_00`'s built-in `ChargeColor` animator.
- **Unsafe states only:** Triggers while **swimming**, **paragliding / midair**, or **climbing** — stays silent while sprinting on the ground.
- **One-shot latch:** Fires once per threshold crossing and resets cleanly once stamina recovers above `threshold + 2.5%`.
- **Live-reloaded config:** Reads `<profile>/sdcard/StaminaWarning.txt` every ~2 seconds (auto-created on first run) so you can change the threshold while playing without restarting or recompiling.

## Installation
1. Copy the compiled `subsdk9` to:
   ```
   <totk-pc-recomp>/game/mods/StaminaWarning/exefs/subsdk9
   ```
2. Launch `totk-pc-recomp` — it will validate and incrementally build `StaminaWarning` automatically.

## Configuration
On first gameplay load, the mod automatically creates:
```
<totk-pc-recomp>/game/profile/sdcard/StaminaWarning.txt
```
Edit `threshold` to any of the following (picked up within ~2 seconds in-game):
- `1/8` (12.5% of last wheel)
- `1/4` (25% of last wheel — default)
- `3/8` (37.5% of last wheel)
- `1/2` (50% of last wheel)
- Or any integer percentage from `5` to `95` (e.g. `20`)

## Building
Requires AArch64-capable `clang++`, `ld.lld`, and `python3` (uses `totk-pc-recomp`'s bundled `llvm/` and `python/` by default):
```bash
./build.sh
```
You can override paths with environment variables:
```bash
CLANG=clang++ LLD=ld.lld PY=python3 OUT_NSO=./subsdk9 ./build.sh
```

## License
MIT — see [LICENSE](LICENSE).
