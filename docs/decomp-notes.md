# Order of Ecclesia: decomp notes

Findings from mapping the ROM (USA, YR9E rev 0, SHA-1 `f9ebf006…fd7b`). The figures come from the user's own ROM. No
ROM data is kept here.

## Map (dsd 0.12.1, `tools/decomp/setup_decomp.sh`, 2026-12-24)
| | OoE | PoR | DoS |
|---|---|---|---|
| ARM9 binary | at 0x02000000, entry 0x02000800, uncompressed | 1,008,064 bytes | 788,288 bytes |
| Module params (build_info) | 0x02000BA0 | 0x02000B5C | 0x02000B00 |
| BSS | 0x020F6B40 – 0x021DD280 | 0x020F61C0 – 0x021CDF60 | 0x020C0740 – 0x0219E3E0 |
| ITCM / DTCM | 29,292 / 4,192 bytes, **DTCM at 0x027E0000** | 25,600 / 5,600, 0x027C0000 | 25,536 / 128, 0x027C0000 |
| Overlays | 86, none compressed; ov000 at 0x021DD280 | 119 | 39 |
| Functions | 10,518: main 3,820, ITCM 281, overlays 6,417 | 11,883 | 5,759 |

`delink` and `lcf` pass. dsd's workspace is `~/ooe-mister/decomp` in WSL (on the Windows drive it takes a minute, there
10 s); only its `config` is copied here.

## SDK versions
- **NitroSDK 4.1, Release Plus 3**: the header word is `0x04017533` (major 4, minor 1, relstep 30003). PoR is 3.1, DoS
  2.0. NitroSDK-PC's layer and ntrtwl's sources are 4.2, so OoE is the closest of the three games to the layer.
- **Strings in main:** `[SDK+NINTENDO:DWC2.2.30000.070824.2002_DWC_2_2]`, `[SDK+NINTENDO:WiFi2.1.30003.0709200229]`,
  `[SDK+UBIQUITOUS:CPS]`, `[SDK+UBIQUITOUS:SSL]`, `[SDK+NINTENDO:BACKUP]`, `[SDK+Actimagine:VX]`. One movie, `mv/vamp.vx`.
