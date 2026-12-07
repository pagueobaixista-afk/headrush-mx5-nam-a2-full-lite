<!-- MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Ver AVISO_IA.md. -->
# MX5 VENENO v10 — HeadRush MX5 with NAM, new pedals and its own screen

**English** | [Português](README.pt-BR.md) | [Español](README.es.md)

**Works for bass and guitar.** It was made by a bass player, thinking of bass first. But the NAM A2 PRO plays any `.nam` model, bass or guitar, and everything else on the MX5 stays the same.

Modified firmware for the **HeadRush MX5 (2.7)**. It plays **NAM (Neural Amp Modeler)** models, including full **A2** models, and brings new pedals, its own control screen and several fixes for playing live.

<img src="docs/v10/rig.png" alt="Rig on the MX5 with NAM A2 PRO, Drop Starcz, Synth Starcz, BD DI V3, B Dist 7000 vX, Bass Big Muffin and IR STARCZ" width="640">

*The MX5 screen on v10, with all the mod pedals in the same rig.*

> 💚 **Support the project.** Each version takes many hours of testing and costs a lot in AI usage. If the mod helped you, see the [wallets at the end of the page](#support-the-project).

> **Warning.** Unofficial firmware, not affiliated with HeadRush/inMusic. Flashing modified firmware is at your own risk and may void the warranty. To go back to the original, flash the official 2.7 updater. If the MX5 does not turn on, hold footswitches 1+2 while powering on and flash the official updater (2+3 erases the rigs).

## 🎬 How to install and use (video)

[<img src="https://i.ytimg.com/vi/OqAevjbUEBo/hqdefault.jpg" alt="Video: how to install and use MX5 VENENO v10" width="480">](https://youtu.be/OqAevjbUEBo)

[Watch on YouTube](https://youtu.be/OqAevjbUEBo): full installation and how to use the pedals (in Portuguese).

## Download

Go to **[Releases](../../releases/latest)** and download **`MX5_VENENO_v10.zip`**. Only the newest version is kept for download.

The zip has only what belongs to the project: the **installer**, **MX-Edit** and the manuals. No HeadRush file is in the package.

1. Extract the whole zip into a folder.
2. Double-click **`Instalar_MX5_VENENO_v10.exe`**. It downloads the **official** HeadRush MX5 2.7 updater from the inMusic site and builds v10 on your PC (1 to 3 minutes). If Windows warns you, click *More info* → *Run anyway*.
3. Three things appear next to the installer:
   - **`1_INSTALAR_MX5_VENENO_v10`**: the firmware ready to flash;
   - **`2_RESTAURAR_ORIGINAL_2.7`**: the official updater, to go back to the original whenever you want;
   - **`MX-Edit\arte`**: the pedal covers for the editor.
4. Close Wave Link, DAW, MX-Edit and other audio programs. On the MX5: **Global Settings → … → Firmware Update**. Wait for the update screen to appear completely.
5. Open `FirmwareUpdater.exe` in the `1_INSTALAR_MX5_VENENO_v10` folder and click **Instalar MX5 VENENO v10**. Do not disconnect until it finishes.

Your rigs and NAM models stay on the MX5 after the installation.

## Does it work for guitar?

**Yes.** The NAM A2 PRO plays any `.nam` model (amp, pedal or amp + cab), bass or guitar. Stock amps, cabs, effects and rigs stay the same. The pedals made for bass (Drop Starcz, Synth Starcz, BD DI V3, B Dist 7000 vX, Bass Big Muffin) sit together in the **BASS** tab. If you play guitar, you can simply not use them.

## What comes in v10

| Pedal | Takes the place of | What it does |
|---|---|---|
| **NAM A2 PRO** | 8-Bit Crush | Plays NAM models, with EQ, BLEND and GATE |
| **Drop Starcz** | Panner | Lowers the tuning by 1 to 12 semitones, with fast attack |
| **Synth Starcz** | Smart Harm | Synth that follows what you play, with 3 sound banks |
| **BD DI V3** | Pitch Delay | SansAmp-style bass preamp, with 9 presets |
| **B Dist 7000 vX** | B Dist 7000 | Bass distortion with a new engine and 12 modern metal presets |
| **Bass Big Muffin** | Tri Fuzz | Bass fuzz with NORMAL, DRY and BASS BOOST modes |
| **IR STARCZ** | IR / IR (1024) | Plays the whole IR (up to 12 s), accepts 44.1 kHz and sets the volume by itself |

The stock pedals that gave way to these are rarely used by bass players. The stock Drop Tune is still there, unchanged.

### Where to find them

In the pedal selector, above Amp, you find the **NAM A2 PRO** shortcut, the **BASS** tab (which opens the list of bass pedals) and **CUSTOM IR**.

<img src="docs/v10/seletor_bass.png" alt="Pedal selector with NAM A2 PRO, BASS tab and CUSTOM IR" width="480">

### Turn on, turn off and edit

On the main screen, **1 tap** on the pedal turns it on or off and **2 quick taps** open the control screen. On v10 the IR works this way too.

## The pedals, one by one

### NAM A2 PRO

<img src="docs/v10/nam.png" alt="NAM A2 PRO screen" width="560">

| On screen | What it does |
|---|---|
| **MODEL NAM** | Picks the model (`<` and `>`). Shows the name, the number and the type (A2 FULL/LITE, rate). |
| **LITE / AUTO / FULL** | Model size. **FULL** sounds the same as the official NAM. **LITE** is lighter. **AUTO** picks by itself. |
| **INPUT / OUTPUT** | Gain going into the model and volume coming out. |
| **BLEND** | Mixes the clean bass with the NAM. 100% = NAM only. |
| **GATE** | Cuts the noise when you are not playing. Default −60 dB. At the minimum it is off. |
| **BASS / MID / MID FREQ / MID Q / TREBLE** | NAM EQ. **PRE** or **POST** chooses whether it sits before or after the model. |

At the bottom, the screen shows how many models you have and the **safe limit (150)**. After power on, it shows in yellow **LOADING MODELS: N/68 (~X S)** while the MX5 prepares the models so switching is instant, and in green **MODELS READY** when it is done (~25 s with 68 models). Switching before that works, it just takes a moment longer.

**How to add models:** in Global Settings, open **USB Transfer**, copy the `.nam` files to the `NAM` folder of the MX5 drive and tap **Sync**. The MX5 numbers the new files (`NNN - name`), creates the presets and the app restarts by itself once. It is not frozen: do not power off.

You can use **two NAMs in the same rig**, each with its own model.

### Drop Starcz

<img src="docs/v10/drop.png" alt="Drop Starcz screen" width="560">

| On screen | What it does |
|---|---|
| **DROP** | How much it lowers: from −1 to −12 semitones (−12 = one octave). |
| **TIMBRE** | 0% = raw, 50% = neutral, 100% = more mids and body. |
| **LEVEL** | Volume, from −12 to +12 dB. |
| **TCHUG** | Highlights the palm-muted pick: stronger attack, drier tail. 0% = off. |
| **TIGHT** | Cuts the loose low end so the riff stays tight. |

On v10 the splices were redone for very low notes (drop A on a 5-string bass), and the delay no longer grows on big drops.

### Synth Starcz

<img src="docs/v10/synth.png" alt="Synth Starcz screen" width="560">

Bass synth that follows what you play, with 3 sound banks (**CLASSIC**, **DUBSTEP** and **STARCZ**) and ready-made presets. **EFFECT** and **DIRECT** set the mix between the synth and the clean bass, and **SENS** adjusts the sensitivity to the way you play (MIN, LOW, MED, HIGH).

### BD DI V3

<img src="docs/v10/bddi.png" alt="BD DI V3 screen" width="560">

SansAmp-style bass preamp: LEVEL, BLEND, TREBLE, PRESENCE, DRIVE, BASS, MID, MID SHIFT (500 Hz / 1 kHz), BASS SHIFT (40 / 80 Hz) and 6 **VOICINGS**. Comes with 9 presets.

### B Dist 7000 vX

<img src="docs/v10/bdist.png" alt="B Dist 7000 vX screen" width="560">

Bass distortion with a new engine: DRIVE, BLEND, LEVEL, MASTER, 6-band EQ, **ATTACK** (CUT / FLAT / BOOST) and **GRUNT** (LOW / FLAT / HIGH). Comes with 12 modern metal presets ("vX 01" to "vX 12").

### Bass Big Muffin

<img src="docs/v10/bigmuff.png" alt="Bass Big Muffin screen" width="560">

SUSTAIN, TONE and VOLUME. The **MODE** (NORMAL, DRY, BASS BOOST) is on the pedal screen and applies to all rigs. DRY mixes the whole clean sound with the fuzz, like on the real pedal.

### IR STARCZ

<img src="docs/v10/ir.png" alt="IR STARCZ screen" width="560">

From the factory, the MX5 uses only the start of the IR file (43 ms) and throws the rest away. On v10 the **whole IR plays (up to 12 s)**, **44.1 kHz** files work and the **volume is set by itself**.

![Long IR: what the MX5 played and what v10 plays](docs/v10/ir_en.png)

## Global Settings page 4

<img src="docs/v10/pagina4.png" alt="Global Settings page 4" width="560">

Everything about the mod in one place:
- internal space and trash, with a button to empty it;
- **EQUAL VOLUME**: same volume across NAM models (uses the volume recorded in each `.nam`);
- how many NAM models are ready and how many IRs your rigs use but no longer exist;
- warning and button to turn the NAM engine back on if the crash protection turns it off;
- usage of each processor core, temperature, uptime and power supply voltage;
- **language**: EN, PT, ES or FR. The technical terms every musician uses stay in English.

## Comparisons

### NAM: same as the official one

![NAM A2 on the MX5: difference from the official NAM and processing time](docs/nam-a2-v8.png)

**Left:** how much the sound differs from the official NAM, with the same model and the same DI. On **FULL** the difference is only floating-point rounding: it is the same sound. **Right:** how much of each 1 ms block of audio the NAM takes. The NAM engine has been the same since v8.

### Model switch with no gap in the sound

The models are ready in memory before you need them. On v8 the sound dropped out for more than 1 second. On v10 the volume dips and comes back in ~25 ms, with no silence and no pop.

![Model switch: v8 vs v10](docs/v10/troca_en.png)

### Drop Starcz × stock Drop Tune

Same bass riff, 4 semitones down. With the stock Drop Tune, half of the notes come out with up to **12 ms** of delay. With Drop Starcz on v10, up to **~3 ms**. On the slowest notes the gap is big too: 9 out of 10 notes come out within 58 ms on stock and within 30 ms on Drop Starcz.

![Attack delay: stock drop vs Drop Starcz](docs/v10/drop_en.png)

*Stock: measured on the MX5. v10: the Drop Starcz code run on a PC with the same audio. The old 2.5 ms figure came from a test version, before the fixes against popping on low notes.*

### NAM gate: why −60 dB

With −40 dB (the old default), the gate cut a quarter of the note. With **−60 dB** the note stays almost whole (95%) and the idle noise drops to −95 dBFS, practically silence.

![NAM gate: sound kept and noise](docs/v10/gate_en.png)

### How much processor each pedal uses

The MX5 has 4 cores. From the factory almost everything runs on one. In the mod, the NAM has a core just for itself, the Synth runs on the audio core and the last core prepares the models and calculates the IR tail.
![Processor usage per pedal](docs/v10/cpu_en.png)

## Other v10 fixes

- **No pop** when turning the mod pedals (NAM, Drop, Synth, B Dist, Big Muffin) and the IR on and off, or when switching NAM models.
- **"Restore the last state?"** (when the MX5 was not shut down properly) is answered **YES** by itself in ~3 s. To turn this off, create `NAM/auto_sim_off.txt` on the drive. It does not work with USB Audio on.
- **Power button:** if the app freezes on closing, the MX5 powers off anyway. Before, it could turn back on by itself or only blank the screen.
- The mod names also show on the footswitch and in Hardware Assign.

<img src="docs/v10/abertura_v10.png" alt="v10 startup screen" width="300">

## MX-Edit (editor on the PC)

The package brings the **portable MX-Edit**, which needs no installation. It recognizes v10 and shows the names, covers and controls of the mod pedals. Connect the MX5 by USB with **USB Audio off** and open `MX-Edit.exe`. Fork of [TicT4x's MX-Edit](https://github.com/TicT4x/MX-Edit) (MIT): [pagueobaixista-afk/MX-Edit](https://github.com/pagueobaixista-afk/MX-Edit).

## Known limitations

- USB Audio on Windows needs the HeadRush driver.
- The automatic YES of "Restore" does not work with USB Audio on.
- Above 150 NAM models the MX5 does not crash, but some models are not ready for instant switching.

## Sources and credits

- [lolgab/headrush-nam-mod](https://github.com/lolgab/headrush-nam-mod): the NAM mod for HeadRush this one is based on (GPLv3).
- [tone-3000/embedded](https://github.com/tone-3000/embedded): A2 Lite/Full engines (MIT).
- [sdatkinson/NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore): NAM reference implementation (MIT).
- [HiFi-LoFi/FFTConvolver](https://github.com/HiFi-LoFi/FFTConvolver): convolution used in the long IR (MIT).
- MX5 Bridge 0.7 and MX-Edit, by [TicT4x](https://github.com/TicT4x/MX-Edit): access to the MX5 over USB and PC editor (MIT).
- In the first versions: [SiulGalvan/Headrush-Forge-Patcher](https://github.com/SiulGalvan/Headrush-Forge-Patcher) (GPLv3), which put NAM and Bridge into a single image, and [iosumurillo/GIGBOARD_NAM_AMP_PNG](https://github.com/iosumurillo/GIGBOARD_NAM_AMP_PNG) (GPLv3), which showed how to swap the pedal images on the screen.

The v10 code is in this repository: `motor/` (engine and pedals; `motor/v10` has the full hook code), `firmware/v92/` (screens and firmware assembly) and `instalador/` (installer and package generation).

HeadRush and MX5 are trademarks of inMusic. The pedal names mentioned are only a style reference. This project is not affiliated with the manufacturer.

## License

GPLv3, as a derivative of headrush-nam-mod. See `LICENSE`. Study it and take inspiration with credit to the author; do not copy abusively ([AVISO_IA.md](AVISO_IA.md)).

## Support the project

This mod is made in free time and truly tested in rehearsal and on stage, with the help of a paid AI. Each version takes many hours and a lot of money in AI usage. If the mod helped you, any amount helps.

| Network | Coins | Address |
|---|---|---|
| **EVM**: Ethereum, BNB Smart Chain, Base, Arbitrum One, Optimism, Polygon PoS, Avalanche C-Chain | ETH, BNB, POL, AVAX, USDC, USDT | `0x1770c92B3B7fD682d0Df14eAbd862C3af42eA063` |
| **Solana** | SOL, USDC, USDT (SPL) | `4mgzTVfnSBbGwgm6JbHr3BuES8hZT8YWZDN3J5DJNNim` |

Check the network before sending: a coin sent on the wrong network can be lost. Explorers: [Etherscan](https://etherscan.io/address/0x1770c92B3B7fD682d0Df14eAbd862C3af42eA063) · [Solscan](https://solscan.io/account/4mgzTVfnSBbGwgm6JbHr3BuES8hZT8YWZDN3J5DJNNim)

Thank you! 🤘
