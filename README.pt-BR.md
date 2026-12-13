<!-- MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Ver AVISO_IA.md. -->
# MX5 VENENO v11 — HeadRush MX5 com 4 NAM, pedais novos e tela própria

[English](README.md) | **Português** | [Español](README.es.md)

**Serve para baixo e para guitarra.** Foi feito por um baixista, pensando primeiro no baixo. Mas o NAM toca qualquer modelo `.nam`, de baixo ou de guitarra, e todo o resto da MX5 continua igual.

Firmware modificado para a **HeadRush MX5 (2.7)**. Ele toca modelos **NAM (Neural Amp Modeler)**, até **4 ao mesmo tempo**, e traz pedais novos, telas próprias, um afinador que lê o Lá grave e várias correções para tocar ao vivo.

<img src="docs/v11/rig.png" alt="Rig na MX5 com Tynder, Drop Starcz, Synth Starcz, B Dist 7000 vX, Bass Big Muffin, 2 NAM A2 PRO, 2 NAM LITE, BD DI V3 e IR STARCZ" width="640">

*Um rig da v11 com os 10 pedais do mod: 2 NAM A2 PRO e 2 NAM LITE tocando juntos.*

> 💚 **Apoie o projeto.** Cada versão leva muitas horas de teste e custa caro em uso de IA. Se o mod te ajudou, veja as [carteiras no fim da página](#apoie-o-projeto).

> **Aviso.** Firmware não oficial, sem ligação com a HeadRush/inMusic. Gravar firmware modificado é por sua conta e risco e pode anular a garantia. Para voltar ao original, grave o atualizador oficial 2.7. Se a MX5 não ligar, segure os footswitches 1+2 ao ligar e grave o atualizador oficial (2+3 apaga os rigs).

## Baixar

Vá em **[Releases](../../releases/latest)** e baixe **`MX5_VENENO_v11.zip`**. A v10 continua disponível em Releases para quem preferir.

O zip traz só o que é do projeto: o **instalador**, o **MX-Edit** e os manuais. Nenhum arquivo da HeadRush vai no pacote.

1. Extraia o zip inteiro numa pasta.
2. Dê dois cliques em **`Instalar_MX5_VENENO_v11.exe`**. Ele baixa o atualizador **oficial** HeadRush MX5 2.7 do site da inMusic e monta a v11 no seu PC (1 a 3 minutos). Se o Windows avisar, clique em *Mais informações* → *Executar assim mesmo*.
3. Aparecem ao lado do instalador:
   - **`1_INSTALAR_MX5_VENENO_v11`**: o firmware pronto para gravar;
   - **`2_RESTAURAR_ORIGINAL_2.7`**: o atualizador oficial, para voltar ao original quando quiser;
   - **`MX-Edit\arte`**: as capas dos pedais para o editor.
4. Feche Wave Link, DAW, MX-Edit e outros programas de áudio. Na MX5: **Global Settings → … → Firmware Update**. Espere a tela de atualização aparecer inteira.
5. Abra `FirmwareUpdater.exe` da pasta `1_INSTALAR_MX5_VENENO_v11` e clique em **Instalar MX5 VENENO v11**. Não desconecte até terminar.

Seus rigs e modelos NAM continuam na MX5 depois da instalação. Quem vem da v10 pode gravar a v11 por cima.

> **Atenção, quem vem da v10:** os presets automáticos "NNN - nome" do NAM deixam de existir (o MODEL escolhe pelo nome) e o antigo MID Q virou LOW CUT (desligado nos seus presets e rigs antigos). A primeira partida demora um pouco mais por isso; a MX5 faz uma cópia do banco antes de mudar qualquer coisa. Mesmo assim, guarde um backup seu antes de atualizar.

## MX5 2.7 original × MX5 VENENO v11

| | **2.7 original** | **VENENO v11** |
|---|---|---|
| Modelos NAM | não tem | **até 4 por rig** (2 NAM A2 PRO + 2 NAM LITE), A2 FULL e LITE, igual ao NAM oficial |
| Troca de modelo NAM | — | sem silêncio e sem estalo (~25 ms), modelos já prontos na memória |
| Arquivos `.nam` de 44,1 / 96 kHz | — | convertidos para 48 kHz sozinhos |
| Volume entre modelos | — | calibração dBu do `.nam` + EQUAL VOLUME |
| Pedais de baixo | poucos | **Tynder, Drop Starcz, Synth Starcz, BD DI V3, B Dist 7000 vX, Bass Big Muffin** |
| Drop Tune | ataque lento, agudos abafados | **Drop Starcz**: ataque mais rápido, afinação firme até no Lá grave, agudos preservados |
| IR | só os primeiros 43 ms do arquivo, só 48 kHz | **IR inteiro (até 12 s)**, aceita 44,1 kHz, volume acertado sozinho |
| Afinador | um modo só; não mostra o Lá grave (A0) | **2 modos**: NORMAL (o de fábrica) e **BASS**, que lê do A0 com nota, oitava e cents |
| Footswitch | age ao soltar | **ON PRESS**: age ao pisar (FS1-2 ou todos) |
| Esbarrão no pedal | troca o rig | **RIG HOLD**: toque curto (< 150 ms) não troca o rig |
| Cabeçalho do rig | — | **EXP A/B e BPM** com pulso do tempo e TAP na tela |
| Medidor de entrada/saída | só na tela IN | **I/O METER** ao lado dos conectores IN e OUT |
| Processador | quase tudo em 1 núcleo | NAM com núcleos próprios; uso de cada núcleo e temperatura na Página 4 |
| Telas | capas de fábrica | **capas próprias para todos os pedais**, abertura, atualização e tela de desligar novas |
| Idioma | inglês | EN, **PT**, ES e FR |
| Desligar | podia religar sozinha ou só apagar a tela | desliga sempre, com tela **SYSTEM OFF** |
| Memória interna | — | cópias de segurança do banco limitadas: a memória não lota mais |

## Os pedais do mod

<img src="docs/v11/pedais.png" alt="Capas dos pedais do mod" width="800">

| Pedal | Fica no lugar de | Para que serve |
|---|---|---|
| **NAM A2 PRO** | 8-Bit Crush | Toca modelos NAM com EQ, **LOW CUT**, BLEND, GATE e LITE/AUTO/FULL |
| **NAM LITE** 🆕 | Ring Mod | NAM leve: MODEL, IN GAIN e OUT GAIN. Para ter mais NAM no mesmo rig |
| **Tynder** 🆕 | Anxiety OD | Overdrive de baixo com modo TIGHT ou RAW e 8 presets |
| **Drop Starcz** | Panner | Abaixa a afinação de 1 a 12 semitons, com ataque rápido |
| **Synth Starcz** | Smart Harm | Synth que segue o que você toca, com 3 bancos de sons |
| **BD DI V3** | Pitch Delay | Pré de baixo no estilo SansAmp, com 9 presets |
| **B Dist 7000 vX** | B Dist 7000 | Distorção de baixo com motor novo e 12 presets de metal moderno |
| **Bass Big Muffin** | Tri Fuzz | Fuzz de baixo com os modos NORMAL, DRY e BASS BOOST |
| **IR STARCZ** | IR / IR (1024) | Toca o IR inteiro (até 12 s), aceita 44,1 kHz e acerta o volume sozinho |

Os pedais de fábrica que deram lugar a esses são pouco usados por baixistas. O Drop Tune e o Anxiety OD V2 de fábrica continuam lá, iguais.

### Onde achar

No seletor de pedais, acima de Amp, ficam os atalhos **NAM A2 PRO** e **NAM LITE**, a aba **BASS** (com os pedais de baixo) e o **CUSTOM IR**.

<img src="docs/v11/seletor.png" alt="Seletor de pedais com NAM A2 PRO, NAM LITE, aba BASS e CUSTOM IR" width="480">

Na tela principal, **1 toque** no pedal liga ou desliga e **2 toques rápidos** abrem a tela de controle.

## O que há de novo na v11

### NAM LITE: até 4 NAM no mesmo rig 🆕

<img src="docs/v11/nam_lite.png" alt="Tela do NAM LITE" width="560">

Um NAM leve, com só o essencial: **MODEL**, **IN GAIN** e **OUT GAIN**, como no plugin TONE3000. Ele roda sempre no tamanho LITE, com o motor SIMD, que pesa cerca de 5 vezes menos que o FULL (83 µs contra 462 µs por bloco no teste da MX5).

- Cabem **2 NAM A2 PRO + 2 NAM LITE** no mesmo rig. Medido na MX5 com os 4 ligados: média de ~270 µs por bloco de 1 ms e **nenhum bloco atrasado** (com os pedais pesados desligados; veja Limitações).
- O seletor físico troca **1 modelo por clique**.
- Embaixo aparece **MODELOS PRONTOS** ou **CARREGANDO MODELOS**, como no PRO.
- Só modelos A2 têm versão LITE.

### NAM A2 PRO: LOW CUT e BLEND alinhado

<img src="docs/v11/nam_pro.png" alt="Tela do NAM A2 PRO com LOW CUT" width="560">

> ⚠️ **MID Q virou LOW CUT.** Nesta versão o controle MID Q foi sacrificado e transformado em LOW CUT. Por isso a **primeira partida da v11 demora um pouco mais**: a MX5 faz uma cópia do banco e corrige os presets e rigs que usavam o MID Q, deixando o LOW CUT desligado. Isso só acontece para quem vinha das versões anteriores com o NAM A2 PRO; quem instala do zero não passa por isso. Depois, confira o EQ dos seus rigs com NAM.

- **LOW CUT** (novo): corta o grave de 20 a 120 Hz, 12 dB por oitava. No mínimo fica **OFF**. Ele ocupa o lugar do antigo MID Q, e o MID agora tem largura fixa (Q 0,8).
- **BLEND alinhado:** muitos modelos (principalmente de drive) invertem a fase. Ao misturar com o baixo limpo, o grave se cancelava. Agora a MX5 mede o atraso e a fase de cada modelo sozinha e alinha o som limpo. Com BLEND 50%, o grave de 35–90 Hz voltou **+2 a +9 dB** nesses modelos.
- **Nome certo na tela:** o nome do modelo vem da posição na lista, e o MODEL para no último modelo em vez de dar a volta.
- **Sem preset por modelo:** o MODEL escolhe o modelo pelo nome. Cada NAM tem um preset **+DEFAULT** neutro para começar.
- **Troca mais rápida:** motor SIMD da TONE3000 no LITE e reserva de modelos que fica pronta em segundos.
- **`.nam` de 44,1 ou 96 kHz** passam a tocar na afinação certa (conversão para 48 kHz só quando precisa).
- **Calibração dBu:** se o `.nam` traz o nível de calibração, a MX5 usa. O modelo baixado do TONE3000 soa como soou lá, sem regular muito.

### Tynder 🆕

<img src="docs/v11/tynder.png" alt="Tela do Tynder" width="560">

Overdrive de baixo com **DRIVE**, **TONE** e **LEVEL**, e o **MODE** TIGHT (passa-baixa, grave firme) ou RAW (passa-alta, mais ataque). Vem com 8 presets (TY 01 Iron Tight … TY 08 Black Tar).

### Drop Starcz novo

Motor refeito para notas muito graves. Medido na MX5 de Down 1 a Down 5:
- **afinação firme:** erro de até 1,3 cent (Down 1 a 4), sem a nota "nadar";
- **ataque:** 9 de cada 10 notas saem em até ~14 ms, contra ~20 ms no Drop Tune de fábrica;
- **agudos:** −2,5 dB em 6–12 kHz, contra −9,8 dB na fábrica.

### Afinador com 2 modos: NORMAL e BASS

<img src="docs/v11/afinador.png" alt="Afinador com a chave BASS" width="560">

O afinador da v11 tem **dois modos**, escolhidos pela chave na própria tela do afinador:

- **NORMAL**: o afinador de fábrica da MX5, igual ao da 2.7. Serve para guitarra e para baixo de 4 cordas.
- **BASS**: lê o **Lá grave (A0)** do baixo de 5 cordas, que o afinador de fábrica não mostra. Lê do A0 para cima com nota, oitava e cents (medido: 0,0 cent de erro em A0, B0, D1, E1, A1, D2 e G2).

Para voltar ao afinador de fábrica, é só pôr a chave em **NORMAL**.

### Palco: ON PRESS, RIG HOLD, EXP/BPM e medidores

<img src="docs/v11/in.png" alt="Tela IN com I/O METER, EXP/BPM, ON PRESS e RIG HOLD" width="560">

Os quatro botões ficam na tela **IN** (2 toques no bloco IN):
- **ON PRESS** (OFF / FS1-2 / ALL): o footswitch age **na hora que você pisa**, não ao soltar. Segurar 0,7 s desfaz o toque e abre o menu do FS1, o Looper (FS2) ou o afinador (FS3). *Experimental.*
- **RIG HOLD**: protege contra esbarrão. Toque curto (menos de 150 ms) não troca o rig. Segurar o **FS2 1 s** abre o Looper e o **FS3 1 s** abre o afinador, sem trocar de rig.
- **EXP / BPM** (OFF / ON / TAP): mostra no cabeçalho qual pedal de expressão está ativo (**A** amarelo, **B** vermelho), o BPM com o pulso do tempo e, em TAP, aceita toques na tela para marcar o tempo.
- **I/O METER**: medidores de entrada e saída ao lado dos conectores IN e OUT do rig.

> 💬 **Pedidos da comunidade:** a letra **A/B** no cabeçalho, que muda quando você pisa no clique do pedal de expressão, o **BPM na tela** e o **TAP tempo na tela** foram pedidos de usuários nos comentários do YouTube. Valeu, galera!

### Telas novas

Capas próprias para todos os pedais, no mesmo tamanho e com o nome legível. Abertura, tela de atualização e tela de desligar novas.

<img src="docs/v11/abertura.png" alt="Abertura da v11" width="380"> <img src="docs/v11/desliga.jpg" alt="Tela SYSTEM OFF" width="380">

### Mais seguro

- **Memória interna protegida:** antes de cada mudança no banco, a MX5 guarda no máximo 1 cópia por tipo, só copia se houver espaço livre e apaga cópias vazias ou repetidas. Factory Resets seguidos não lotam mais a memória.
- **Idiomas** PT, ES e FR refeitos e conferidos.

## Os pedais da v10 continuam

O **Synth Starcz**, o **BD DI V3**, o **B Dist 7000 vX**, o **Bass Big Muffin** e o **IR STARCZ** seguem como na v10. Detalhes de cada um no [manual](instalador/payload/files/usr/Evil/Scripts/MX5_VENENO_MANUAL_PT.txt).

**Como colocar modelos NAM:** no Global Settings, abra o **USB Transfer**, copie os `.nam` para a pasta `NAM` do drive da MX5 e toque em **Sync**. A MX5 numera os arquivos novos (`NNN - nome`) e o app reinicia sozinho uma vez. Não é travamento: não desligue.

## Página 4 do Global Settings

<img src="docs/v11/pagina4.png" alt="Página 4 do Global Settings" width="560">

Espaço interno e lixeira, **EQUAL VOLUME** (mesmo nível entre modelos), **CALIBRATE DBU** (usa a calibração do `.nam`), modelos NAM prontos e IRs que faltam, uso total e de cada núcleo (tela, áudio, NAM, IR/reserva), temperatura, tempo ligado, tensão da fonte, como entrar na recuperação e **idioma** (EN, PT, ES, FR).

## Comparações

### NAM: mesmo som do oficial, mais rápido

![NAM na MX5 VENENO v11: diferença para o NAM oficial e tempo por bloco](docs/v11/nam_igual_pt.png)

A cada partida, a MX5 testa os motores contra o NAM oficial (NeuralAmpModelerCore) com o mesmo modelo e usa o mais rápido que dá o mesmo resultado. Na v11 o **LITE** usa o motor **SIMD** da TONE3000 e o **FULL** o MLA. A diferença fica 123–126 dB abaixo do pico, só arredondamento: é o mesmo som, com 28% (LITE) e 37% (FULL) menos processamento que o motor oficial.

### IR inteiro

![IR longo: o que a MX5 tocava e o que o mod toca](docs/v10/ir_pt.png)

### Gravação pelo USB (testada)
Testado na v11 em 13/12/2026: a MX5 grava no PC pelo USB normalmente, com o loop e o NAM tocando.
- Saída usada: **Line 1/2 (HeadRush MX5)**, 44,1 kHz, estéreo, 24 bits. É o som do rig, já processado.
- Em 30 segundos de gravação não houve buraco, corte nem perda de amostras.
- A Line 3/4 traz só ruído baixo, sem o som do rig. Para gravar o rig, use a Line 1/2.
- No Windows, use o driver HeadRush e escolha a MX5 como entrada no programa de gravação. Ligue o **USB Audio** na MX5 antes de abrir o programa.
- Um ou dois estalos no primeiro segundo podem aparecer quando a gravação começa; depois o som fica limpo.
- Com o USB Audio ligado, o MX-Edit não conversa com a MX5. Desligue o USB Audio para usar o editor.

## MX-Edit (editor no PC)

O pacote traz o **MX-Edit portátil**, que não precisa instalar. Ele reconhece a v11 e mostra os nomes, as capas e os controles dos pedais do mod. Ligue a MX5 no USB com o **USB Audio desligado** e abra o `MX-Edit.exe`. Fork do [MX-Edit do TicT4x](https://github.com/TicT4x/MX-Edit) (MIT): [pagueobaixista-afk/MX-Edit](https://github.com/pagueobaixista-afk/MX-Edit).

## Limitações conhecidas

- **ON PRESS** segurando o pedal é experimental: o rig troca e volta antes de abrir o menu.
- **Limite do processador:** com os 4 NAM ligados, os pedais pesados (**Synth Starcz**, **Drop Starcz** e **BD DI V3**) fazem o som picotar ou distorcer. Testado na MX5: com todos os pedais do mod ligados, cabem **3 NAM** (1 NAM A2 PRO em FULL + 2 NAM LITE); o quarto NAM satura o processador. Para usar os 4 NAM, deixe esses pedais pesados desligados.
- O USB Audio no Windows precisa do driver da HeadRush.
- Acima de 150 modelos NAM a MX5 não trava, mas parte dos modelos não fica pronta para a troca instantânea.

## Não faça isso em casa 🎮

<img src="docs/v11/limite_2lite.png" alt="Rig no limite: todos os pedais do mod ligados, 3 NAM e só o segundo NAM A2 PRO desligado" width="560">

Este é o rig no limite: todos os pedais do mod ligados, com 1 NAM A2 PRO em FULL e 2 NAM LITE tocando. Só o segundo NAM A2 PRO está desligado. Se você montar esse rig e ligar esse NAM, o processador satura e o seu baixo vira trilha de videogame com defeito. É piada, não faça isso em casa (e muito menos no show).

## Fontes e créditos

- [lolgab/headrush-nam-mod](https://github.com/lolgab/headrush-nam-mod): o mod de NAM para HeadRush em que este se baseia (GPLv3).
- [tone-3000/nam-a2-engine](https://github.com/tone-3000/nam-a2-engine) (antigo tone-3000/embedded): motores A2 Lite/Full e SIMD (MIT).
- [sdatkinson/NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore): implementação de referência do NAM (MIT).
- [HiFi-LoFi/FFTConvolver](https://github.com/HiFi-LoFi/FFTConvolver): convolução usada no IR longo (MIT).
- MX5 Bridge 0.7 e MX-Edit, de [TicT4x](https://github.com/TicT4x/MX-Edit): acesso à MX5 pelo USB e editor no PC (MIT).
- Nas primeiras versões: [SiulGalvan/Headrush-Forge-Patcher](https://github.com/SiulGalvan/Headrush-Forge-Patcher) (GPLv3) e [iosumurillo/GIGBOARD_NAM_AMP_PNG](https://github.com/iosumurillo/GIGBOARD_NAM_AMP_PNG) (GPLv3).

HeadRush e MX5 são marcas da inMusic. Os nomes de pedais citados são só referência de estilo. Este projeto não tem ligação com o fabricante.

## Licença

GPLv3, como derivado do headrush-nam-mod. Veja `LICENSE`. Estude e se inspire com crédito ao autor; não copie de forma abusiva ([AVISO_IA.md](AVISO_IA.md)).

## Apoie o projeto

Este mod é feito no tempo livre e testado de verdade em ensaio e palco, com a ajuda de uma IA paga. Cada versão leva muitas horas e muito dinheiro em uso de IA. Se o mod te ajudou, qualquer valor ajuda.

| Rede | Moedas | Endereço |
|---|---|---|
| **EVM**: Ethereum, BNB Smart Chain, Base, Arbitrum One, Optimism, Polygon PoS, Avalanche C-Chain | ETH, BNB, POL, AVAX, USDC, USDT | `0x1770c92B3B7fD682d0Df14eAbd862C3af42eA063` |
| **Solana** | SOL, USDC, USDT (SPL) | `4mgzTVfnSBbGwgm6JbHr3BuES8hZT8YWZDN3J5DJNNim` |

Confira a rede antes de enviar: moeda mandada na rede errada pode se perder. Exploradores: [Etherscan](https://etherscan.io/address/0x1770c92B3B7fD682d0Df14eAbd862C3af42eA063) · [Solscan](https://solscan.io/account/4mgzTVfnSBbGwgm6JbHr3BuES8hZT8YWZDN3J5DJNNim)

Obrigado! 🤘
