// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
import QtQuick 2.2
import "../Fonts"
import "../Groups"
Item{id:p4;anchors.fill:parent
property var d:({})
property var ls:-1
property int st:0
property string off:""
function v(k,z){return d[k]!==undefined?d[k]:z}
function gb(m){return m>=1024?(m/1024).toFixed(2)+" GB":Math.round(m)+" MB"}
property string pc:""
property double pt:0
function send(){var n=Date.now();Evil.writeToFile("/tmp/mx5p4_req",n-pt<1500?pt+" "+pc:n+" view")}
function cmd(c){pc=c;pt=Date.now();send()}
Timer{interval:500;repeat:true;running:true;triggeredOnStart:true
onTriggered:{send();var t=Evil.getTextFromFile("/tmp/mx5p4.txt"),o={},l=t?t.split("\n"):[]
for(var i=0;i<l.length;i++){var j=l[i].indexOf("=");if(j>0)o[l[i].substr(0,j)]=l[i].substr(j+1)}
if(o.seq===p4.ls)p4.st++;else p4.st=0;p4.ls=o.seq;p4.d=p4.st<4?o:{}
var f=Evil.getTextFromFile("/media/az01-internal/Evil/mx5bridge/nam-aus");f=f?f.trim():"";p4.off=f=="auto"||f=="manuell"?f:""}}
Column{x:su.bord;y:12;width:400-1.5*su.bord;spacing:9
SetupTextSeparator{text:"Internal Storage";width:parent.width;height:su.sepHeight}
Rectangle{width:parent.width;height:64;radius:4;color:"#1E1F20"
property real t:+v("mem_tot",0);property real u:t-v("mem_livre",0)
ElevenText{x:12;y:6;font.pixelSize:18;color:"white";text:parent.t>0?"Used "+gb(parent.u)+" of "+gb(parent.t):"Reading..."}
ElevenText{x:parent.width-12-width;y:6;font.pixelSize:18;color:"#949495";text:parent.t>0?gb(parent.t-parent.u)+" free":""}
Rectangle{x:12;y:40;width:parent.width-24;height:12;radius:3;color:"#393A38"
Rectangle{height:parent.height;radius:3;width:parent.parent.t>0?parent.width*parent.parent.u/parent.parent.t:0;color:parent.parent.u/parent.parent.t>0.9?"#E04040":"#44F512"}}}
SetupTextSeparator{text:"Trash";width:parent.width;height:su.sepHeight}
Rectangle{width:parent.width;height:64;radius:4;color:"#1E1F20"
property real mb:+v("lix",0);property bool ok:mb>0&&v("usb","0")=="0"
ElevenText{x:12;y:6;font.pixelSize:18;color:"white";text:v("lix","")===""?"Reading...":parent.mb>0?parent.mb.toFixed(1)+" MB ("+v("lixn",0)+(+v("lixn",0)==1?" file)":" files)"):"Trash empty"}
ElevenText{x:12;y:36;width:parent.width-170;font.pixelSize:13;color:"#949495";elide:Text.ElideRight
property string m:v("msg","")
text:v("usb","0")=="1"?"USB transfer on: close it to empty":m.indexOf("emptied:")==0?"Trash emptied"+" ("+m.substr(8)+")":""}
Rectangle{x:parent.width-150;y:10;width:140;height:44;radius:4;color:parent.ok?"#44F512":"#393A38"
ElevenText{anchors.centerIn:parent;font.pixelSize:17;color:parent.parent.ok?"black":"#949495";text:"Empty Trash"}
MouseArea{anchors.fill:parent;enabled:parent.parent.ok;onClicked:cmd("trash")}}}
SetupTextSeparator{text:"NAM A2 PRO";width:parent.width;height:su.sepHeight}
Rectangle{width:parent.width;height:64;radius:4;color:"#1E1F20"
property bool on:v("loud","0")=="1"
ElevenText{x:12;y:6;font.pixelSize:18;color:"white";text:"Equal Volume"}
ElevenText{x:12;y:36;font.pixelSize:13;color:"#949495";text:"same level between models"}
Repeater{model:["Off","On"]
Rectangle{x:parent.width-150+index*72;y:10;width:68;height:44;radius:4;color:(index==1)==parent.on?"#44F512":"#333333"
ElevenText{anchors.centerIn:parent;font.pixelSize:17;color:(index==1)==parent.parent.on?"black":"white";text:modelData}
MouseArea{anchors.fill:parent;onClicked:cmd(index?"loud1":"loud0")}}}}
Rectangle{width:parent.width;height:40;radius:4;color:p4.off?"#5A1E1E":"#1E1F20"
Rectangle{visible:!!p4.off;x:parent.width-110;y:4;width:104;height:32;radius:4;color:"#44F512"
ElevenText{anchors.centerIn:parent;font.pixelSize:15;color:"black";text:"Turn on"}
MouseArea{anchors.fill:parent;onClicked:{var n=900000+Date.now()%90000;Evil.writeToFile("/tmp/mx5bridge/a"+n+".sql","nam-on");Evil.writeToFile("/tmp/mx5bridge/a"+n+".go","1")}}}
ElevenText{x:12;width:parent.width-(p4.off?130:24);height:parent.height;verticalAlignment:Text.AlignVCenter;font.pixelSize:16;fontSizeMode:Text.HorizontalFit;minimumPixelSize:10;elide:Text.ElideRight;color:"white"
text:p4.off?(p4.off=="auto"?"NAM engine off (crash guard)":"NAM engine off"):+v("nam",-1)<0?"NAM models: load a NAM block to read":"NAM models "+v("nam",0)+" | ready "+v("res",0)+"/"+v("nam",0)+" | IRs "+v("ir",0)+(+v("irf",0)>0?" ("+v("irf",0)+" missing)":"")}}}
Column{x:400+su.bord/2;y:12;width:400-1.5*su.bord;spacing:9
SetupTextSeparator{text:"Processor";width:parent.width;height:su.sepHeight}
Rectangle{width:parent.width;height:54;radius:4;color:"#1E1F20"
property real tc:+v("temp",0)
ElevenText{x:12;anchors.verticalCenter:parent.verticalCenter;font.pixelSize:28;color:"white";text:"CPU "+v("cpu","-")+"%"}
ElevenText{x:parent.width-12-width;anchors.verticalCenter:parent.verticalCenter;font.pixelSize:28
color:parent.tc>=90?"#E04040":parent.tc>=75?"#EAC839":"#44F512";text:parent.tc>0?parent.tc.toFixed(0)+" °C":"- °C"}}
Rectangle{width:parent.width;height:110;radius:4;color:"#1E1F20"
Column{x:12;y:6;spacing:2;width:parent.width-24
Repeater{model:["0 Screen","1 Audio","2 NAM","3 IR/reserve"]
Item{width:parent.width;height:24;property real c:+v("c"+index,0)
ElevenText{width:170;height:24;verticalAlignment:Text.AlignVCenter;font.pixelSize:15;color:"#949495";text:"Core "+modelData}
Rectangle{x:175;y:6;width:parent.width-228;height:12;radius:3;color:"#393A38"
Rectangle{height:parent.height;radius:3;width:parent.width*Math.min(parent.parent.c,100)/100;color:parent.parent.c>85?"#E04040":"#44F512"}}
ElevenText{x:parent.width-48;width:48;height:24;horizontalAlignment:Text.AlignRight;verticalAlignment:Text.AlignVCenter;font.pixelSize:15;color:"white";text:parent.c+"%"}}}}}
SetupTextSeparator{text:"System";width:parent.width;height:su.sepHeight}
Rectangle{width:parent.width;height:68;radius:4;color:"#1E1F20"
property int up:+v("up",0)
ElevenText{x:12;y:6;font.pixelSize:16;color:"white";text:"Uptime "+Math.floor(parent.up/3600)+"h "+Math.floor(parent.up%3600/60)+"m"}
ElevenText{x:parent.width-12-width;y:6;font.pixelSize:16;property real vv:+v("volt",0);color:vv<=0?"#949495":vv<11||vv>13?"#E04040":"#44F512";text:vv>0?"Power in "+vv.toFixed(2)+" V":""}
ElevenText{x:12;y:28;width:parent.width-24;font.pixelSize:13;color:"#949495";wrapMode:Text.WordWrap
text:"Recovery: hold the first two footswitches while powering on to reflash the firmware."}}
Rectangle{width:parent.width;height:40;radius:4;color:"#1E1F20"
property string lc:v("lang","en");property bool pend:v("lang_on","en")!=lc&&v("lang","")!==""
ElevenText{visible:!parent.pend;x:12;anchors.verticalCenter:parent.verticalCenter;font.pixelSize:16;color:"white";text:"Language"}
Rectangle{visible:parent.pend;x:6;y:4;width:parent.width-218;height:32;radius:4;color:"#EAC839"
ElevenText{anchors.centerIn:parent;font.pixelSize:15;color:"black";text:"Restart"}
MouseArea{anchors.fill:parent;onClicked:Evil.reboot()}}
Repeater{model:["en","pt","es","fr"]
Rectangle{x:parent.width-206+index*51;y:4;width:47;height:32;radius:4;color:modelData==parent.lc?"#44F512":"#333333"
ElevenText{anchors.centerIn:parent;font.pixelSize:15;color:modelData==parent.parent.lc?"black":"white";text:modelData}
MouseArea{anchors.fill:parent;onClicked:cmd("lang_"+modelData)}}}}}
ElevenText{x:14;width:parent.width-28;height:28;anchors.bottom:parent.bottom;anchors.bottomMargin:6;horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter;font.pixelSize:24;fontSizeMode:Text.HorizontalFit;minimumPixelSize:10;regularNotMedium:true;color:"#7A7A7C";text:"%CREDITO%"}
}
