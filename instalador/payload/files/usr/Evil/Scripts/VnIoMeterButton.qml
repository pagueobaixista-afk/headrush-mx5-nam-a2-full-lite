// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
import QtQuick 2.2
import "VnIoMeterSettings.js" as Setting

VnFooterButton {
    id: toggle
    width: 152
    property bool checked: Setting.read(Evil)
    title: "I/O METER"
    stateText: checked ? "ON" : "OFF"
    engaged: checked
    onActivated: checked = Setting.write(Evil, !checked)
}
