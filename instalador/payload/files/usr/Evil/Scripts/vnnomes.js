// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// [v9.5] Nomes do mod no Hardware Assign (ligacao do Pedal A/B, botao de pe e lista de escolha).
// A MX5 mostra os nomes dos pedais de fabrica que o mod reaproveita; aqui eles viram os nomes das telas.
// Chaves = textos que o Evil mostra (lidos na MX5 em 29/11/2026 pelo Hardware Assign). So apresentacao:
// o Evil, o banco e o motor continuam usando os nomes nativos.
.pragma library

var M = { "8-Bit Crush": "NAM A2 PRO", "Panner": "Drop Starcz", "Smart Harm": "Synth Starcz", "Pitch Delay": "BD DI V3", "Tri Fuzz": "Bass Big Muffin", "B Dist 7000": "B Dist 7000 vX", "Anxiety OD": "Tynder", "IR": "IR STARCZ", "IR (1024)": "IR STARCZ (1024)", "Ring Mod": "NAM LITE" };   // [v10] nomes das capas

// [v16b] tela propria de cada pedal do mod (a tela do pedal no Evil le daqui: V.U[nome sem " 2"])
var U = { "Pitch Delay": "BddiV2", "8-Bit Crush": "VnNam", "Panner": "VnDrop", "Smart Harm": "VnSynth", "B Dist 7000": "VnBDist", "Tri Fuzz": "VnBigMuff", "Anxiety OD": "VnTynder", "Ring Mod": "VnLite" };

var P = {
    "8-Bit Crush": { "Drive": "INPUT", "Crush Gain": "OUTPUT", "Mix": "BLEND", "Bit Power": "BASS", "Resampling": "MODEL NAM",
                     "Res Smooth": "TREBLE", "Threshold": "GATE", "Crush Comp": "MID", "Freq": "MID FREQ", "Q": "LOW CUT" },
    "Panner": { "L/R Pan": "TCHUG", "Rate": "TIGHT", "Delay": "LEVEL", "Shape": "TIMBRE", "Depth": "DROP",
                "Intensidade": "DROP", "Intensidad": "DROP", "Intensité": "DROP" },
    "Smart Harm": { "Mix": "EFFECT", "Voice 2 Vol": "DIRECT", "Voice Detune 1": "FREQ", "Voice Detune 2": "RES",
                    "Glide Time": "CTRL", "Voice Delay 1": "DECAY", "Voice Delay 2": "SUB" },
    "Pitch Delay": { "Delay": "N/A", "Mix": "BLEND", "Feedback": "DRIVE", "Level": "LEVEL", "Detune": "PRESENCE",
                     "Low Cut": "BASS", "High Cut": "TREBLE", "Width": "MID", "Tails": "BASS SHIFT" },
    "B Dist 7000": { "Drive": "DRIVE", "Dist Level": "LEVEL", "Blend": "BLEND", "Master": "MASTER", "Bass": "BASS",
                     "Low Mid": "LO MID", "Low Mid Freq": "LO FREQ", "High Mid": "HI MID", "High Mid Freq": "HI FREQ",
                     "Treble": "TREBLE", "Attack": "ATTACK", "Grunt": "GRUNT" },
    "Tri Fuzz": { "Sustain": "SUSTAIN", "Tone": "TONE", "Volume": "VOLUME" },
    "Anxiety OD": { "Drive": "DRIVE", "Tone": "TONE", "Level": "LEVEL", "Hi-Lo": "MODE" },
    "Ring Mod": { "Rate": "MODEL", "Mix": "IN GAIN", "Tone": "OUT GAIN" }   // [v16] NAM LITE
};

function b(s) { return String(s).replace(/ 2$/, ""); }

// nome do pedal (mantem o " 2" da segunda copia)
function m(s) { s = String(s); var k = b(s), r = M[k]; return r ? r + s.substr(k.length) : s; }

// nome de um item mostrado depois do pedal "mo": controle do mod se houver, senao nome do pedal, senao o original
function n(mo, s) { var t = P[b(mo)]; s = String(s); return t && t.hasOwnProperty(s) ? t[s] : m(s); }
