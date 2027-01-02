# Electronics

## Circuit board (PCB)

- `BrailleGo-PCB-Gerbers.zip` – Gerber and drill files, ready to upload to a PCB manufacturer such as JLCPCB or PCBWay
- `Gerbers/` – the same files unzipped, so you can view them individually

The board is two-layer and was designed in KiCad.

| File | Layer |
|------|-------|
| `1-F_Cu.gtl` / `1-B_Cu.gbl` | Front / back copper |
| `1-F_Mask.gts` / `1-B_Mask.gbs` | Front / back solder mask |
| `1-F_Paste.gtp` / `1-B_Paste.gbp` | Front / back solder paste |
| `1-F_Silkscreen.gto` / `1-B_Silkscreen.gbo` | Front / back silkscreen |
| `1-Edge_Cuts.gm1` | Board outline |
| `1-PTH-drl.gbr` / `1-NPTH-drl.gbr` | Plated / non-plated drill holes |

Licensed under CERN-OHL-S-2.0. Copyright © 2026 Tom Hunt and Felix Hunt (Hunt Robotics).
