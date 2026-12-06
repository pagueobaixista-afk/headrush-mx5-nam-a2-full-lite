# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""[v9.5] Hardware Assign com os nomes do mod (pedido 29/11/2026).

A MX5 mostrava, na ligacao do pedal de expressao, os nomes dos pedais de fabrica que o mod reaproveita
(Drop Starcz: LEVEL aparecia como "Delay", TCHUG como "L/R Pan", DROP como "Depth" ...). Agora as 3 telas
consultam a tabela externa /usr/Evil/Scripts/vnnomes.js (sem limite de bytes):
  - AssignmentControl / FSAssignmentControl: nome do pedal e do controle da ligacao ja criada (Pedal A/B);
  - ListSelectorPanel + ListSelector: lista de escolha; cada painel sabe qual item esta escolhido no painel
    anterior (cn), e o painel seguinte recebe esse nome (mo) para traduzir os controles daquele pedal.
Roda depois do bddi_ui.apply (trabalha sobre o texto final da v9.4)."""
import re

IMP = 'import "file:///usr/Evil/Scripts/vnnomes.js" as V'


def apply(telas, test):
    def once(s, velho, novo, onde):
        test('N  %s: trecho encontrado 1x: %s' % (onde, velho[:50].replace('\n', ' ')), s.count(velho) == 1, str(s.count(velho)))
        return s.replace(velho, novo)

    def imp(s, onde):
        return once(s, 'import QtQuick 2.2\n', 'import QtQuick 2.2\n' + IMP + '\n', onde)

    for nome in ('AssignmentControl', 'FSAssignmentControl'):
        c = '/Controls/ListView/%s.qml' % nome
        s = imp(telas[c], nome)
        s, n1 = re.subn(r'(?m)^text:moduleText\..*$', 'text:V.m(moduleText)', s)
        # o Pedal A/B (RigDetails) so passa moduleProp (ModuleList); moduleStateProp so vem nos botoes de pe
        s, n2 = re.subn(r'(?m)^text2:paramText.*$',
                        'text2:V.n(moduleText||(moduleProp&&moduleProp.translator?moduleProp.translator.string:""),paramText)', s)
        test('N  %s: nomes do pedal e do controle pela tabela' % nome, n1 == 1 and n2 == 1, '%d %d' % (n1, n2))
        telas[c] = s

    c = '/Controls/ListView/ListSelectorPanel.qml'
    s = imp(telas[c], 'ListSelectorPanel')
    s = once(s, 'property ListSelectorPanelModel itemsModel\n',
             'property ListSelectorPanelModel itemsModel\nproperty string mo\n'
             'property string cn:currentIndex>=0&&pr.itemAt(currentIndex)?pr.itemAt(currentIndex).n:""\n', 'ListSelectorPanel')
    s, n1 = re.subn(r'(?m)^text:\(\{"8-Bit Crush".*$', 'text:V.n(itemPanel.mo,model.name)', s)
    test('N  ListSelectorPanel: nome do item pela tabela', n1 == 1, str(n1))
    telas[c] = s

    c = '/Pages/ListSelector.qml'
    telas[c] = once(telas[c], '\t\t\titemsModel: model.panelModel\n',
                    '\t\t\titemsModel: model.panelModel\n'
                    '\t\t\tmo: index>0&&repPanels.itemAtIndex(index-1)?repPanels.itemAtIndex(index-1).cn:""\n', 'ListSelector')
