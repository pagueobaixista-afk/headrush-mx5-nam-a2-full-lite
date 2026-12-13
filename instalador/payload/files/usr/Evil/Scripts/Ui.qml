// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
import QtQuick 2.2
import "VnRigStatusSettings.js" as Setting

Row {
    id: controls
    spacing: 8
    property bool includeRigHold: true
    property int buttonWidth: 144

    VnIoMeterButton { width: controls.buttonWidth }

    VnFooterButton {
        id: statusButton
        width: controls.buttonWidth
        property string mode: Setting.read(Evil)
        title: "EXP / BPM"
        stateText: mode.toUpperCase()
        engaged: mode !== "off"
        accent: mode === "tap" ? "#FFBF24" : "#9FD481"
        onActivated: mode = Setting.advance(Evil)
    }

    OnPress {
        height: 50
        width: controls.includeRigHold ? 2 * buttonWidth + controls.spacing : buttonWidth
        buttonWidth: controls.buttonWidth
        showRigHold: controls.includeRigHold
    }
}
