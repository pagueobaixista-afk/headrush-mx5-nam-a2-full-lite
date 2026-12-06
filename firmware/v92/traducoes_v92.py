# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""traducoes_v92.py: tabela mestra das telas do MX5 em PT-BR, ES e FR -> traducao_<lingua>_v92.txt (formato do traduz_evil.py).

Regra do usuario (22/11): termos tecnicos que todo musico usa em ingles ficam em INGLES em todas as linguas
(Rig, Preset, Setlist, Tail, Input/Output, Level, Gain, Mix, Tuner, Looper, Send/Return, Line, Stomp, On/Off,
EQ e bandas, Feedback, Tempo, Scene, Footswitch, Firmware Update, USB Transfer, Hardware Assign...).
None = fica em ingles. Parte 2 (textos C++ de espaco fixo): o texto traduzido tem que caber em max bytes UTF-8;
se nao couber, o gerador avisa e deixa em ingles (nunca corta).
uso: python traducoes_v92.py  (escreve os 3 arquivos ao lado)"""
import os, sys

# (ingles, pt, es, fr)
TELAS = [
    ('## Global Settings', None, None, None),
    ('Global Settings', 'Configurações Gerais', 'Ajustes Generales', 'Réglages Généraux'),
    ('LCD Brightness', 'Brilho da Tela', 'Brillo de Pantalla', 'Luminosité Écran'),
    ('Audio Configuration', 'Configuração de Áudio', 'Configuración de Audio', 'Configuration Audio'),
    ('Rig Input', None, None, None),
    ('Main Out Level', None, None, None),
    ('FX-Return Level', None, None, None),
    ('FX-Loop Stereo', None, None, None),
    ('USB Audio Settings', 'Ajustes USB Audio', 'Ajustes USB Audio', 'Réglages USB Audio'),
    ('Pedal Configuration', 'Configuração do Pedal', 'Configuración del Pedal', 'Configuration Pédale'),
    ('External Pedal', 'Pedal Externo', 'Pedal Externo', 'Pédale Externe'),
    ('Reminders', 'Lembretes', 'Recordatorios', 'Rappels'),
    ('Confirm Unsaved', 'Confirmar Não Salvo', 'Confirmar sin Guardar', 'Confirmer non Sauvé'),
    ('MIDI Settings', 'Ajustes MIDI', 'Ajustes MIDI', 'Réglages MIDI'),
    ('MIDI Channel', 'Canal MIDI', 'Canal MIDI', 'Canal MIDI'),
    ('Assignments', 'Atribuições', 'Asignaciones', 'Assignations'),
    ('Color Mod', 'Variação de Cor', 'Variación de Color', 'Variation de Couleur'),
    ('Depth', 'Intensidade', 'Intensidad', 'Intensité'),
    ('Color', 'Cor', 'Color', 'Couleur'),
    ('Spread', 'Espalhamento', 'Dispersión', 'Dispersion'),
    ('Apply to LED', 'Aplicar no LED', 'Aplicar al LED', 'Appliquer aux LED'),
    ('Looper Remaining Time', 'Tempo Restante do Looper', 'Tiempo Restante del Looper', 'Temps Restant du Looper'),
    ('Global EQ', 'EQ Geral', 'EQ General', 'EQ Général'),
    ('View License', 'Ver Licença', 'Ver Licencia', 'Voir Licence'),
    (' - PATENT PENDING', ' - PATENTE PENDENTE', ' - PATENTE EN TRÁMITE', ' - BREVET EN COURS'),
    ('Connecting USB Audio...', 'Conectando USB Audio...', 'Conectando USB Audio...', 'Connexion USB Audio...'),
    ('Disconnecting USB Audio...', 'Desconectando USB Audio...', 'Desconectando USB Audio...', 'Déconnexion USB Audio...'),
    ('No Change', 'Sem Mudança', 'Sin Cambio', 'Sans Changement'),
    ('## Afinador / Looper', None, None, None),
    ('Reference', 'Referência', 'Referencia', 'Référence'),
    ('Layers', 'Camadas', 'Capas', 'Couches'),
    ('Speed', 'Velocidade', 'Velocidad', 'Vitesse'),
    ('Length', 'Duração', 'Duración', 'Durée'),
    ('Playback', 'Reprodução', 'Reproducción', 'Lecture'),
    ('Position', 'Posição', 'Posición', 'Position'),
    ('LOAD', 'CARREGAR', 'CARGAR', 'CHARGER'),
    ('FILES', 'ARQUIVOS', 'ARCHIVOS', 'FICHIERS'),
    ('FOLDERS', 'PASTAS', 'CARPETAS', 'DOSSIERS'),
    ('PATH: ', 'CAMINHO: ', 'RUTA: ', 'CHEMIN : '),
    ('## Rigs e setlists', None, None, None),
    ('New', 'Novo', 'Nuevo', 'Nouveau'),
    ('All Rigs', 'Todos os Rigs', 'Todos los Rigs', 'Tous les Rigs'),
    ('Drag rigs here to build a setlist.', 'Arraste rigs para cá para montar um setlist.', 'Arrastra rigs aquí para armar un setlist.', 'Glissez des rigs ici pour créer un setlist.'),
    ('DRAG HERE TO DELETE', 'ARRASTE AQUI PARA APAGAR', 'ARRASTRA AQUÍ PARA BORRAR', 'GLISSER ICI POUR SUPPRIMER'),
    ('Save', 'Salvar', 'Guardar', 'Sauver'),
    ('Edit', 'Editar', 'Editar', 'Éditer'),
    ('Done', 'Pronto', 'Listo', 'OK'),
    ('Back', 'Voltar', 'Volver', 'Retour'),
    ('Cancel', 'Cancelar', 'Cancelar', 'Annuler'),
    ('CANCEL', 'CANCELAR', 'CANCELAR', 'ANNULER'),
    ('DELETE', 'APAGAR', 'BORRAR', 'SUPPRIMER'),
    ('Name', 'Nome', 'Nombre', 'Nom'),
    ('Assign', 'Atribuir', 'Asignar', 'Assigner'),
    ('Range', 'Faixa', 'Rango', 'Plage'),
    ('Mode', 'Modo', 'Modo', 'Mode'),
    ('Pedal Assignment', 'Atribuição do Pedal', 'Asignación del Pedal', 'Assignation Pédale'),
    ('Footswitch Assignment', 'Atribuição do Footswitch', 'Asignación del Footswitch', 'Assignation Footswitch'),
    ('Parameters', 'Parâmetros', 'Parámetros', 'Paramètres'),
    ("Editable in 'custom' bit-mode", "Editável no bit-mode 'custom'", "Editable en bit-mode 'custom'", "Modifiable en bit-mode 'custom'"),
    ('Model', 'Modelo', 'Modelo', 'Modèle'),
    ('Interval', 'Intervalo', 'Intervalo', 'Intervalle'),
    ('Scale', 'Escala', 'Escala', 'Gamme'),
    ('Key', 'Tom', 'Tono', 'Tonalité'),
    (': -EXPR PEDAL-', None, None, None),
    ('## IR', None, None, None),
    ('Folder', 'Pasta', 'Carpeta', 'Dossier'),
    ('IR File', 'Arquivo de IR', 'Archivo IR', 'Fichier IR'),
    ('IR FILE MISSING OR CORRUPT', 'ARQUIVO DE IR AUSENTE OU DANIFICADO', 'ARCHIVO IR FALTA O DAÑADO', 'FICHIER IR ABSENT OU CORROMPU'),
    ('MISSING OR CORRUPT', 'AUSENTE OU DANIFICADO', 'FALTA O DAÑADO', 'ABSENT OU CORROMPU'),
    ('## Avisos e sistema', None, None, None),
    ('CORRUPTED FILESYSTEM', 'ARMAZENAMENTO DANIFICADO', 'ALMACENAMIENTO DAÑADO', 'STOCKAGE CORROMPU'),
    ('Preparing...', 'Preparando...', 'Preparando...', 'Préparation...'),
    ('Updating...', 'Atualizando...', 'Actualizando...', 'Mise à jour...'),
    ('LOADING...', 'CARREGANDO...', 'CARGANDO...', 'CHARGEMENT...'),
    ('REVERTING...', 'REVERTENDO...', 'REVIRTIENDO...', 'RESTAURATION...'),
    ('UPDATING FIRMWARE...', 'ATUALIZANDO FIRMWARE...', 'ACTUALIZANDO FIRMWARE...', 'MISE À JOUR FIRMWARE...'),
    ('POWERING OFF...', 'DESLIGANDO...', 'APAGANDO...', 'EXTINCTION...'),
    ('DISK SPACE LOW -\\nSAVING DISABLED', 'POUCO ESPAÇO -\\nSALVAR DESATIVADO', 'POCO ESPACIO -\\nGUARDAR DESACTIVADO', 'ESPACE FAIBLE -\\nSAUVEGARDE BLOQUÉE'),
    ('SCREEN LOCKED - TAP SCREEN THREE TIMES TO UNLOCK', 'TELA BLOQUEADA - TOQUE TRÊS VEZES PARA DESBLOQUEAR', 'PANTALLA BLOQUEADA - TOCA TRES VECES PARA DESBLOQUEAR', 'ÉCRAN VERROUILLÉ - TOUCHEZ TROIS FOIS POUR DÉVERROUILLER'),
    ('DO NOT SHOW THIS DIALOG AGAIN', 'NÃO MOSTRAR ESTE AVISO DE NOVO', 'NO MOSTRAR ESTE AVISO OTRA VEZ', 'NE PLUS AFFICHER CE MESSAGE'),
    ('THIS SETTING CAN BE ENABLED AGAIN ON THE GLOBAL SETTINGS PAGE', 'DÁ PARA REATIVAR NAS CONFIGURAÇÕES GERAIS', 'SE PUEDE REACTIVAR EN AJUSTES GENERALES', 'RÉACTIVABLE DANS LES RÉGLAGES GÉNÉRAUX'),
    ('Your HeadRush device was not ejected properly before SYNC was pressed, and its storage has been corrupted.',
     'O HeadRush não foi ejetado corretamente antes de tocar em SYNC e o armazenamento foi danificado.',
     'El HeadRush no se expulsó correctamente antes de pulsar SYNC y su almacenamiento se dañó.',
     "Le HeadRush n'a pas été éjecté correctement avant SYNC et son stockage a été corrompu."),
    (' To resolve this issue, please connect your HeadRush to your computer, press OK, do the following, and then press SYNC again:',
     ' Para resolver, ligue o HeadRush ao computador, toque em OK, faça o seguinte e depois toque em SYNC de novo:',
     ' Para resolverlo, conecta el HeadRush al ordenador, pulsa OK, haz lo siguiente y luego pulsa SYNC otra vez:',
     ' Pour corriger, reliez le HeadRush à l\'ordinateur, appuyez sur OK, faites ce qui suit puis appuyez à nouveau sur SYNC :'),
    ('Go to Applications —> Utilities and launch Disk Utility', 'Abra Aplicativos —> Utilitários e depois o Utilitário de Disco',
     'Ve a Aplicaciones —> Utilidades y abre Utilidad de Discos', 'Allez dans Applications —> Utilitaires et ouvrez Utilitaire de disque'),
    ('Click the HeadRush device, click First Aid, and then click Run', 'Clique no HeadRush, em Primeiros Socorros e depois em Executar',
     'Haz clic en el HeadRush, en Primeros Auxilios y luego en Ejecutar', 'Cliquez sur le HeadRush, sur S.O.S. puis sur Exécuter'),
    ('Open This PC or My Computer', 'Abra Este Computador', 'Abre Este equipo', 'Ouvrez Ce PC'),
    ('Right-click the HeadRush drive and click Properties', 'Botão direito na unidade HeadRush > Propriedades',
     'Clic derecho en la unidad HeadRush > Propiedades', 'Clic droit sur le lecteur HeadRush > Propriétés'),
    ('Click on the Tools tab, click Check and then Repair', 'Aba Ferramentas > Verificar e depois Reparar',
     'Pestaña Herramientas > Comprobar y luego Reparar', 'Onglet Outils > Vérifier puis Réparer'),
    ('## Synth Starcz', None, None, None),
    ('MODE: ', 'MODO: ', 'MODO: ', None),
    ('BANK: ', 'BANCO: ', 'BANCO: ', 'BANQUE: '),
    ('OCTAVE: ', 'OITAVA: ', 'OCTAVA: ', None),
    ('## Pagina 4 (mod v9.2)', None, None, None),
    ('Internal Storage', 'Memória Interna', 'Memoria Interna', 'Mémoire Interne'),
    ('Reading...', 'Lendo...', 'Leyendo...', 'Lecture...'),
    ('Used ', 'Usado ', 'Usado ', 'Utilisé '),
    (' of ', ' de ', ' de ', ' sur '),
    (' free', ' livre', ' libre', ' libre'),
    ('Trash', 'Lixeira', 'Papelera', 'Corbeille'),
    (' files)', ' arquivos)', ' archivos)', ' fichiers)'),
    (' file)', ' arquivo)', ' archivo)', ' fichier)'),
    ('Trash empty', 'Lixeira vazia', 'Papelera vacía', 'Corbeille vide'),
    ('Trash emptied', 'Lixeira esvaziada', 'Papelera vaciada', 'Corbeille vidée'),
    ('Empty Trash', 'Esvaziar', 'Vaciar', 'Vider'),
    ('USB transfer on: close it to empty', 'USB Transfer ligado: feche para esvaziar', 'USB Transfer activo: ciérralo para vaciar', 'USB Transfer actif : fermez-le pour vider'),
    ('Equal Volume', 'Volume Igual', 'Volumen Igual', 'Volume Égal'),
    ('same level between models', 'mesmo nível entre modelos', 'mismo nivel entre modelos', 'même niveau entre modèles'),
    ('Turn on', 'Ligar', 'Activar', 'Activer'),
    ('NAM engine off (crash guard)', 'Motor NAM desligado (proteção)', 'Motor NAM apagado (protección)', 'Moteur NAM coupé (protection)'),
    ('NAM engine off', 'Motor NAM desligado', 'Motor NAM apagado', 'Moteur NAM coupé'),
    ('NAM models: load a NAM block to read', 'Modelos NAM: use um bloco NAM', 'Modelos NAM: usa un bloque NAM', 'Modèles NAM : chargez un bloc NAM'),
    ('NAM models ', 'Modelos NAM ', 'Modelos NAM ', 'Modèles NAM '),
    (' | ready ', ' | prontos ', ' | listos ', ' | prêts '),
    (' missing)', ' faltando)', ' faltan)', ' manquants)'),
    ('Processor', 'Processador', 'Procesador', 'Processeur'),
    ('Core ', 'Núcleo ', 'Núcleo ', 'Cœur '),
    ('0 Screen', '0 Tela', '0 Pantalla', '0 Écran'),
    ('1 Audio', '1 Áudio', '1 Audio', '1 Audio'),
    ('3 IR/reserve', '3 IR/reserva', '3 IR/reserva', '3 IR/réserve'),
    ('System', 'Sistema', 'Sistema', 'Système'),
    ('Uptime ', 'Ligado há ', 'Encendido ', 'Allumé depuis '),
    ('Power in ', 'Fonte ', 'Fuente ', 'Alim. '),
    ('Recovery: hold the first two footswitches while powering on to reflash the firmware.',
     'Recuperação: ligue segurando os 2 primeiros footswitches.',
     'Recuperación: enciende con los 2 primeros footswitches pulsados.',
     'Récupération : allumez en maintenant les 2 premiers footswitches.'),
    ('Language', 'Idioma', 'Idioma', 'Langue'),
    ('Restart to apply', 'Reinicie para aplicar', 'Reinicia para aplicar', 'Redémarrez pour appliquer'),
    ('Restart', 'Reiniciar', 'Reiniciar', 'Redémarrer'),
]

# (max bytes, ingles, pt, es, fr): textos C++ de espaco fixo
FIXOS = [
    (15, 'GLOBAL SETTINGS', 'CONFIG. GERAIS', 'AJUSTES GRALES', 'RÉGLAGES'),
    (14, 'RESET SETTINGS', 'RESETAR CONFIG', 'RESET AJUSTES', 'RAZ RÉGLAGES'),
    (15, 'DISCARD CHANGES', 'DESCARTAR', 'DESCARTAR', 'ANNULER MODIF.'),
    (11, 'LOCK SCREEN', 'BLOQ. TELA', 'BLOQ. PANT.', 'VERROUILLER'),
    (7, 'NEW RIG', 'NOVO', 'NUEVO', 'NOUVEAU'),
    (11, 'DELETE RIG', 'APAGAR RIG', 'BORRAR RIG', 'SUPPR. RIG'),
    (15, 'EDIT RIG NAME', 'NOME DO RIG', 'NOMBRE RIG', 'NOM DU RIG'),
    (15, 'Save as new Rig', 'Salvar Rig novo', 'Guardar Rig', 'Nouveau Rig'),
    (11, 'NEW SETLIST', 'NOVA LISTA', 'NUEVA LISTA', 'NOUV. LISTE'),
    (19, 'EDIT SETLIST NAME', 'NOME DO SETLIST', 'NOMBRE SETLIST', 'NOM DU SETLIST'),
    (11, 'SORT A-Z', 'A-Z', 'A-Z', 'A-Z'),
    (11, 'SORT Z-A', 'Z-A', 'Z-A', 'Z-A'),
    (11, 'SORT COLOR', 'POR COR', 'POR COLOR', 'COULEUR'),
    (15, 'SORT COLOR REV', 'POR COR INV.', 'POR COLOR INV.', 'COULEUR INV.'),
    (11, 'NO FILES', 'VAZIO', 'VACÍO', 'VIDE'),
    (7, 'NO NAME', 'S/ NOME', 'S/NOMBR', 'SANSNOM'),
    (7, 'BUSY...', 'AGUARDE', 'ESPERA', 'ATTENTE'),
    (15, '(Hold For Exit)', '(Segure: Sair)', '(Pulsa: Salir)', '(Maintenir)'),
    (15, 'ARE YOU SURE?', 'TEM CERTEZA?', '¿SEGURO?', 'SÛR ?'),
    (19, 'SHUT DOWN HEADRUSH?', 'DESLIGAR?', '¿APAGAR?', 'ÉTEINDRE ?'),
    (31, 'SHUT DOWN AND UPDATE FIRMWARE?', 'DESLIGAR E ATUALIZAR FIRMWARE?', '¿APAGAR Y ACTUALIZAR?', 'ÉTEINDRE ET METTRE À JOUR ?'),
    (51, 'Do you really want to reset your Global Settings?', 'Resetar mesmo as Configurações Gerais?', '¿Resetear de verdad los Ajustes Generales?', 'Réinitialiser les Réglages Généraux ?'),
    (43, 'Do you really want to discard all changes?', 'Descartar mesmo todas as alterações?', '¿Descartar de verdad todos los cambios?', 'Annuler vraiment toutes les modifs ?'),
    (39, 'Do you really want to delete Rig "%1"?', 'Apagar mesmo o Rig "%1"?', '¿Borrar de verdad el Rig "%1"?', 'Supprimer vraiment le Rig "%1" ?'),
    (43, 'Do you really want to delete Setlist "%1"?', 'Apagar mesmo o Setlist "%1"?', '¿Borrar de verdad el Setlist "%1"?', 'Supprimer vraiment le Setlist "%1" ?'),
    (51, "Do you really want to remove Rig '%1' from setlist?", "Tirar mesmo o Rig '%1' do setlist?", "¿Quitar de verdad el Rig '%1' del setlist?", "Retirer le Rig '%1' du setlist ?"),
    (39, 'DO YOU REALLY WANT TO DELETE PRESET?', 'APAGAR MESMO ESTE PRESET?', '¿BORRAR DE VERDAD ESTE PRESET?', 'SUPPRIMER VRAIMENT LE PRESET ?'),
    (35, 'Please, choose a name for a new Rig', 'Escolha um nome para o Rig novo', 'Elige un nombre para el Rig nuevo', 'Choisissez un nom pour le Rig'),
    (67, 'Rig with this name is already exist. Please, choose another name', 'Já existe um Rig com esse nome. Escolha outro nome.', 'Ya existe un Rig con ese nombre. Elige otro nombre.', 'Un Rig porte déjà ce nom. Choisissez un autre nom.'),
    (23, 'Could not load the loop', 'Loop não carregou', 'No se cargó el loop', 'Loop non chargé'),
    (43, ' because the sample rate is not supported.', ': sample rate não suportado.', ': sample rate no soportado.', ' : sample rate non supporté.'),
    (15, 'SAVE NEW LOOP', 'SALVAR LOOP', 'GUARDAR LOOP', 'SAUVER LOOP'),
    (11, 'SAVE LOOP', 'SALVAR', 'GUARDAR', 'SAUVER'),
    (11, 'SAVING...', 'SALVANDO', 'GUARDANDO', 'SAUVEG.'),
    (7, 'SAVE', 'SALV', 'GRAB', 'SAUV'),
    (7, 'CANCEL', 'CANC.', 'CANC.', 'ANNUL.'),
    (11, 'STOP LOOPER', 'PARAR LOOP', 'PARAR LOOP', 'STOP LOOP'),
    (35, 'THE LOADED LOOP HAS BEEN MODIFIED', 'O LOOP CARREGADO FOI ALTERADO', 'EL LOOP CARGADO FUE MODIFICADO', 'LE LOOP CHARGÉ A ÉTÉ MODIFIÉ'),
    (51, 'THE LOOPER SHOULD BE STOPPED BEFORE SAVING A LOOP', 'PARE O LOOPER ANTES DE SALVAR O LOOP', 'PARA EL LOOPER ANTES DE GUARDAR EL LOOP', 'ARRÊTEZ LE LOOPER AVANT DE SAUVER'),
    (11, 'RENAME LOOP', 'RENOMEAR', 'RENOMBRAR', 'RENOMMER'),
    (8, 'NEW LOOP', 'NOVO', 'NUEVO', 'NOUVEAU'),
    (11, 'LOAD LOOP', 'CARREGAR', 'CARGAR', 'CHARGER'),
    (15, 'EDIT LOOP NAME', 'NOME DO LOOP', 'NOMBRE LOOP', 'NOM DU LOOP'),
    (11, 'DELETE LOOP', 'APAGAR LOOP', 'BORRAR LOOP', 'SUPPR. LOOP'),
    (15, 'REPLACE LOOP', 'SUBSTITUIR', 'REEMPLAZAR', 'REMPLACER'),
    (55, 'LOADING WILL REPLACE YOUR EXISTING LOOP. ARE YOU SURE?', 'CARREGAR VAI SUBSTITUIR O LOOP ATUAL. TEM CERTEZA?', 'CARGAR REEMPLAZARÁ EL LOOP ACTUAL. ¿SEGURO?', 'CHARGER REMPLACERA LE LOOP ACTUEL. SÛR ?'),
    (35, 'DO YOU REALLY WANT TO DELETE LOOP "', 'APAGAR MESMO O LOOP "', '¿BORRAR DE VERDAD EL LOOP "', 'SUPPRIMER VRAIMENT LE LOOP "'),
    (15, '%1 HRS %2 MINS', '%1 H %2 MIN', '%1 H %2 MIN', '%1 H %2 MIN'),
    (10, 'Close Menu', 'Fechar', 'Cerrar', 'Fermer'),
    (3, 'Yes', 'Sim', 'Sí', 'Oui'),
    (3, 'No', 'Não', 'No', 'Non'),
    (999, 'The device was not shut down properly.\\nWould you like to restore the last state?',
     'O MX5 não foi desligado direito.\\nRestaurar o último estado?',
     'El MX5 no se apagó bien.\\n¿Restaurar el último estado?',
     "Le MX5 n'a pas été éteint correctement.\\nRestaurer le dernier état ?"),
]

QSTRING = {'Close Menu', 'Yes', 'No'}
LINGUAS = {'pt': ('PT-BR', 1), 'es': ('ESPAÑOL', 2), 'fr': ('FRANÇAIS', 3)}


def gera(cod):
    nome, k = LINGUAS[cod]
    linhas = ['TRADUÇÃO %s DA TELA DO HEADRUSH MX5 — MX5 VENENO v9.2 (gerada por traducoes_v92.py; edite a tabela, não este arquivo)' % nome,
              '=' * 72,
              'Termos técnicos comuns ficam em inglês (Rig, Preset, Tail, Input/Output, Level, Gain, Tuner, Looper...).',
              '', '#' * 72, '# PARTE 1 - TELAS', '#' * 72]
    for t in TELAS:
        en, tr = t[0], t[k]
        if en.startswith('## '):
            linhas += ['', en]
            continue
        if tr is None:
            continue
        linhas.append('"%s"  =>  "%s"' % (en, tr))
    linhas += ['', '#' * 72, '# PARTE 2 - AVISOS E MENUS INTERNOS (tamanho fixo)', '#' * 72]
    avisos = []
    for t in FIXOS:
        mx, en, tr = t[0], t[1], t[1 + k]
        if tr is None:
            continue
        tam = len(tr) if en in QSTRING else len(tr.encode('utf-8'))   # QString (UTF-16) conta letras
        lim = mx if en in QSTRING else min(mx, len(en.encode('utf-8')))   # char*: o MX5 mostra no maximo o tamanho do original
        if mx < 999 and tam > lim:
            avisos.append('%s: "%s" (%d > %d) fica em inglês' % (cod, tr, tam, lim))
            continue
        linhas.append(('[máx %d] ' % mx if mx < 999 else '') + '"%s"  =>  "%s"' % (en, tr))
    return '\n'.join(linhas) + '\n', avisos


if __name__ == '__main__':
    aq = os.path.dirname(os.path.abspath(__file__))
    for cod in LINGUAS:
        txt, av = gera(cod)
        open(os.path.join(aq, 'traducao_%s_v92.txt' % cod), 'w', encoding='utf-8', newline='\n').write(txt)
        for a in av:
            print('AVISO', a)
        print(cod, 'ok', txt.count('=>'), 'linhas')
