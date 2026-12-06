// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
import QtQuick 2.2
import "../../Groups"
import "../../PageController"
BlockDetailsSubPage{
property bool namPro:true
property var nm:[["FUNK MOOG","ARP FUNK","PLUCK POP","LEAD 80S","NEW WAVE","GRAVE GLIDE","SAW SQUELCH","SQUARE+SUB","AUTO FILTRO","PWM","ACID 303","PAD ARCO","SUB GORDO","ONDA ANALOG"],["WOB REESE","WUB FRASE","HARDSTYLE","RAWSTYLE","TALK","YOI","GROWL","NEURO","SCREECH","WOOP","LAZER","SKRILLA","808 DROP","STUTTER"],["WIBBLER","VII WUB","FLANJET","FUTURE","APHEX","JUG","YOY","TEAR GUN","SUSTAIN","YOINK","COLOR YOINK","SQUARE","TEAR GROWL","FLG REESE"]]
function g(k){return Evil.getProperty("/Engine/Patch/Smart Harm/"+k).translator}
function i(k){return g(k).index}
function lab(n,v,u){var b=i("Pitch2"),k=b>2?(g("Pitch2").index=2):b,p=" %",f=parseFloat(v),h=function(s){return n.indexOf(s)>=0},t=h("1")
if(h("HARM"))return t?"MODE: "+nm[k][i("Pitch1")]:"BANK: "+["CLASSIC","DUBSTEP","STARCZ"][k]
if(h("DETUNE"))return(t?"FREQ: ":"RES: ")+v
if(h("DELAY")){if(t)return"DECAY/RATE: "+(v=="0"?"AUTO":v);if(v=="0")return"SUB: OFF";var q=v.replace("T","").split("/"),x=v=="BAR"?1:q[0]/q[1]*(v.indexOf("T")>0?.667:1);return"SUB: "+Math.round(100*Math.log(128*x)/4.852)+p}
if(h("VOL"))return"DIRECT: "+(f<=-59.9?"OFF":v+" dB")
if(h("GLIDE"))return"CTRL: "+Math.round(f/8)+p
if(n=="MIX")return"EFFECT: "+v+p
if(n=="SCALE"){var o=i("Scale");return"OCTAVE: "+(o?Math.round(o/.14)+p:"OFF")}
if(n=="KEY")return"SENS: "+["MID","LOW","MIN","HIGH"][Math.min(3,i("Key"))]
return n+": "+v+" "+u}
ParameterEdit{width:570;height:288}}
