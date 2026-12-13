<!-- MX5 VENENO (MX5 NAM A2) - mod comunitario no oficial por @JOHNSTARCZ (Starcz), 2026. Ver AVISO_IA.md. -->
# MX5 VENENO v11 — HeadRush MX5 con 4 NAM, pedales nuevos y pantallas propias

[English](README.md) | [Português](README.pt-BR.md) | **Español**

**Sirve para bajo y para guitarra.** Lo hizo un bajista, pensando primero en el bajo. Pero el NAM toca cualquier modelo `.nam`, de bajo o de guitarra, y todo lo demás de la MX5 sigue igual.

Firmware modificado para la **HeadRush MX5 (2.7)**. Toca modelos **NAM (Neural Amp Modeler)**, hasta **4 al mismo tiempo**, y trae pedales nuevos, pantallas propias, un afinador que lee el La grave y varias correcciones para tocar en vivo.

<img src="docs/v11/rig.png" alt="Rig en la MX5 con Tynder, Drop Starcz, Synth Starcz, B Dist 7000 vX, Bass Big Muffin, 2 NAM A2 PRO, 2 NAM LITE, BD DI V3 e IR STARCZ" width="640">

*Un rig de la v11 con los 10 pedales del mod: 2 NAM A2 PRO y 2 NAM LITE sonando juntos.*

