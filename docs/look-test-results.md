# Look test results

**Emulator only (Ares 148).** On 2026-12-22 the user chose to test in emulators
for now, not on the M64. Emulator speed is an estimate: Ares does not prove how
fast a real console or the M64 will be.

Worst case: the whole screen filled with dense city.

| Look | Zoom | Average fps | Slowest frame |
|---|---|---|---|
| Sprites | none | 59.8 | 16.8 ms |
| 3D | close | 53.9 | 18.9 ms |
| 3D | middle | 49.3 | 23.3 ms |
| 3D | zoomed out | 25.4 | 47.2 ms (misses the 30 fps target) |

- At the middle and zoomed-out steps, the 3D test uses plainer dense buildings
  (no windows, some mostly hidden walls left out). This applies only above 150
  buildings on screen; the demo city has 40 tiles.
- fps is capped at 60, so it does not show how much room sprites have left.

**Not yet tested:** the M64, a real controller, and unplugging a controller.

**Chosen look: sprites**, by the user on 2026-12-23, after comparing in Ares.
