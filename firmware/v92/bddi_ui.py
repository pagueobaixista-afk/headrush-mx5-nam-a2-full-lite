# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""Integra a identidade e a tela do BDDI nos recursos existentes da MX5."""
import re


def apply(telas, src_of):
    def change(path, edit):
        source = telas[path] if path in telas else src_of(path)[0]
        telas[path] = edit(source)

    def once(source, old, new):
        if source.count(old) != 1:
            raise ValueError("BDDI: trecho QML inesperado: " + old)
        return source.replace(old, new)

    # A segunda instancia mantem o sufixo " 2". Os nomes do motor e do banco
    # continuam nativos. As substituicoes abaixo sao somente de apresentacao.
    label = '.replace(/^Pitch Delay(?= 2$|$)/i,"BD DI V3").replace(/^Tri Fuzz/,"Bass Big Muffin").replace(/^B Dist 7000/,"$& vX").replace(/^IR(?= |$)/,"IR STARCZ")'   # [v10] nomes das capas: BD DI V3, Bass Big Muffin, IR STARCZ; [v9.6] + Bass Big Muff; [vX] "$&" repete o nome: B Dist 7000 vX

    def assign(source):
        source = source.replace("import QtQuick.Controls 1.2\n", "")
        source = once(source, "property string moduleTextRaw:", "property string moduleText:")
        source = once(source, 'moduleStateProp.translator.string:""',
                      'moduleStateProp.translator.string.replace(/^Unassigned$/,""):""')
        source = once(source, 'property string moduleText:moduleTextRaw=="Unassigned"?"":moduleTextRaw\n', '')
        source = re.sub(r'\.replace\(/\^pit\.\*/i,"SansAmp V2"\)', '', source)
        # Preserva espaco no slot raw das duas telas.
        source = source.replace('/^8-bit crush/i','/^8-bit/i').replace('/^smart harm/i','/^smart h/i')
        source = re.sub(r'(?m)^(text:\s*moduleText[^\n]*)$', lambda m:m[0]+label, source)
        return once(source, "text2:paramText", "text2:paramText"+label)

    for filename in ("FSAssignmentControl", "AssignmentControl"):
        change("/Controls/ListView/"+filename+".qml", assign)

    change("/Controls/Buttons/MacroButton.qml",
           lambda s: once(s,"? but.mySlot.effect :", "? but.mySlot.effect"+label+" :"))
    change("/Controls/Menues/PopupMenuPanel.qml",
           lambda s: once(s,"text: model.name\n","text: model.name"+label+"\n"))

    def selector_panel(s):
        s=s.replace(',"Pitch Delay":"SansAmp V2"','')
        s=once(s,'||model.name)', '||model.name'+label+')')
        # Atualiza apenas o codigo que desenha o item. ix() consulta o nome nativo.
        s=s.replace('property int numCh:model.numChildren\n','')
        return once(s,'isNoEffectButton:numCh===-1','isNoEffectButton:model.numChildren===-1')

    change("/Controls/ListView/ListSelectorPanel.qml",selector_panel)

    def selector(s):
        s=once(s,'import QtQuick 2.2','import QtQuick 2.2\nimport "file:///usr/Evil/Scripts/bddi_cores.js" as Bddi')
        return once(s,'pageListSelector.cppPage.itemSelected(index, itemIndex);',
                    'Bddi.choose(Evil,pageListSelector.cppPage,itemPanel,index,itemIndex);')

    change("/Pages/ListSelector.qml",selector)

    def foot(s):
        s=s.replace('.replace(/^pitch delay/i,"SansAmp V2")','')
        s=re.sub(r'(?m)^(text:fld.highText[^\n]*)$',lambda m:m[0]+label,s)
        return once(s,'text:fld.lowText','text:fld.lowText'+label)

    change('/Groups/FootSwitchInfoField.qml',foot)

    def details(s):
        s=s.replace('SansAmp V2$1','BD DI V3$1')
        # O gerador da v9.1 tambem pode alimentar esta etapa.
        if '"BD DI V3$1"' not in s:
            s=s.replace('.replace(/^Smart Harm( 2)?$/, "Synth Starcz$1")',
                        '.replace(/^Smart Harm( 2)?$/, "Synth Starcz$1")'+label)
        # [mx5-v92 telas] telas de painel unico fora do Evil (sem limite de bytes): BDDI V3 e os pedais do mod
        s=once(s,'blckEdt.visible ? curModuleUIFile.translator.string + ".qml" : ""','blckEdt.visible ? blckEdt.vnUI() : ""')
        s=once(s,'\tfunction subPageLoaded(count)',
               '\tproperty bool bddiv3LoadFailed:false\n\tfunction vnUI(){var t=moduleTypeProp&&moduleTypeProp.translator,f=t&&{"Pitch Delay":"BddiV2","8-Bit Crush":"VnNam","Panner":"VnDrop","Smart Harm":"VnSynth","B Dist 7000":"VnBDist","Tri Fuzz":"VnBigMuff"}[t.string.replace(/ 2$/,"")];return f&&!(f=="BddiV2"&&bddiv3LoadFailed)?"file:///usr/Evil/Scripts/"+f+".qml":curModuleUIFile.translator.string+".qml"}\n\tfunction subPageLoaded(count)')
        s = once(s, "if (status == Loader.Loading)",
                 'if (status == Loader.Error) { blckEdt.navItemsCount = 0; blckEdt.paramItemsCount = 0; blckEdt.paramCtrl = null; '
                 'if (/BddiV2[.]qml$/.test(String(source))) blckEdt.bddiv3LoadFailed = true }\n'
                 '\t\t\t\t\tif (status == Loader.Loading)')
        # A miniatura e a cadeia usam a mesma imagem nativa e o cache do Qt.
        s=once(s,'id: preview;', 'id: preview; asynchronous: blckEdt.moduleTypeProp && blckEdt.moduleTypeProp.translator && /^Pitch Delay( 2)?$/.test(blckEdt.moduleTypeProp.translator.string);')
        return once(s,'source: "ModuleEditors/img/Other.png"; visible: preview.status',
                    'source: visible ? "ModuleEditors/img/Other.png" : ""; visible: preview.status')

    change('/Pages/BlockDetails.qml',details)
    # [v9.6] na cadeia o espaco e minimo (13 bytes): mesma troca de nomes, com regex mais curta
    label_c = '.replace(/^Pitch Delay/,"BD DI V3").replace(/^Tri Fuzz/,"Bass Big Muffin").replace(/^B Dist 7000/,"$& vX")'
    def chain(s):
        old='.replace(/^Pitch Delay/,"SansAmp V2")'
        if old in s:return once(s,old,label_c)
        marker='.replace(/^Smart Harm/,"Synth Starcz")'
        return once(s,marker,marker+label_c)
    change('/Groups/SignalChainModuleStomps/ActiveStomp.qml',chain)