> 💚 **Apoya el proyecto.** Cada versión lleva muchas horas de prueba y cuesta caro en uso de IA. Si el mod te ayudó, mira las [billeteras al final de la página](#apoya-el-proyecto).

> **Aviso.** Firmware no oficial, sin relación con HeadRush/inMusic. Grabar firmware modificado es bajo tu propio riesgo y puede anular la garantía. Para volver al original, graba el actualizador oficial 2.7. Si la MX5 no enciende, mantén los footswitches 1+2 al encender y graba el actualizador oficial (2+3 borra los rigs).

## Descargar

Ve a **[Releases](../../releases/latest)** y descarga **`MX5_VENENO_v11.zip`**. La v10 sigue disponible en Releases para quien la prefiera.

El zip trae solo lo que es del proyecto: el **instalador**, el **MX-Edit** y los manuales. Ningún archivo de HeadRush va en el paquete.

1. Extrae el zip entero en una carpeta.
2. Haz doble clic en **`Instalar_MX5_VENENO_v11.exe`**. Descarga el actualizador **oficial** HeadRush MX5 2.7 del sitio de inMusic y arma la v11 en tu PC (1 a 3 minutos). Si Windows avisa, haz clic en *Más información* → *Ejecutar de todas formas*.
3. Junto al instalador aparecen:
   - **`1_INSTALAR_MX5_VENENO_v11`**: el firmware listo para grabar;
   - **`2_RESTAURAR_ORIGINAL_2.7`**: el actualizador oficial, para volver al original cuando quieras;
   - **`MX-Edit\arte`**: las portadas de los pedales para el editor.
4. Cierra Wave Link, el DAW, MX-Edit y otros programas de audio. En la MX5: **Global Settings → … → Firmware Update**. Espera a que la pantalla de actualización aparezca completa.
5. Abre `FirmwareUpdater.exe` de la carpeta `1_INSTALAR_MX5_VENENO_v11` y haz clic en **Instalar MX5 VENENO v11**. No desconectes hasta que termine.

Tus rigs y modelos NAM siguen en la MX5 después de instalar. Si vienes de la v10, puedes grabar la v11 encima.

> **Si vienes de la v10:** los presets automáticos "NNN - nombre" del NAM ya no existen (MODEL elige el modelo por el nombre) y el antiguo MID Q ahora es LOW CUT (apagado en tus presets y rigs antiguos). El primer arranque tarda un poco más por eso; la MX5 hace una copia de la base antes de cambiar nada. Aun así, guarda tu propio backup antes de actualizar.

## MX5 2.7 original × MX5 VENENO v11

| | **2.7 original** | **VENENO v11** |
|---|---|---|
| Modelos NAM | no tiene | **hasta 4 por rig** (2 NAM A2 PRO + 2 NAM LITE), A2 FULL y LITE, igual al NAM oficial |
| Cambio de modelo NAM | — | sin silencio y sin chasquido (~25 ms), modelos ya listos en memoria |
| Archivos `.nam` de 44,1 / 96 kHz | — | convertidos a 48 kHz automáticamente |
| Volumen entre modelos | — | calibración dBu del `.nam` + EQUAL VOLUME |
| Pedales de bajo | pocos | **Tynder, Drop Starcz, Synth Starcz, BD DI V3, B Dist 7000 vX, Bass Big Muffin** |
| Drop Tune | ataque lento, agudos apagados | **Drop Starcz**: ataque más rápido, afinación firme hasta el La grave, agudos conservados |
| IR | solo los primeros 43 ms del archivo, solo 48 kHz | **IR entero (hasta 12 s)**, acepta 44,1 kHz, volumen ajustado solo |
| Afinador | un solo modo; no muestra el La grave (A0) | **2 modos**: NORMAL (el de fábrica) y **BASS**, que lee desde A0 con nota, octava y cents |
| Footswitch | actúa al soltar | **ON PRESS**: actúa al pisar (FS1-2 o todos) |
| Rozar el pedal | cambia el rig | **RIG HOLD**: un toque corto (< 150 ms) no cambia el rig |
| Cabecera del rig | — | **EXP A/B y BPM** con pulso del tempo y TAP en pantalla |
| Medidor de entrada/salida | solo en la pantalla IN | **I/O METER** junto a los conectores IN y OUT |
| Procesador | casi todo en 1 núcleo | NAM con núcleos propios; uso de cada núcleo y temperatura en la Página 4 |
| Pantallas | portadas de fábrica | **portadas propias para todos los pedales**, pantallas nuevas de inicio, actualización y apagado |
| Idioma | inglés | EN, PT, **ES** y FR |
| Apagar | podía reiniciarse sola o solo apagar la pantalla | apaga siempre, con pantalla **SYSTEM OFF** |
| Memoria interna | — | copias de seguridad de la base limitadas: la memoria ya no se llena |

## Los pedales del mod

<img src="docs/v11/pedais.png" alt="Portadas de los pedales del mod" width="800">

| Pedal | Ocupa el lugar de | Para qué sirve |
|---|---|---|
| **NAM A2 PRO** | 8-Bit Crush | Toca modelos NAM con EQ, **LOW CUT**, BLEND, GATE y LITE/AUTO/FULL |
| **NAM LITE** 🆕 | Ring Mod | NAM liviano: MODEL, IN GAIN y OUT GAIN. Para tener más NAM en el mismo rig |
| **Tynder** 🆕 | Anxiety OD | Overdrive de bajo con modo TIGHT o RAW y 8 presets |
| **Drop Starcz** | Panner | Baja la afinación de 1 a 12 semitonos, con ataque rápido |
| **Synth Starcz** | Smart Harm | Synth que sigue lo que tocas, con 3 bancos de sonidos |
| **BD DI V3** | Pitch Delay | Preamp de bajo estilo SansAmp, con 9 presets |
| **B Dist 7000 vX** | B Dist 7000 | Distorsión de bajo con motor nuevo y 12 presets de metal moderno |
| **Bass Big Muffin** | Tri Fuzz | Fuzz de bajo con los modos NORMAL, DRY y BASS BOOST |
| **IR STARCZ** | IR / IR (1024) | Toca el IR entero (hasta 12 s), acepta 44,1 kHz y ajusta el volumen solo |

Los pedales de fábrica que dejaron su lugar a estos son poco usados por bajistas. El Drop Tune y el Anxiety OD V2 de fábrica siguen ahí, iguales.

### Dónde encontrarlos

En el selector de pedales, encima de Amp, están los atajos **NAM A2 PRO** y **NAM LITE**, la pestaña **BASS** (pedales de bajo) y **CUSTOM IR**.

<img src="docs/v11/seletor.png" alt="Selector de pedales con NAM A2 PRO, NAM LITE, pestaña BASS y CUSTOM IR" width="480">

En la pantalla principal, **1 toque** en el pedal lo enciende o apaga y **2 toques rápidos** abren su pantalla de control.

## Qué hay de nuevo en la v11

### NAM LITE: hasta 4 NAM en el mismo rig 🆕

<img src="docs/v11/nam_lite.png" alt="Pantalla del NAM LITE" width="560">

Un NAM liviano, solo con lo esencial: **MODEL**, **IN GAIN** y **OUT GAIN**, como en el plugin TONE3000. Siempre corre en tamaño LITE con el motor SIMD, unas 5 veces más liviano que el FULL (83 µs contra 462 µs por bloque en la prueba de la MX5).

- Caben **2 NAM A2 PRO + 2 NAM LITE** en el mismo rig. Medido en la MX5 con los 4 encendidos: promedio de ~270 µs por bloque de 1 ms y **ningún bloque atrasado** (con los pedales pesados apagados; ver Limitaciones).
- El encoder físico cambia **1 modelo por clic**.
- Abajo aparece **MODELOS LISTOS** o **CARGANDO MODELOS**, como en el PRO.
- Solo los modelos A2 tienen versión LITE.

### NAM A2 PRO: LOW CUT y BLEND alineado

<img src="docs/v11/nam_pro.png" alt="Pantalla del NAM A2 PRO con LOW CUT" width="560">

> ⚠️ **MID Q pasó a ser LOW CUT.** En esta versión se sacrificó el control MID Q y se transformó en LOW CUT. Por eso el **primer arranque de la v11 tarda un poco más**: la MX5 hace una copia de la base y corrige los presets y rigs que usaban MID Q, dejando el LOW CUT apagado. Solo ocurre si venías de versiones anteriores con el NAM A2 PRO; una instalación desde cero no pasa por esto. Después, revisa el EQ de tus rigs con NAM.

- **LOW CUT** (nuevo): corta graves de 20 a 120 Hz, 12 dB por octava. En el mínimo queda **OFF**. Ocupa el lugar del antiguo MID Q; el MID ahora tiene ancho fijo (Q 0,8).
- **BLEND alineado:** muchos modelos (sobre todo de drive) invierten la fase y, al mezclar con el bajo limpio, el grave se cancelaba. Ahora la MX5 mide sola el retardo y la fase de cada modelo y alinea la señal limpia. Con BLEND al 50%, los graves de 35–90 Hz volvieron **+2 a +9 dB** en esos modelos.
- **Nombre correcto en pantalla:** el nombre viene de la posición en la lista, y MODEL se detiene en el último modelo en vez de dar la vuelta.
- **Sin preset por modelo:** MODEL elige el modelo por el nombre. Cada NAM tiene un preset **+DEFAULT** neutro para empezar.
- **Cambio más rápido:** motor SIMD de TONE3000 en LITE y reserva de modelos lista en segundos.
- **`.nam` de 44,1 o 96 kHz** ahora suenan en la afinación correcta (conversión a 48 kHz solo cuando hace falta).
- **Calibración dBu:** si el `.nam` trae los niveles de calibración, la MX5 los usa. El modelo de TONE3000 suena como sonaba allí, sin ajustar mucho.

### Tynder 🆕

<img src="docs/v11/tynder.png" alt="Pantalla del Tynder" width="560">

Overdrive de bajo con **DRIVE**, **TONE** y **LEVEL**, y **MODE** TIGHT (pasa bajos, grave firme) o RAW (pasa altos, más ataque). Trae 8 presets (TY 01 Iron Tight … TY 08 Black Tar).

### Drop Starcz nuevo

Motor rehecho para notas muy graves. Medido en la MX5, de Down 1 a Down 5:
- **afinación firme:** error de hasta 1,3 cent (Down 1 a 4), sin que la nota "nade";
- **ataque:** 9 de cada 10 notas salen en hasta ~14 ms, contra ~20 ms en el Drop Tune de fábrica;
- **agudos:** −2,5 dB en 6–12 kHz, contra −9,8 dB en fábrica.

### Afinador con 2 modos: NORMAL y BASS

<img src="docs/v11/afinador.png" alt="Afinador con la tecla BASS" width="560">

El afinador de la v11 tiene **dos modos**, que se eligen con la tecla en la propia pantalla del afinador:

- **NORMAL**: el afinador de fábrica de la MX5, igual al de la 2.7. Sirve para guitarra y bajo de 4 cuerdas.
- **BASS**: lee el **La grave (A0)** del bajo de 5 cuerdas, que el afinador de fábrica no muestra. Lee desde A0 hacia arriba con nota, octava y cents (medido: 0,0 cent de error en A0, B0, D1, E1, A1, D2 y G2).

Para volver al afinador de fábrica, pon la tecla en **NORMAL**.

### Escenario: ON PRESS, RIG HOLD, EXP/BPM y medidores

<img src="docs/v11/in.png" alt="Pantalla IN con I/O METER, EXP/BPM, ON PRESS y RIG HOLD" width="560">

Los cuatro botones están en la pantalla **IN** (2 toques en el bloque IN):
- **ON PRESS** (OFF / FS1-2 / ALL): el footswitch actúa **al pisar**, no al soltar. Mantener 0,7 s deshace el toque y abre el menú del FS1, el Looper (FS2) o el afinador (FS3). *Experimental.*
- **RIG HOLD**: protege contra roces. Un toque corto (menos de 150 ms) no cambia el rig. Mantener **FS2 1 s** abre el Looper y **FS3 1 s** abre el afinador, sin cambiar de rig.
- **EXP / BPM** (OFF / ON / TAP): muestra en la cabecera qué pedal de expresión está activo (**A** amarillo, **B** rojo), el BPM con el pulso del tempo y, en TAP, acepta toques en pantalla para marcar el tempo.
- **I/O METER**: medidores de entrada y salida junto a los conectores IN y OUT del rig.

> 💬 **Pedidos de la comunidad:** la letra **A/B** en la cabecera, que cambia al pisar el clic del pedal de expresión, el **BPM en pantalla** y el **TAP tempo en pantalla** fueron pedidos de usuarios en los comentarios de YouTube. ¡Gracias a todos!

### Pantallas nuevas

Portadas propias para todos los pedales, del mismo tamaño y con el nombre legible. Pantallas nuevas de inicio, actualización y apagado.

<img src="docs/v11/abertura.png" alt="Inicio de la v11" width="380"> <img src="docs/v11/desliga.jpg" alt="Pantalla SYSTEM OFF" width="380">

### Más seguro

- **Memoria interna protegida:** antes de cada cambio en la base, la MX5 guarda como máximo 1 copia por tipo, solo copia si hay espacio libre y borra copias vacías o repetidas. Varios Factory Reset seguidos ya no llenan la memoria.
- Idiomas **PT, ES y FR** rehechos y verificados.

## Los pedales de la v10 siguen

**Synth Starcz**, **BD DI V3**, **B Dist 7000 vX**, **Bass Big Muffin** e **IR STARCZ** funcionan como en la v10. Detalles en el [manual](instalador/payload/files/usr/Evil/Scripts/MX5_VENENO_MANUAL_EN.txt).

**Cómo poner modelos NAM:** en Global Settings, abre **USB Transfer**, copia los `.nam` a la carpeta `NAM` del disco de la MX5 y toca **Sync**. La MX5 numera los archivos nuevos (`NNN - nombre`) y la app se reinicia sola una vez. No es un cuelgue: no apagues.

## Página 4 de Global Settings

<img src="docs/v11/pagina4.png" alt="Página 4 de Global Settings" width="560">

Espacio interno y papelera, **EQUAL VOLUME** (mismo nivel entre modelos), **CALIBRATE DBU** (usa la calibración del `.nam`), modelos NAM listos e IRs que faltan, uso total y de cada núcleo (pantalla, audio, NAM, IR/reserva), temperatura, tiempo encendido, tensión de la fuente, cómo entrar en recuperación e **idioma** (EN, PT, ES, FR).

## Comparaciones

### NAM: mismo sonido que el oficial, más rápido

![NAM en la MX5 VENENO v11: diferencia con el NAM oficial y tiempo por bloque](docs/v11/nam_igual_es.png)

En cada arranque la MX5 prueba sus motores contra el NAM oficial (NeuralAmpModelerCore) con el mismo modelo y usa el más rápido que da el mismo resultado. En la v11 el **LITE** usa el motor **SIMD** de TONE3000 y el **FULL** el MLA. La diferencia queda 123–126 dB bajo el pico, solo redondeo: el mismo sonido, con 28% (LITE) y 37% (FULL) menos proceso que el motor oficial.

### IR entero

![IR largo: lo que tocaba la MX5 y lo que toca el mod](docs/v10/ir_es.png)

### Grabación por USB (probada)
Probado en la v11 el 13/12/2026: la MX5 graba en el PC por USB con normalidad, con el looper y el NAM sonando.
- Usa **Line 1/2 (HeadRush MX5)**: 44,1 kHz, estéreo, 24 bits. Es el sonido del rig ya procesado.
- 30 segundos grabados sin huecos, cortes ni muestras perdidas.
- La Line 3/4 trae solo ruido bajo, sin el sonido del rig. Para grabar el rig, usa la Line 1/2.
- En Windows, usa el driver de HeadRush y elige la MX5 como entrada en tu programa de grabación. Activa el **USB Audio** en la MX5 antes de abrir el programa.
- Pueden aparecer uno o dos clics en el primer segundo, al empezar la grabación; después el sonido queda limpio.
- Con el USB Audio activado, MX-Edit no se comunica con la MX5. Desactiva el USB Audio para usar el editor.

## MX-Edit (editor en el PC)

El paquete trae el **MX-Edit portátil**, que no necesita instalación. Reconoce la v11 y muestra los nombres, las portadas y los controles de los pedales del mod. Conecta la MX5 por USB con el **USB Audio apagado** y abre `MX-Edit.exe`. Fork del [MX-Edit de TicT4x](https://github.com/TicT4x/MX-Edit) (MIT): [pagueobaixista-afk/MX-Edit](https://github.com/pagueobaixista-afk/MX-Edit).

## Limitaciones conocidas

- **ON PRESS** manteniendo el pedal es experimental: el rig cambia y vuelve antes de abrir el menú.
- **Límite del procesador:** con los 4 NAM encendidos, los pedales pesados (**Synth Starcz**, **Drop Starcz** y **BD DI V3**) hacen que el sonido se entrecorte o distorsione. Probado en la MX5: con todos los pedales del mod encendidos caben **3 NAM** (1 NAM A2 PRO en FULL + 2 NAM LITE); el cuarto NAM satura el procesador. Para usar los 4 NAM, deja esos pedales pesados apagados.
- El USB Audio en Windows necesita el driver de HeadRush.
- Por encima de 150 modelos NAM la MX5 no se cuelga, pero parte de los modelos no queda lista para el cambio instantáneo.

## No lo intentes en casa 🎮

<img src="docs/v11/limite_2lite.png" alt="Rig al límite: todos los pedales del mod encendidos, 3 NAM y solo el segundo NAM A2 PRO apagado" width="560">

Este es el rig al límite: todos los pedales del mod encendidos, con 1 NAM A2 PRO en FULL y 2 NAM LITE sonando. Solo el segundo NAM A2 PRO está apagado. Si armas este rig y enciendes ese NAM, el procesador se satura y tu bajo se convierte en música de videojuego averiado. Es broma, no lo intentes en casa (y mucho menos en el show).

## Fuentes y créditos

- [lolgab/headrush-nam-mod](https://github.com/lolgab/headrush-nam-mod): el mod de NAM para HeadRush en el que se basa (GPLv3).
- [tone-3000/nam-a2-engine](https://github.com/tone-3000/nam-a2-engine) (antes tone-3000/embedded): motores A2 Lite/Full y SIMD (MIT).
- [sdatkinson/NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore): implementación de referencia de NAM (MIT).
- [HiFi-LoFi/FFTConvolver](https://github.com/HiFi-LoFi/FFTConvolver): convolución usada en el IR largo (MIT).
- MX5 Bridge 0.7 y MX-Edit, de [TicT4x](https://github.com/TicT4x/MX-Edit): acceso a la MX5 por USB y editor en el PC (MIT).
- En las primeras versiones: [SiulGalvan/Headrush-Forge-Patcher](https://github.com/SiulGalvan/Headrush-Forge-Patcher) (GPLv3) e [iosumurillo/GIGBOARD_NAM_AMP_PNG](https://github.com/iosumurillo/GIGBOARD_NAM_AMP_PNG) (GPLv3).

HeadRush y MX5 son marcas de inMusic. Los nombres de pedales citados son solo referencia de estilo. Este proyecto no tiene relación con el fabricante.

## Licencia

GPLv3, como derivado de headrush-nam-mod. Ver `LICENSE`. Estudia e inspírate con crédito al autor; no copies de forma abusiva ([AVISO_IA.md](AVISO_IA.md)).

## Apoya el proyecto

Este mod se hace en el tiempo libre y se prueba de verdad en ensayo y escenario, con ayuda de una IA paga. Cada versión lleva muchas horas y mucho dinero en uso de IA. Si el mod te ayudó, cualquier monto ayuda.

| Red | Monedas | Dirección |
|---|---|---|
| **EVM**: Ethereum, BNB Smart Chain, Base, Arbitrum One, Optimism, Polygon PoS, Avalanche C-Chain | ETH, BNB, POL, AVAX, USDC, USDT | `0x1770c92B3B7fD682d0Df14eAbd862C3af42eA063` |
| **Solana** | SOL, USDC, USDT (SPL) | `4mgzTVfnSBbGwgm6JbHr3BuES8hZT8YWZDN3J5DJNNim` |

Revisa la red antes de enviar: una moneda enviada por la red equivocada se puede perder. Exploradores: [Etherscan](https://etherscan.io/address/0x1770c92B3B7fD682d0Df14eAbd862C3af42eA063) · [Solscan](https://solscan.io/account/4mgzTVfnSBbGwgm6JbHr3BuES8hZT8YWZDN3J5DJNNim)

¡Gracias! 🤘
