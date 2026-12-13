<!-- MX5 VENENO (MX5 NAM A2) - unofficial community mod by @JOHNSTARCZ (Starcz), 2026. See AVISO_IA.md. -->
# MX5 VENENO v11 — HeadRush MX5 with 4 NAMs, new pedals and its own screens

**English** | [Português](README.pt-BR.md) | [Español](README.es.md)

**For bass and guitar.** Made by a bass player, with bass first in mind. But NAM plays any `.nam` model, bass or guitar, and everything else on the MX5 stays the same.

Modified firmware for the **HeadRush MX5 (2.7)**. It plays **NAM (Neural Amp Modeler)** models, up to **4 at the same time**, and adds new pedals, its own screens, a tuner that reads low A and many fixes for playing live.

<img src="docs/v11/rig.png" alt="MX5 rig with Tynder, Drop Starcz, Synth Starcz, B Dist 7000 vX, Bass Big Muffin, 2 NAM A2 PRO, 2 NAM LITE, BD DI V3 and IR STARCZ" width="640">

*A v11 rig with all 10 mod pedals: 2 NAM A2 PRO and 2 NAM LITE playing together.*

> 💚 **Support the project.** Every version takes many hours of testing and costs a lot in AI usage. If the mod helped you, see the [wallets at the end of the page](#support-the-project).

> **Warning.** Unofficial firmware, not affiliated with HeadRush/inMusic. Flashing modified firmware is at your own risk and may void your warranty. To go back to stock, flash the official 2.7 updater. If the MX5 does not boot, hold footswitches 1+2 while powering on and flash the official updater (2+3 erases your rigs).

## Download

Go to **[Releases](../../releases/latest)** and download **`MX5_VENENO_v11.zip`**. v10 is still available in Releases if you prefer it.

The zip contains only the project's own files: the **installer**, **MX-Edit** and the manuals. No HeadRush file is in the package.

1. Extract the whole zip into a folder.
2. Double-click **`Instalar_MX5_VENENO_v11.exe`**. It downloads the **official** HeadRush MX5 2.7 updater from the inMusic website and builds v11 on your PC (1 to 3 minutes). If Windows warns you, click *More info* → *Run anyway*.
3. Next to the installer you get:
   - **`1_INSTALAR_MX5_VENENO_v11`**: the firmware, ready to flash;
   - **`2_RESTAURAR_ORIGINAL_2.7`**: the official updater, to go back to stock whenever you want;
   - **`MX-Edit\arte`**: the pedal covers for the editor.
4. Close Wave Link, your DAW, MX-Edit and other audio apps. On the MX5: **Global Settings → … → Firmware Update**. Wait for the update screen to show completely.
5. Open `FirmwareUpdater.exe` in `1_INSTALAR_MX5_VENENO_v11` and click **Instalar MX5 VENENO v11**. Do not disconnect until it finishes.

Your rigs and NAM models stay on the MX5 after installing. Coming from v10, you can flash v11 on top.

> **Coming from v10:** the automatic NAM presets "NNN - name" are gone (MODEL picks the model by name) and the old MID Q is now LOW CUT (switched off in your old presets and rigs). The first boot takes a little longer because of this; the MX5 backs up the database before changing anything. Still, keep your own backup before updating.

## Stock MX5 2.7 × MX5 VENENO v11

| | **Stock 2.7** | **VENENO v11** |
|---|---|---|
| NAM models | none | **up to 4 per rig** (2 NAM A2 PRO + 2 NAM LITE), A2 FULL and LITE, same as official NAM |
| NAM model change | — | no silence and no click (~25 ms), models already loaded in memory |
| 44.1 / 96 kHz `.nam` files | — | converted to 48 kHz automatically |
| Level between models | — | `.nam` dBu calibration + EQUAL VOLUME |
| Bass pedals | few | **Tynder, Drop Starcz, Synth Starcz, BD DI V3, B Dist 7000 vX, Bass Big Muffin** |
| Drop Tune | slow attack, dull highs | **Drop Starcz**: faster attack, steady pitch down to low A, highs kept |
| IR | only the first 43 ms of the file, 48 kHz only | **whole IR (up to 12 s)**, 44.1 kHz accepted, level set automatically |
| Tuner | one mode; shows nothing on low A (A0) | **2 modes**: NORMAL (stock) and **BASS**, which reads from A0 with note, octave and cents |
| Footswitch | acts on release | **ON PRESS**: acts on press (FS1-2 or all) |
| Bumping a switch | changes the rig | **RIG HOLD**: a short tap (< 150 ms) does not change the rig |
| Rig header | — | **EXP A/B and BPM** with tempo pulse and on-screen TAP |
| Input/output meter | IN screen only | **I/O METER** next to the IN and OUT connectors |
| CPU | almost everything on 1 core | NAM on its own cores; per-core load and temperature on Page 4 |
| Screens | stock covers | **own covers for every pedal**, new boot, update and power-off screens |
| Language | English | EN, **PT**, ES and FR |
| Power off | could reboot by itself or just blank the screen | always powers off, with a **SYSTEM OFF** screen |
| Internal memory | — | database backups are capped: the memory no longer fills up |

## The mod pedals

<img src="docs/v11/pedais.png" alt="Mod pedal covers" width="800">

| Pedal | Replaces | What it does |
|---|---|---|
| **NAM A2 PRO** | 8-Bit Crush | Plays NAM models with EQ, **LOW CUT**, BLEND, GATE and LITE/AUTO/FULL |
| **NAM LITE** 🆕 | Ring Mod | Light NAM: MODEL, IN GAIN and OUT GAIN. More NAMs in the same rig |
| **Tynder** 🆕 | Anxiety OD | Bass overdrive with TIGHT or RAW mode and 8 presets |
| **Drop Starcz** | Panner | Drops the pitch 1 to 12 semitones, with a fast attack |
| **Synth Starcz** | Smart Harm | Synth that follows what you play, 3 sound banks |
| **BD DI V3** | Pitch Delay | SansAmp-style bass preamp, 9 presets |
| **B Dist 7000 vX** | B Dist 7000 | Bass distortion with a new engine and 12 modern metal presets |
| **Bass Big Muffin** | Tri Fuzz | Bass fuzz with NORMAL, DRY and BASS BOOST modes |
| **IR STARCZ** | IR / IR (1024) | Plays the whole IR (up to 12 s), accepts 44.1 kHz and sets the level automatically |

The stock pedals they replace are rarely used by bass players. The stock Drop Tune and Anxiety OD V2 are still there, unchanged.

### Where to find them

In the pedal selector, above Amp: the **NAM A2 PRO** and **NAM LITE** shortcuts, the **BASS** tab (bass pedals) and **CUSTOM IR**.

<img src="docs/v11/seletor.png" alt="Pedal selector with NAM A2 PRO, NAM LITE, BASS tab and CUSTOM IR" width="480">

On the main screen, **1 tap** on a pedal turns it on or off and **2 quick taps** open its control screen.

## What's new in v11

### NAM LITE: up to 4 NAMs in one rig 🆕

<img src="docs/v11/nam_lite.png" alt="NAM LITE screen" width="560">

A light NAM with just the essentials: **MODEL**, **IN GAIN** and **OUT GAIN**, like the TONE3000 plugin. It always runs at LITE size with the SIMD engine, about 5 times lighter than FULL (83 µs vs 462 µs per block in the MX5 test).

- **2 NAM A2 PRO + 2 NAM LITE** fit in one rig. Measured on the MX5 with all 4 on: ~270 µs average per 1 ms block and **no late blocks** (with the heavy pedals off; see Known limitations).
- The hardware encoder changes **1 model per click**.
- The bottom line shows **MODELS READY** or **LOADING MODELS**, like the PRO.
- Only A2 models have a LITE version.

### NAM A2 PRO: LOW CUT and aligned BLEND

<img src="docs/v11/nam_pro.png" alt="NAM A2 PRO screen with LOW CUT" width="560">

> ⚠️ **MID Q became LOW CUT.** In this version the MID Q control was sacrificed and turned into LOW CUT. That is why the **first boot of v11 takes a little longer**: the MX5 backs up the database and fixes the presets and rigs that used MID Q, leaving LOW CUT off. This only happens if you came from earlier versions with NAM A2 PRO; a fresh install skips it. Afterwards, check the EQ of your NAM rigs.

- **LOW CUT** (new): cuts lows from 20 to 120 Hz, 12 dB per octave. At minimum it is **OFF**. It takes the place of the old MID Q; MID now has a fixed width (Q 0.8).
- **Aligned BLEND:** many models (mostly drives) flip the phase, so mixing with the clean bass cancelled the lows. The MX5 now measures each model's delay and phase by itself and aligns the clean signal. With BLEND at 50%, 35–90 Hz came back **+2 to +9 dB** on those models.
- **Right name on screen:** the model name comes from its position in the list, and MODEL stops at the last model instead of wrapping around.
- **No preset per model:** MODEL picks the model by name. Each NAM has a neutral **+DEFAULT** preset to start from.
- **Faster switching:** TONE3000 SIMD engine on LITE and a model reserve that is ready in seconds.
- **44.1 or 96 kHz `.nam`** files now play at the right pitch (converted to 48 kHz only when needed).
- **dBu calibration:** if the `.nam` has calibration levels, the MX5 uses them. A model from TONE3000 sounds like it did there, with little tweaking.

### Tynder 🆕

<img src="docs/v11/tynder.png" alt="Tynder screen" width="560">

Bass overdrive with **DRIVE**, **TONE** and **LEVEL**, and **MODE** TIGHT (low-pass, tight lows) or RAW (high-pass, more attack). 8 presets included (TY 01 Iron Tight … TY 08 Black Tar).

### New Drop Starcz

Engine rebuilt for very low notes. Measured on the MX5, Down 1 to Down 5:
- **steady pitch:** error up to 1.3 cents (Down 1 to 4), no wobbling notes;
- **attack:** 9 out of 10 notes come out within ~14 ms, vs ~20 ms on the stock Drop Tune;
- **highs:** −2.5 dB at 6–12 kHz, vs −9.8 dB on stock.

### Tuner with 2 modes: NORMAL and BASS

<img src="docs/v11/afinador.png" alt="Tuner with the BASS switch" width="560">

The v11 tuner has **two modes**, picked with the switch on the tuner screen itself:

- **NORMAL**: the stock MX5 tuner, same as in 2.7. Good for guitar and 4-string bass.
- **BASS**: reads the **low A (A0)** of a 5-string bass, which the stock tuner does not show. It reads from A0 up with note, octave and cents (measured: 0.0 cent error on A0, B0, D1, E1, A1, D2 and G2).

To go back to the stock tuner, set the switch to **NORMAL**.

### Stage: ON PRESS, RIG HOLD, EXP/BPM and meters

<img src="docs/v11/in.png" alt="IN screen with I/O METER, EXP/BPM, ON PRESS and RIG HOLD" width="560">

The four buttons are on the **IN** screen (2 taps on the IN block):
- **ON PRESS** (OFF / FS1-2 / ALL): the footswitch acts **when you press it**, not on release. Holding 0.7 s undoes the tap and opens the FS1 menu, the Looper (FS2) or the tuner (FS3). *Experimental.*
- **RIG HOLD**: protects against bumps. A short tap (under 150 ms) does not change the rig. Holding **FS2 for 1 s** opens the Looper and **FS3 for 1 s** opens the tuner, without changing the rig.
- **EXP / BPM** (OFF / ON / TAP): shows in the header which expression pedal is active (**A** yellow, **B** red), the BPM with a tempo pulse and, in TAP, takes taps on the screen to set the tempo.
- **I/O METER**: input and output meters next to the rig's IN and OUT connectors.

> 💬 **Community requests:** the **A/B** letter in the header, which changes when you click the expression pedal toe switch, the **on-screen BPM** and the **on-screen TAP tempo** were requested by users in the YouTube comments. Thanks, everyone!

### New screens

Own covers for every pedal, same size and with readable names. New boot, update and power-off screens.

<img src="docs/v11/abertura.png" alt="v11 boot screen" width="380"> <img src="docs/v11/desliga.jpg" alt="SYSTEM OFF screen" width="380">

### Safer

- **Protected internal memory:** before each database change the MX5 keeps at most 1 backup per type, only copies when there is free space and deletes empty or repeated copies. Repeated Factory Resets no longer fill the memory.
- **PT, ES and FR** languages rebuilt and checked.

## v10 pedals are still here

**Synth Starcz**, **BD DI V3**, **B Dist 7000 vX**, **Bass Big Muffin** and **IR STARCZ** work as in v10. Details in the [manual](instalador/payload/files/usr/Evil/Scripts/MX5_VENENO_MANUAL_EN.txt).

**Adding NAM models:** in Global Settings, open **USB Transfer**, copy the `.nam` files to the `NAM` folder on the MX5 drive and tap **Sync**. The MX5 numbers the new files (`NNN - name`) and the app restarts once by itself. It is not a crash: do not power off.

## Global Settings page 4

<img src="docs/v11/pagina4.png" alt="Global Settings page 4" width="560">

Internal space and trash, **EQUAL VOLUME** (same level between models), **CALIBRATE DBU** (uses the `.nam` calibration), NAM models ready and missing IRs, total and per-core load (screen, audio, NAM, IR/reserve), temperature, uptime, power supply voltage, how to enter recovery and **language** (EN, PT, ES, FR).

## Comparisons

### NAM: same sound as official, faster

![NAM on MX5 VENENO v11: difference to official NAM and time per block](docs/v11/nam_igual_en.png)

At every boot the MX5 checks its engines against official NAM (NeuralAmpModelerCore) with the same model and uses the fastest one that gives the same result. In v11 **LITE** uses the TONE3000 **SIMD** engine and **FULL** uses MLA. The difference stays 123–126 dB below peak, rounding only: same sound, with 28% (LITE) and 37% (FULL) less processing than the official engine.

### Whole IR

![Long IR: what the MX5 played and what the mod plays](docs/v10/ir_en.png)

### USB recording (tested)
Tested on v11 on 2026-12-13: the MX5 records to the PC over USB as usual, with the looper and NAM playing.
- Use **Line 1/2 (HeadRush MX5)**: 44.1 kHz, stereo, 24-bit. This is the rig's processed sound.
- 30 seconds recorded with no gaps, cutouts or dropped samples.
- Line 3/4 carries only low noise, not the rig sound. Record the rig from Line 1/2.
- On Windows, use the HeadRush driver and pick the MX5 as the input in your recording software. Turn **USB Audio** on in the MX5 before opening the software.
- One or two clicks may show up in the first second when the recording starts; after that the sound is clean.
- While USB Audio is on, MX-Edit cannot talk to the MX5. Turn USB Audio off to use the editor.

## MX-Edit (PC editor)

The package includes **portable MX-Edit**, no install needed. It recognizes v11 and shows the names, covers and controls of the mod pedals. Connect the MX5 over USB with **USB Audio off** and open `MX-Edit.exe`. Fork of [TicT4x's MX-Edit](https://github.com/TicT4x/MX-Edit) (MIT): [pagueobaixista-afk/MX-Edit](https://github.com/pagueobaixista-afk/MX-Edit).

## Known limitations

- **ON PRESS** with hold is experimental: the rig changes and comes back before the menu opens.
- **CPU limit:** with all 4 NAMs on, the heavy pedals (**Synth Starcz**, **Drop Starcz** and **BD DI V3**) make the sound choppy or distorted. Tested on the MX5: with every mod pedal on, **3 NAMs** fit (1 NAM A2 PRO on FULL + 2 NAM LITE); the fourth NAM saturates the CPU. To use all 4 NAMs, keep those heavy pedals off.
- USB Audio on Windows needs the HeadRush driver.
- Above 150 NAM models the MX5 does not crash, but some models are not ready for instant switching.

## Don't try this at home 🎮

<img src="docs/v11/limite_2lite.png" alt="Rig at the limit: all mod pedals on, 3 NAMs, only the second NAM A2 PRO off" width="560">

This is the rig at the limit: every mod pedal on, with 1 NAM A2 PRO on FULL and 2 NAM LITE playing. Only the second NAM A2 PRO is off. Build this rig, turn that NAM on, and the CPU saturates and your bass turns into a broken video game soundtrack. It's a joke, don't try this at home (let alone at a gig).

## Sources and credits

- [lolgab/headrush-nam-mod](https://github.com/lolgab/headrush-nam-mod): the HeadRush NAM mod this is based on (GPLv3).
- [tone-3000/nam-a2-engine](https://github.com/tone-3000/nam-a2-engine) (formerly tone-3000/embedded): A2 Lite/Full and SIMD engines (MIT).
- [sdatkinson/NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore): NAM reference implementation (MIT).
- [HiFi-LoFi/FFTConvolver](https://github.com/HiFi-LoFi/FFTConvolver): convolution used for the long IR (MIT).
- MX5 Bridge 0.7 and MX-Edit by [TicT4x](https://github.com/TicT4x/MX-Edit): USB access to the MX5 and PC editor (MIT).
- In the first versions: [SiulGalvan/Headrush-Forge-Patcher](https://github.com/SiulGalvan/Headrush-Forge-Patcher) (GPLv3) and [iosumurillo/GIGBOARD_NAM_AMP_PNG](https://github.com/iosumurillo/GIGBOARD_NAM_AMP_PNG) (GPLv3).

HeadRush and MX5 are trademarks of inMusic. Pedal names mentioned are only style references. This project is not affiliated with the manufacturer.

## License

GPLv3, as a derivative of headrush-nam-mod. See `LICENSE`. Study and build on it with credit to the author; do not copy it abusively ([AVISO_IA.md](AVISO_IA.md)).

## Support the project

This mod is made in my free time and really tested at rehearsals and on stage, with the help of a paid AI. Every version takes many hours and a lot of money in AI usage. If the mod helped you, any amount helps.

| Network | Coins | Address |
|---|---|---|
| **EVM**: Ethereum, BNB Smart Chain, Base, Arbitrum One, Optimism, Polygon PoS, Avalanche C-Chain | ETH, BNB, POL, AVAX, USDC, USDT | `0x1770c92B3B7fD682d0Df14eAbd862C3af42eA063` |
| **Solana** | SOL, USDC, USDT (SPL) | `4mgzTVfnSBbGwgm6JbHr3BuES8hZT8YWZDN3J5DJNNim` |

Check the network before sending: coins sent on the wrong network can be lost. Explorers: [Etherscan](https://etherscan.io/address/0x1770c92B3B7fD682d0Df14eAbd862C3af42eA063) · [Solscan](https://solscan.io/account/4mgzTVfnSBbGwgm6JbHr3BuES8hZT8YWZDN3J5DJNNim)

Thank you! 🤘
