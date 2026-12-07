<!-- MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Ver AVISO_IA.md. -->
# MX5 VENENO v10 — HeadRush MX5 con NAM, pedales nuevos y pantalla propia

[English](README.md) | [Português](README.pt-BR.md) | **Español**

**Sirve para bajo y para guitarra.** Lo hizo un bajista, pensando primero en el bajo. Pero el NAM A2 PRO toca cualquier modelo `.nam`, de bajo o de guitarra, y todo lo demás de la MX5 sigue igual.

Firmware modificado para la **HeadRush MX5 (2.7)**. Toca modelos **NAM (Neural Amp Modeler)**, incluidos los **A2** completos, y trae pedales nuevos, una pantalla de control propia y varias correcciones para tocar en vivo.

<img src="docs/v10/rig.png" alt="Rig en la MX5 con NAM A2 PRO, Drop Starcz, Synth Starcz, BD DI V3, B Dist 7000 vX, Bass Big Muffin e IR STARCZ" width="640">

*La pantalla de la MX5 en la v10, con todos los pedales del mod en el mismo rig.*

> 💚 **Apoya el proyecto.** Cada versión lleva muchas horas de pruebas y cuesta mucho en uso de IA. Si el mod te ayudó, mira las [carteras al final de la página](#apoya-el-proyecto).

> **Aviso.** Firmware no oficial, sin relación con HeadRush/inMusic. Grabar firmware modificado es bajo tu propio riesgo y puede anular la garantía. Para volver al original, graba el actualizador oficial 2.7. Si la MX5 no enciende, mantén los footswitches 1+2 al encender y graba el actualizador oficial (2+3 borra los rigs).

## 🎬 Cómo instalar y usar (video)

[<img src="https://i.ytimg.com/vi/OqAevjbUEBo/hqdefault.jpg" alt="Video: cómo instalar y usar MX5 VENENO v10" width="480">](https://youtu.be/OqAevjbUEBo)

[Ver en YouTube](https://youtu.be/OqAevjbUEBo): instalación completa y cómo usar los pedales (en portugués).

## Descargar

Ve a **[Releases](../../releases/latest)** y descarga **`MX5_VENENO_v10.zip`**. Solo queda para descargar la versión más nueva.

El zip trae solo lo que es del proyecto: el **instalador**, el **MX-Edit** y los manuales. Ningún archivo de HeadRush va en el paquete.

1. Extrae todo el zip en una carpeta.
2. Haz doble clic en **`Instalar_MX5_VENENO_v10.exe`**. Descarga el actualizador **oficial** HeadRush MX5 2.7 del sitio de inMusic y arma la v10 en tu PC (1 a 3 minutos). Si Windows avisa, haz clic en *Más información* → *Ejecutar de todas formas*.
3. Aparecen tres cosas junto al instalador:
   - **`1_INSTALAR_MX5_VENENO_v10`**: el firmware listo para grabar;
   - **`2_RESTAURAR_ORIGINAL_2.7`**: el actualizador oficial, para volver al original cuando quieras;
   - **`MX-Edit\arte`**: las portadas de los pedales para el editor.
4. Cierra Wave Link, DAW, MX-Edit y otros programas de audio. En la MX5: **Global Settings → … → Firmware Update**. Espera a que la pantalla de actualización aparezca completa.
5. Abre `FirmwareUpdater.exe` de la carpeta `1_INSTALAR_MX5_VENENO_v10` y haz clic en **Instalar MX5 VENENO v10**. No desconectes hasta que termine.

Tus rigs y modelos NAM siguen en la MX5 después de la instalación.

## ¿Sirve para guitarra?

**Sí.** El NAM A2 PRO toca cualquier modelo `.nam` (ampli, pedal o ampli + caja), de bajo o de guitarra. Los amplis, cajas, efectos y rigs de fábrica siguen iguales. Los pedales pensados para bajo (Drop Starcz, Synth Starcz, BD DI V3, B Dist 7000 vX, Bass Big Muffin) quedan juntos en la pestaña **BASS**. Quien toca guitarra puede simplemente no usarlos.

## Qué trae la v10

| Pedal | Ocupa el lugar de | Para qué sirve |
|---|---|---|
| **NAM A2 PRO** | 8-Bit Crush | Toca modelos NAM, con EQ, BLEND y GATE |
| **Drop Starcz** | Panner | Baja la afinación de 1 a 12 semitonos, con ataque rápido |
| **Synth Starcz** | Smart Harm | Synth que sigue lo que tocas, con 3 bancos de sonidos |
| **BD DI V3** | Pitch Delay | Previo de bajo estilo SansAmp, con 9 presets |
| **B Dist 7000 vX** | B Dist 7000 | Distorsión de bajo con motor nuevo y 12 presets de metal moderno |
| **Bass Big Muffin** | Tri Fuzz | Fuzz de bajo con los modos NORMAL, DRY y BASS BOOST |
| **IR STARCZ** | IR / IR (1024) | Toca el IR entero (hasta 12 s), acepta 44,1 kHz y ajusta el volumen solo |

Los pedales de fábrica que cedieron su lugar los usan poco los bajistas. El Drop Tune de fábrica sigue ahí, igual.

### Dónde encontrarlos

En el selector de pedales, encima de Amp, están el atajo **NAM A2 PRO**, la pestaña **BASS** (que abre la lista de pedales de bajo) y el **CUSTOM IR**.

<img src="docs/v10/seletor_bass.png" alt="Selector de pedales con NAM A2 PRO, pestaña BASS y CUSTOM IR" width="480">

### Encender, apagar y editar

En la pantalla principal, **1 toque** en el pedal lo enciende o lo apaga y **2 toques rápidos** abren la pantalla de control. En la v10 el IR también funciona así.

## Los pedales, uno por uno

### NAM A2 PRO

<img src="docs/v10/nam.png" alt="Pantalla del NAM A2 PRO" width="560">

| En la pantalla | Qué hace |
|---|---|
| **MODEL NAM** | Elige el modelo (`<` y `>`). Muestra el nombre, el número y el tipo (A2 FULL/LITE, tasa). |
| **LITE / AUTO / FULL** | Tamaño del modelo. **FULL** suena igual que el NAM oficial. **LITE** pesa menos. **AUTO** elige solo. |
| **INPUT / OUTPUT** | Ganancia que entra al modelo y volumen que sale. |
| **BLEND** | Mezcla el bajo limpio con el NAM. 100% = solo NAM. |
| **GATE** | Corta el ruido cuando no tocas. Por defecto −60 dB. En el mínimo queda apagado. |
| **BASS / MID / MID FREQ / MID Q / TREBLE** | EQ del NAM. **PRE** o **POST** elige si va antes o después del modelo. |

Abajo, la pantalla muestra cuántos modelos tienes y el **límite seguro (150)**. Después de encender, muestra en amarillo **CARGANDO MODELOS: N/68 (~X S)** mientras la MX5 prepara los modelos para que el cambio sea instantáneo, y en verde **MODELOS LISTOS** cuando termina (~25 s con 68 modelos). Cambiar antes funciona, solo tarda un instante más.

**Cómo poner modelos:** en Global Settings, abre **USB Transfer**, copia los `.nam` a la carpeta `NAM` del drive de la MX5 y toca **Sync**. La MX5 numera los archivos nuevos (`NNN - nombre`), crea los presets y la app se reinicia sola una vez. No es un bloqueo: no apagues.

Se pueden usar **dos NAM en el mismo rig**, cada uno con un modelo.

### Drop Starcz

<img src="docs/v10/drop.png" alt="Pantalla del Drop Starcz" width="560">

| En la pantalla | Qué hace |
|---|---|
| **DROP** | Cuánto baja: de −1 a −12 semitonos (−12 = una octava). |
| **TIMBRE** | 0% = crudo, 50% = neutro, 100% = más medios y cuerpo. |
| **LEVEL** | Volumen, de −12 a +12 dB. |
| **TCHUG** | Realza la púa apagada con la palma: ataque más fuerte, cola más seca. 0% = apagado. |
| **TIGHT** | Corta el grave suelto para que el riff quede firme. |

En la v10 se rehicieron los empalmes para notas muy graves (drop A en el bajo de 5 cuerdas), y el retraso ya no crece en drops grandes.

### Synth Starcz

<img src="docs/v10/synth.png" alt="Pantalla del Synth Starcz" width="560">

Synth de bajo que sigue lo que tocas, con 3 bancos de sonidos (**CLASSIC**, **DUBSTEP** y **STARCZ**) y presets listos. **EFFECT** y **DIRECT** hacen la mezcla entre el synth y el bajo limpio, y **SENS** ajusta la sensibilidad a tu forma de tocar (MIN, BAJA, MED, ALTA).

### BD DI V3

<img src="docs/v10/bddi.png" alt="Pantalla del BD DI V3" width="560">

Previo de bajo estilo SansAmp: LEVEL, BLEND, TREBLE, PRESENCE, DRIVE, BASS, MID, MID SHIFT (500 Hz / 1 kHz), BASS SHIFT (40 / 80 Hz) y 6 **VOICINGS**. Viene con 9 presets.

### B Dist 7000 vX

<img src="docs/v10/bdist.png" alt="Pantalla del B Dist 7000 vX" width="560">

Distorsión de bajo con motor nuevo: DRIVE, BLEND, LEVEL, MASTER, EQ de 6 bandas, **ATTACK** (CUT / FLAT / BOOST) y **GRUNT** (LOW / FLAT / HIGH). Viene con 12 presets de metal moderno ("vX 01" a "vX 12").

### Bass Big Muffin

<img src="docs/v10/bigmuff.png" alt="Pantalla del Bass Big Muffin" width="560">

SUSTAIN, TONE y VOLUME. El **MODE** (NORMAL, DRY, BASS BOOST) está en la pantalla del pedal y vale para todos los rigs. El DRY mezcla todo el sonido limpio con el fuzz, como en el pedal de verdad.

### IR STARCZ

<img src="docs/v10/ir.png" alt="Pantalla del IR STARCZ" width="560">

De fábrica, la MX5 usa solo el comienzo del archivo de IR (43 ms) y tira el resto. En la v10 **suena el IR entero (hasta 12 s)**, funcionan archivos de **44,1 kHz** y el **volumen se ajusta solo**.

![IR largo: lo que tocaba la MX5 y lo que toca la v10](docs/v10/ir_es.png)

## Página 4 de Global Settings

<img src="docs/v10/pagina4.png" alt="Página 4 de Global Settings" width="560">

Todo lo del mod en un solo lugar:
- espacio interno y papelera, con botón para vaciarla;
- **EQUAL VOLUME**: mismo volumen entre los modelos NAM (usa el volumen grabado en cada `.nam`);
- cuántos modelos NAM están listos y cuántos IR usan tus rigs pero ya no existen;
- aviso y botón para volver a encender el motor NAM si la protección contra bloqueos lo apaga;
- uso de cada núcleo del procesador, temperatura, tiempo encendido y tensión de la fuente;
- **idioma**: EN, PT, ES o FR. Los términos técnicos que todo músico usa quedan en inglés.

## Comparaciones

### NAM: igual al oficial

![NAM A2 en la MX5: diferencia con el NAM oficial y tiempo de procesamiento](docs/nam-a2-v8.png)

**A la izquierda:** cuánto difiere el sonido del NAM oficial, con el mismo modelo y el mismo DI. En **FULL** la diferencia es solo redondeo de punto flotante: es el mismo sonido. **A la derecha:** cuánto de cada bloque de 1 ms de audio ocupa el NAM. El motor del NAM es el mismo desde la v8.

### Cambio de modelo sin hueco en el sonido

Los modelos quedan listos en la memoria antes de que los necesites. En la v8 el sonido desaparecía por más de 1 segundo. En la v10 el volumen baja y vuelve en ~25 ms, sin silencio y sin chasquido.

![Cambio de modelo: v8 vs v10](docs/v10/troca_es.png)

### Drop Starcz × Drop Tune de fábrica

Mismo riff de bajo, 4 semitonos abajo. Con el Drop Tune de fábrica, la mitad de las notas sale con hasta **12 ms** de retraso. Con el Drop Starcz de la v10, con hasta **~3 ms**. En las notas más lentas la diferencia también es grande: 9 de cada 10 notas salen en 58 ms en la fábrica y en 30 ms en el Drop Starcz.

![Retraso del ataque: drop de fábrica vs Drop Starcz](docs/v10/drop_es.png)

*Fábrica: medido en la MX5. v10: el código del Drop Starcz ejecutado en el PC con el mismo audio. El número antiguo de 2,5 ms era de una versión de prueba, antes de las correcciones contra los chasquidos en las notas graves.*

### Gate del NAM: por qué −60 dB

Con −40 dB (el valor antiguo), el gate cortaba un cuarto de la nota. Con **−60 dB** la nota queda casi entera (95%) y el ruido en reposo baja a −95 dBFS, prácticamente silencio.

![Gate del NAM: sonido mantenido y ruido](docs/v10/gate_es.png)

### Cuánto procesador usa cada pedal

La MX5 tiene 4 núcleos. De fábrica casi todo corre en uno solo. En el mod, el NAM tiene un núcleo solo para él, el Synth corre en el núcleo del audio y el último núcleo prepara los modelos y calcula la cola del IR.
![Uso del procesador por pedal](docs/v10/cpu_es.png)

## Otras correcciones de la v10

- **Sin chasquido** al encender y apagar los pedales del mod (NAM, Drop, Synth, B Dist, Big Muffin) y el IR, ni al cambiar de modelo NAM.
- **"¿Restaurar el último estado?"** (cuando la MX5 no se apagó bien) se responde **SÍ** solo en ~3 s. Para desactivarlo, crea `NAM/auto_sim_off.txt` en el drive. No funciona con el USB Audio activado.
- **Botón de apagado:** si la app se bloquea al cerrar, la MX5 se apaga igual. Antes podía volver a encender sola o solo apagar la pantalla.
- Los nombres del mod aparecen también en el footswitch y en Hardware Assign.

<img src="docs/v10/abertura_v10.png" alt="Pantalla de inicio de la v10" width="300">

## MX-Edit (editor en el PC)

El paquete trae el **MX-Edit portátil**, que no necesita instalación. Reconoce la v10 y muestra los nombres, las portadas y los controles de los pedales del mod. Conecta la MX5 por USB con el **USB Audio apagado** y abre `MX-Edit.exe`. Fork del [MX-Edit de TicT4x](https://github.com/TicT4x/MX-Edit) (MIT): [pagueobaixista-afk/MX-Edit](https://github.com/pagueobaixista-afk/MX-Edit).

## Limitaciones conocidas

- El USB Audio en Windows necesita el driver de HeadRush.
- El SÍ automático de "Restaurar" no funciona con el USB Audio activado.
- Por encima de 150 modelos NAM la MX5 no se bloquea, pero parte de los modelos no queda lista para el cambio instantáneo.

## Fuentes y créditos

- [lolgab/headrush-nam-mod](https://github.com/lolgab/headrush-nam-mod): el mod de NAM para HeadRush en el que se basa este (GPLv3).
- [tone-3000/embedded](https://github.com/tone-3000/embedded): motores A2 Lite/Full (MIT).
- [sdatkinson/NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore): implementación de referencia del NAM (MIT).
- [HiFi-LoFi/FFTConvolver](https://github.com/HiFi-LoFi/FFTConvolver): convolución usada en el IR largo (MIT).
- MX5 Bridge 0.7 y MX-Edit, de [TicT4x](https://github.com/TicT4x/MX-Edit): acceso a la MX5 por USB y editor en el PC (MIT).
- En las primeras versiones: [SiulGalvan/Headrush-Forge-Patcher](https://github.com/SiulGalvan/Headrush-Forge-Patcher) (GPLv3), que juntó NAM y Bridge en una sola imagen, y [iosumurillo/GIGBOARD_NAM_AMP_PNG](https://github.com/iosumurillo/GIGBOARD_NAM_AMP_PNG) (GPLv3), que mostró cómo cambiar las imágenes de los pedales en la pantalla.

El código de la v10 está en este repositorio: `motor/` (motor y pedales; `motor/v10` tiene el código completo del hook), `firmware/v92/` (pantallas y armado del firmware) e `instalador/` (instalador y generación del paquete).

HeadRush y MX5 son marcas de inMusic. Los nombres de pedales citados son solo referencia de estilo. Este proyecto no tiene relación con el fabricante.

## Licencia

GPLv3, como derivado de headrush-nam-mod. Mira `LICENSE`. Estudia e inspírate dando crédito al autor; no copies de forma abusiva ([AVISO_IA.md](AVISO_IA.md)).

## Apoya el proyecto

Este mod se hace en el tiempo libre y se prueba de verdad en ensayo y escenario, con la ayuda de una IA de pago. Cada versión lleva muchas horas y mucho dinero en uso de IA. Si el mod te ayudó, cualquier valor ayuda.

| Red | Monedas | Dirección |
|---|---|---|
| **EVM**: Ethereum, BNB Smart Chain, Base, Arbitrum One, Optimism, Polygon PoS, Avalanche C-Chain | ETH, BNB, POL, AVAX, USDC, USDT | `0x1770c92B3B7fD682d0Df14eAbd862C3af42eA063` |
| **Solana** | SOL, USDC, USDT (SPL) | `4mgzTVfnSBbGwgm6JbHr3BuES8hZT8YWZDN3J5DJNNim` |

Confirma la red antes de enviar: una moneda enviada por la red equivocada puede perderse. Exploradores: [Etherscan](https://etherscan.io/address/0x1770c92B3B7fD682d0Df14eAbd862C3af42eA063) · [Solscan](https://solscan.io/account/4mgzTVfnSBbGwgm6JbHr3BuES8hZT8YWZDN3J5DJNNim)

¡Gracias! 🤘
