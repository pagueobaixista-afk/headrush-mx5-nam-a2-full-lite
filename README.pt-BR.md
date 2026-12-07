<!-- MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Ver AVISO_IA.md. -->
# MX5 VENENO v10 — HeadRush MX5 com NAM, pedais novos e tela própria

[English](README.md) | **Português** | [Español](README.es.md)

**Serve para baixo e para guitarra.** Foi feito por um baixista, pensando primeiro no baixo. Mas o NAM A2 PRO toca qualquer modelo `.nam`, de baixo ou de guitarra, e todo o resto da MX5 continua igual.

Firmware modificado para a **HeadRush MX5 (2.7)**. Ele toca modelos **NAM (Neural Amp Modeler)**, inclusive os **A2** completos, e traz pedais novos, uma tela de controle própria e várias correções para tocar ao vivo.

<img src="docs/v10/rig.png" alt="Rig na MX5 com NAM A2 PRO, Drop Starcz, Synth Starcz, BD DI V3, B Dist 7000 vX, Bass Big Muffin e IR STARCZ" width="640">

*A tela da MX5 na v10, com todos os pedais do mod no mesmo rig.*

> 💚 **Apoie o projeto.** Cada versão leva muitas horas de teste e custa caro em uso de IA. Se o mod te ajudou, veja as [carteiras no fim da página](#apoie-o-projeto).

> **Aviso.** Firmware não oficial, sem ligação com a HeadRush/inMusic. Gravar firmware modificado é por sua conta e risco e pode anular a garantia. Para voltar ao original, grave o atualizador oficial 2.7. Se a MX5 não ligar, segure os footswitches 1+2 ao ligar e grave o atualizador oficial (2+3 apaga os rigs).

## 🎬 Como instalar e usar (vídeo)

[<img src="https://i.ytimg.com/vi/OqAevjbUEBo/hqdefault.jpg" alt="Vídeo: como instalar e usar o MX5 VENENO v10" width="480">](https://youtu.be/OqAevjbUEBo)

[Assistir no YouTube](https://youtu.be/OqAevjbUEBo): instalação completa e como usar os pedais.

## Baixar

Vá em **[Releases](../../releases/latest)** e baixe **`MX5_VENENO_v10.zip`**. Só a versão mais nova fica para download.

O zip traz só o que é do projeto: o **instalador**, o **MX-Edit** e os manuais. Nenhum arquivo da HeadRush vai no pacote.

1. Extraia o zip inteiro numa pasta.
2. Dê dois cliques em **`Instalar_MX5_VENENO_v10.exe`**. Ele baixa o atualizador **oficial** HeadRush MX5 2.7 do site da inMusic e monta a v10 no seu PC (1 a 3 minutos). Se o Windows avisar, clique em *Mais informações* → *Executar assim mesmo*.
3. Aparecem três coisas ao lado do instalador:
   - **`1_INSTALAR_MX5_VENENO_v10`**: o firmware pronto para gravar;
   - **`2_RESTAURAR_ORIGINAL_2.7`**: o atualizador oficial, para voltar ao original quando quiser;
   - **`MX-Edit\arte`**: as capas dos pedais para o editor.
4. Feche Wave Link, DAW, MX-Edit e outros programas de áudio. Na MX5: **Global Settings → … → Firmware Update**. Espere a tela de atualização aparecer inteira.
5. Abra `FirmwareUpdater.exe` da pasta `1_INSTALAR_MX5_VENENO_v10` e clique em **Instalar MX5 VENENO v10**. Não desconecte até terminar.

Seus rigs e modelos NAM continuam na MX5 depois da instalação.

## Serve para guitarra?

**Sim.** O NAM A2 PRO toca qualquer modelo `.nam` (amp, pedal ou amp + caixa), de baixo ou de guitarra. Amps, caixas, efeitos e rigs de fábrica continuam iguais. Os pedais pensados para baixo (Drop Starcz, Synth Starcz, BD DI V3, B Dist 7000 vX, Bass Big Muffin) ficam juntos na aba **BASS**. Quem toca guitarra pode simplesmente não usar.

## O que vem na v10

| Pedal | Fica no lugar de | Para que serve |
|---|---|---|
| **NAM A2 PRO** | 8-Bit Crush | Toca modelos NAM, com EQ, BLEND e GATE |
| **Drop Starcz** | Panner | Abaixa a afinação de 1 a 12 semitons, com ataque rápido |
| **Synth Starcz** | Smart Harm | Synth que segue o que você toca, com 3 bancos de sons |
| **BD DI V3** | Pitch Delay | Pré de baixo no estilo SansAmp, com 9 presets |
| **B Dist 7000 vX** | B Dist 7000 | Distorção de baixo com motor novo e 12 presets de metal moderno |
| **Bass Big Muffin** | Tri Fuzz | Fuzz de baixo com os modos NORMAL, DRY e BASS BOOST |
| **IR STARCZ** | IR / IR (1024) | Toca o IR inteiro (até 12 s), aceita 44,1 kHz e acerta o volume sozinho |

Os pedais de fábrica que deram lugar a esses são pouco usados por baixistas. O Drop Tune de fábrica continua lá, igual.

### Onde achar

No seletor de pedais, acima de Amp, ficam o atalho **NAM A2 PRO**, a aba **BASS** (que abre a lista dos pedais de baixo) e o **CUSTOM IR**.

<img src="docs/v10/seletor_bass.png" alt="Seletor de pedais com NAM A2 PRO, aba BASS e CUSTOM IR" width="480">

### Ligar, desligar e editar

Na tela principal, **1 toque** no pedal liga ou desliga e **2 toques rápidos** abrem a tela de controle. Na v10 o IR também funciona assim.

## Os pedais, um por um

### NAM A2 PRO

<img src="docs/v10/nam.png" alt="Tela do NAM A2 PRO" width="560">

| Na tela | O que faz |
|---|---|
| **MODEL NAM** | Escolhe o modelo (`<` e `>`). Mostra o nome, o número e o tipo (A2 FULL/LITE, taxa). |
| **LITE / AUTO / FULL** | Tamanho do modelo. **FULL** soa igual ao NAM oficial. **LITE** pesa menos. **AUTO** escolhe sozinho. |
| **INPUT / OUTPUT** | Ganho que entra no modelo e volume que sai. |
| **BLEND** | Mistura o baixo limpo com o NAM. 100% = só NAM. |
| **GATE** | Corta o chiado quando você não toca. Padrão −60 dB. No mínimo fica desligado. |
| **BASS / MID / MID FREQ / MID Q / TREBLE** | EQ do NAM. **PRE** ou **POST** escolhe se ele fica antes ou depois do modelo. |

Embaixo, a tela mostra quantos modelos você tem e o **limite seguro (150)**. Depois de ligar, ela mostra em amarelo **CARREGANDO MODELOS: N/68 (~X S)**, enquanto a MX5 prepara os modelos para a troca ser instantânea, e em verde **MODELOS PRONTOS** quando acaba (~25 s com 68 modelos). Trocar antes disso funciona, só demora um instante a mais.

**Como colocar modelos:** no Global Settings, abra o **USB Transfer**, copie os `.nam` para a pasta `NAM` do drive da MX5 e toque em **Sync**. A MX5 numera os arquivos novos (`NNN - nome`), cria os presets e o app reinicia sozinho uma vez. Não é travamento: não desligue.

Dá para usar **dois NAM no mesmo rig**, cada um com um modelo.

### Drop Starcz

<img src="docs/v10/drop.png" alt="Tela do Drop Starcz" width="560">

| Na tela | O que faz |
|---|---|
| **DROP** | Quanto abaixa: de −1 a −12 semitons (−12 = uma oitava). |
| **TIMBRE** | 0% = cru, 50% = neutro, 100% = mais médio e corpo. |
| **LEVEL** | Volume, de −12 a +12 dB. |
| **TCHUG** | Realça a palhetada abafada: ataque mais forte, cauda mais seca. 0% = desligado. |
| **TIGHT** | Corta o grave solto para o riff ficar firme. |

Na v10 as emendas foram refeitas para notas bem graves (drop A no baixo de 5 cordas), e o atraso não cresce mais em drops grandes.

### Synth Starcz

<img src="docs/v10/synth.png" alt="Tela do Synth Starcz" width="560">

Synth de baixo que segue o que você toca, com 3 bancos de sons (**CLASSIC**, **DUBSTEP** e **STARCZ**) e presets prontos. **EFFECT** e **DIRECT** fazem a mistura entre o synth e o baixo limpo, e **SENS** ajusta a sensibilidade ao seu jeito de tocar (MIN, BAIXA, MED, ALTA).

### BD DI V3

<img src="docs/v10/bddi.png" alt="Tela do BD DI V3" width="560">

Pré de baixo no estilo SansAmp: LEVEL, BLEND, TREBLE, PRESENCE, DRIVE, BASS, MID, MID SHIFT (500 Hz / 1 kHz), BASS SHIFT (40 / 80 Hz) e 6 **VOICINGS**. Vem com 9 presets.

### B Dist 7000 vX

<img src="docs/v10/bdist.png" alt="Tela do B Dist 7000 vX" width="560">

Distorção de baixo com motor novo: DRIVE, BLEND, LEVEL, MASTER, EQ de 6 bandas, **ATTACK** (CUT / FLAT / BOOST) e **GRUNT** (LOW / FLAT / HIGH). Vem com 12 presets de metal moderno ("vX 01" a "vX 12").

### Bass Big Muffin

<img src="docs/v10/bigmuff.png" alt="Tela do Bass Big Muffin" width="560">

SUSTAIN, TONE e VOLUME. O **MODE** (NORMAL, DRY, BASS BOOST) fica na tela do pedal e vale para todos os rigs. O DRY mistura o som limpo inteiro com o fuzz, como no pedal de verdade.

### IR STARCZ

<img src="docs/v10/ir.png" alt="Tela do IR STARCZ" width="560">

Na fábrica, a MX5 usa só o começo do arquivo de IR (43 ms) e joga o resto fora. Na v10 o **IR inteiro toca (até 12 s)**, arquivos de **44,1 kHz** funcionam e o **volume é acertado sozinho**.

![IR longo: o que a MX5 tocava e o que a v10 toca](docs/v10/ir_pt.png)

## Página 4 do Global Settings

<img src="docs/v10/pagina4.png" alt="Página 4 do Global Settings" width="560">

Tudo do mod num lugar só:
- espaço interno e lixeira, com botão para esvaziar;
- **EQUAL VOLUME**: mesmo volume entre os modelos NAM (usa o volume gravado em cada `.nam`);
- quantos modelos NAM estão prontos e quantos IRs os seus rigs usam mas não existem mais;
- aviso e botão para religar o motor NAM se a proteção contra travamento o desligar;
- uso de cada núcleo do processador, temperatura, tempo ligado e tensão da fonte;
- **idioma**: EN, PT, ES ou FR. Os termos técnicos que todo músico usa ficam em inglês.

## Comparações

### NAM: igual ao oficial

![NAM A2 na MX5: diferença para o NAM oficial e tempo de processamento](docs/nam-a2-v8.png)

**À esquerda:** quanto o som difere do NAM oficial, com o mesmo modelo e o mesmo DI. No **FULL** a diferença é só arredondamento de ponto flutuante: é o mesmo som. **À direita:** quanto de cada bloco de 1 ms de áudio o NAM ocupa. O motor do NAM é o mesmo desde a v8.

### Troca de modelo sem buraco no som

Os modelos ficam prontos na memória antes de você precisar deles. Na v8 o som sumia por mais de 1 segundo. Na v10 o volume baixa e volta em ~25 ms, sem silêncio e sem estalo.

![Troca de modelo: v8 vs v10](docs/v10/troca_pt.png)

### Drop Starcz × Drop Tune de fábrica

Mesmo riff de baixo, 4 semitons abaixo. No Drop Tune de fábrica, metade das notas sai com até **12 ms** de atraso. No Drop Starcz da v10, com até **~3 ms**. Nas notas mais lentas a diferença também é grande: 9 de cada 10 notas saem em até 58 ms na fábrica e em até 30 ms no Drop Starcz.

![Atraso do ataque: drop de fábrica vs Drop Starcz](docs/v10/drop_pt.png)

*Fábrica: medido na MX5. v10: o código do Drop Starcz rodado no PC com o mesmo áudio. O número antigo de 2,5 ms era de uma versão de teste, antes das correções contra pipocadas nas notas graves.*

### Gate do NAM: por que −60 dB

Com −40 dB (padrão antigo), o gate cortava um quarto da nota. Com **−60 dB** a nota fica quase inteira (95%) e o chiado parado cai para −95 dBFS, praticamente silêncio.

![Gate do NAM: som mantido e chiado](docs/v10/gate_pt.png)

### Quanto do processador cada pedal usa

A MX5 tem 4 núcleos. Na fábrica quase tudo roda em um só. No mod, o NAM tem um núcleo só para ele, o Synth roda no núcleo do áudio e o último núcleo prepara os modelos e calcula a cauda do IR.
![Uso do processador por pedal](docs/v10/cpu_pt.png)

## Outras correções da v10

- **Sem estalo** ao ligar e desligar os pedais do mod (NAM, Drop, Synth, B Dist, Big Muffin) e o IR, nem ao trocar de modelo NAM.
- **"Restaurar o último estado?"** (quando a MX5 não foi desligada direito) é respondido **SIM** sozinho em ~3 s. Para desligar isso, crie `NAM/auto_sim_off.txt` no drive. Não funciona com o USB Audio ligado.
- **Botão de desligar:** se o app travar ao fechar, a MX5 desliga mesmo assim. Antes ela podia religar sozinha ou só apagar a tela.
- Os nomes do mod aparecem também no botão de pé e no Hardware Assign.

<img src="docs/v10/abertura_v10.png" alt="Tela de abertura da v10" width="300">

## MX-Edit (editor no PC)

O pacote traz o **MX-Edit portátil**, que não precisa instalar. Ele reconhece a v10 e mostra os nomes, as capas e os controles dos pedais do mod. Ligue a MX5 no USB com o **USB Audio desligado** e abra o `MX-Edit.exe`. Fork do [MX-Edit do TicT4x](https://github.com/TicT4x/MX-Edit) (MIT): [pagueobaixista-afk/MX-Edit](https://github.com/pagueobaixista-afk/MX-Edit).

## Limitações conhecidas

- O USB Audio no Windows precisa do driver da HeadRush.
- O SIM automático do "Restaurar" não funciona com o USB Audio ligado.
- Acima de 150 modelos NAM a MX5 não trava, mas parte dos modelos não fica pronta para a troca instantânea.

## Fontes e créditos

- [lolgab/headrush-nam-mod](https://github.com/lolgab/headrush-nam-mod): o mod de NAM para HeadRush em que este se baseia (GPLv3).
- [tone-3000/embedded](https://github.com/tone-3000/embedded): motores A2 Lite/Full (MIT).
- [sdatkinson/NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore): implementação de referência do NAM (MIT).
- [HiFi-LoFi/FFTConvolver](https://github.com/HiFi-LoFi/FFTConvolver): convolução usada no IR longo (MIT).
- MX5 Bridge 0.7 e MX-Edit, de [TicT4x](https://github.com/TicT4x/MX-Edit): acesso à MX5 pelo USB e editor no PC (MIT).
- Nas primeiras versões: [SiulGalvan/Headrush-Forge-Patcher](https://github.com/SiulGalvan/Headrush-Forge-Patcher) (GPLv3), que juntou NAM e Bridge numa imagem só, e [iosumurillo/GIGBOARD_NAM_AMP_PNG](https://github.com/iosumurillo/GIGBOARD_NAM_AMP_PNG) (GPLv3), que mostrou como trocar as imagens dos pedais na tela.

O código da v10 está neste repositório: `motor/` (motor e pedais; `motor/v10` tem o código completo do hook), `firmware/v92/` (telas e montagem do firmware) e `instalador/` (instalador e geração do pacote).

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
