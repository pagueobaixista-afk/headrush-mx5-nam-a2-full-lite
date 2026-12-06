#!/bin/sh
# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
# nam-sync.sh [boot|transfer|deferred]  (v9: NAM A2 Pro no 8-Bit Crush)
# Chamado na partida (runevil) e toda vez que o drive USB e remontado (mount_usb_img: partida e
# saida da transferencia USB / Sync).
#  1) .nam sem prefixo "NNN - " ganha o proximo numero livre (vai para o fim da lista)
#  2) .nam que nao e um modelo valido (arquivo truncado, vazio, nao-JSON) vai para NAM/_com_defeito
#  3) rigs: se a posicao de um modelo mudou (ex.: apagaram um do meio), o Resample do 8-Bit Crush
#     (NAM A2 Pro) nos rigs salvos e corrigido para continuar no MESMO modelo (com copia do banco antes)
#  4) um preset do 8-Bit Crush por modelo (nome = arquivo sem .nam, Resample = posicao/1000 (1 clique = 1 modelo) na ordem
#     alfabetica, a mesma do libnam_hook), tudo neutro: INPUT/OUTPUT 0 dB, EQ plano, BLEND 100%,
#     gate em -60 dB (valor guardado -30; a v9.6 aplica 30 dB abaixo), NAM A2 em FULL (Bit Mode A). Sem nivelamento de volume (cada um ajusta).
#     Presets "NNN - ..." sem arquivo sao removidos; os "NNN - ..." antigos do Anxiety OD (v7) tambem
#  5) com o aplicativo aberto (saida da transferencia USB) so os passos 1 e 2 rodam na hora: o
#     aplicativo regrava o banco a partir da memoria ao terminar o proprio Sync, e o que fosse
#     gravado antes disso se perderia. Os passos 3 e 4 rodam depois, num processo separado
#     (modo deferred) que espera o banco parar; se algo mudou, ele reinicia o aplicativo
# Nunca impede a partida: qualquer falha so encerra este script. Registro em /tmp/nam_sync.log.
# Opcoes, em arquivos na pasta NAM do drive:
#   nam_sync_off.txt      desliga tudo        nam_restart_off.txt   desliga so o reinicio
#   (o script escreve NAM/nam_sync_relatorio.txt quando muda alguma coisa)
MODE=${1:-boot}
unset LD_PRELOAD   # chamado de dentro do Evil herdaria o libnam_preload em cada comando
for _q in $(awk -F: '/ff580000.usb/ {gsub(/ /,"",$1); print $1}' /proc/interrupts 2>/dev/null); do echo 8 > /proc/irq/$_q/smp_affinity 2>/dev/null; done   # USB no nucleo 3 (v9.2)
# Idioma da tela (v9.2, pagina 4 do Global Settings): "pt", "es" ou "fr" em /media/az01-internal/Evil/mx5mod_lang monta, so na
# partida e antes do aplicativo abrir, uma copia traduzida do Evil por cima do original (bind mount; nada e gravado
# no firmware). A copia e feita uma vez a partir do Evil original + patch e conferida por SHA1. Protecao: se o
# aplicativo nao chegar a 1 minuto rodando em 2 partidas seguidas (o hook apaga o contador), volta ao ingles.
if [ "$MODE" = boot ]; then
	LANGF=/media/az01-internal/Evil/mx5mod_lang; LD=/media/az01-internal/Evil/lang
	rm -f /tmp/mx5_lang_ativo
	L=$(cat $LANGF 2>/dev/null | tr -cd 'a-z')
	case "$L" in pt|es|fr) ;; *) L= ;; esac
	LP=/usr/Evil/Scripts/mx5-lang-$L
	if [ -n "$L" ] && [ -f $LP.patch ] && [ -x /usr/Evil/Scripts/mx5-aplica ] && ! grep -q " /usr/Evil/Evil " /proc/mounts; then
		n=$(cat $LD/tentativas 2>/dev/null || echo 0)
		if [ "$n" -ge 2 ]; then
			echo "idioma: 2 partidas sem confirmar, volta ao ingles"; rm -f $LANGF $LD/tentativas
		else
			mkdir -p $LD; want=$(cat $LP.sha1)
			for o in $LD/Evil_*; do [ -e "$o" ] && [ "$o" != "$LD/Evil_$L" ] && rm -f "$o"; done   # so a copia do idioma atual (52 MB cada)
			if [ "$(sha1sum $LD/Evil_$L 2>/dev/null | cut -d' ' -f1)" != "$want" ]; then
				rm -f $LD/Evil_$L; cp /usr/Evil/Evil $LD/Evil_$L.tmp && /usr/Evil/Scripts/mx5-aplica $LD/Evil_$L.tmp $LP.patch >/dev/null && chmod 755 $LD/Evil_$L.tmp && mv $LD/Evil_$L.tmp $LD/Evil_$L
			fi
			if [ -n "$want" ] && [ "$(sha1sum $LD/Evil_$L 2>/dev/null | cut -d' ' -f1)" = "$want" ]; then
				echo $((n + 1)) > $LD/tentativas; sync
				mount --bind $LD/Evil_$L /usr/Evil/Evil && echo $L > /tmp/mx5_lang_ativo && echo "idioma: $L"
			else
				echo "idioma: copia traduzida nao confere, fica ingles"; rm -f $LD/Evil_$L $LD/Evil_$L.tmp
			fi
		fi
	fi
fi
# Manual/FAQ do mod (v9.6): copia MX5_VENENO_MANUAL_* do firmware para a raiz do drive "HeadRush" quando falta ou mudou.
# So mexe nesses arquivos (nomes fixos); nada do usuario e apagado.
if [ "$MODE" = boot ] && [ -d /media/az01-internal/Evil/usb_mnt ]; then
	for f in /usr/Evil/Scripts/MX5_VENENO_MANUAL_*; do
		[ -f "$f" ] || continue; d="/media/az01-internal/Evil/usb_mnt/${f##*/}"
		[ "$(sha1sum "$f" | cut -d' ' -f1)" = "$(sha1sum "$d" 2>/dev/null | cut -d' ' -f1)" ] && continue
		cp "$f" "$d.tmp" 2>/dev/null && mv "$d.tmp" "$d" && echo "manual: ${f##*/}" || rm -f "$d.tmp"
	done
fi
# IRs que os rigs salvos usam e nao existem mais no drive (v9.2): lista em /tmp/mx5_ir_faltando (uma linha
# "IR<TAB>rig"); a pagina 4 mostra a contagem. Em segundo plano, so leitura do banco, nao atrasa a partida.
if [ "$MODE" = boot ] || [ "$MODE" = transfer ]; then
	(
		IRD="/media/az01-internal/Evil/usb_mnt/Impulse Responses"; Q=/usr/Evil/Scripts/mx5bridge-sqlite3
		DBF=${NAM_SYNC_DB:-/media/az01-internal/Evil/evil.db}; O=/tmp/mx5_ir_faltando
		[ -d "$IRD" ] && [ -x "$Q" ] || exit 0
		find "$IRD" -iname '*.wav' | sed 's#.*/##; s#\.[wW][aA][vV]$##' | tr 'A-Z' 'a-z' | sort -u > $O.irs
		"$Q" -cmd ".timeout 4000" -separator '	' "file:$DBF?mode=ro" "select name, content from rigs" 2>/dev/null |
		while IFS='	' read -r n c; do
			echo "$c" | grep -o '\[name\]([^)]*)' | sed 's/^\[name\](//; s/)$//' | sort -u | while read -r ir; do
				[ -n "$ir" ] && ! grep -qixF "$ir" $O.irs && printf '%s\t%s\n' "$ir" "$n"
			done
		done | sort -u > $O.tmp
		mv $O.tmp $O; rm -f $O.irs
	) </dev/null >/dev/null 2>&1 &
fi
SIG=/tmp/nam_sync.sig
NAM=${NAM_SYNC_DIR:-/media/az01-internal/Evil/usb_mnt/NAM}
DB=${NAM_SYNC_DB:-/media/az01-internal/Evil/evil.db}
STATE=${NAM_SYNC_STATE:-/media/az01-internal/Evil/nam_sync.state}
# v9.2: o Evil nao aceita Resample abaixo de 0,003 -> modelo N fica em (N+3)/1000; este arquivo marca rigs ja migrados
OFSF=${NAM_SYNC_OFS:-/media/az01-internal/Evil/mx5mod_ofs3}; OFS0=0; [ -f "$OFSF" ] && OFS0=3
BAK=${NAM_SYNC_BAK:-/media/az01-internal/Evil/nam_sync_antes_dos_rigs.db}
SQL=/usr/Evil/Scripts/mx5bridge-sqlite3
T=/tmp/nam_sync.$$
# Migracao do BDDI na partida, antes de abrir o Evil, inclusive sem modelos NAM.
# A marca faz parte da transacao e acompanha restauracoes do proprio banco.
BDDI_SQL=/usr/Evil/Scripts/bddi_presets.sql
if [ "$MODE" = boot ] && [ "${NAM_SYNC_DRY:-0}" != 1 ] && [ -f "$DB" ] && [ -r "$BDDI_SQL" ] && [ -x "$SQL" ]; then
    if [ "$("$SQL" -readonly "$DB" "select count(*) from settings where id='16ba024c-3b28-479c-a994-2a08faf29465'")" = 0 ]; then
        bddi_backup=$(mktemp "$DB.antes_bddi_v2.XXXXXX") &&
        "$SQL" -bail -cmd ".timeout 4000" -readonly "$DB" ".backup '$bddi_backup'" &&
        [ "$("$SQL" -readonly "$bddi_backup" 'pragma quick_check')" = ok ] &&
        "$SQL" -bail -cmd ".timeout 4000" "$DB" < "$BDDI_SQL" &&
        echo "BDDI v2: banco migrado, backup em $bddi_backup" ||
        echo "BDDI v2: migracao pendente, conferir o backup e o banco"
    fi
fi
# Banco V3C com marca propria, inclusive em aparelhos que ja receberam o V2.
BDDI_V3C_SQL=/usr/Evil/Scripts/bddi_v3c_presets.sql
if [ "$MODE" = boot ] && [ "${NAM_SYNC_DRY:-0}" != 1 ] && [ -f "$DB" ] && [ -r "$BDDI_V3C_SQL" ] && [ -x "$SQL" ]; then
    if [ "$("$SQL" -readonly "$DB" "select count(*) from settings where id='dfc55b08-fd87-5d8b-9709-efc480622812'")" = 0 ]; then
        bddi_v3c_backup=$(mktemp "$DB.antes_bddi_v3c.XXXXXX") &&
        "$SQL" -bail -cmd ".timeout 4000" -readonly "$DB" ".backup '$bddi_v3c_backup'" &&
        [ "$("$SQL" -readonly "$bddi_v3c_backup" 'pragma quick_check')" = ok ] &&
        "$SQL" -bail -cmd ".timeout 4000" "$DB" < "$BDDI_V3C_SQL" &&
        echo "BDDI V3C: banco migrado, backup em $bddi_v3c_backup" ||
        echo "BDDI V3C: migracao pendente, conferir o backup e o banco"
    fi
fi
# B Dist 7000 vX: banco metal (12 presets); troca so os presets antigos do mod iguais ao original. Uma vez so.
BVX_SQL=/usr/Evil/Scripts/b7000vx_presets.sql
if [ "$MODE" = boot ] && [ "${NAM_SYNC_DRY:-0}" != 1 ] && [ -f "$DB" ] && [ -r "$BVX_SQL" ] && [ -x "$SQL" ]; then
    if [ "$("$SQL" -readonly "$DB" "select count(*) from settings where id='da7cd71a-e884-5c7a-a73d-4f0c06af7f88'")" = 0 ]; then
        bvx_backup=$(mktemp "$DB.antes_b7000vx.XXXXXX") &&
        "$SQL" -bail -cmd ".timeout 4000" -readonly "$DB" ".backup '$bvx_backup'" &&
        [ "$("$SQL" -readonly "$bvx_backup" 'pragma quick_check')" = ok ] &&
        "$SQL" -bail -cmd ".timeout 4000" "$DB" < "$BVX_SQL" &&
        echo "B Dist 7000 vX: banco migrado, backup em $bvx_backup" ||
        echo "B Dist 7000 vX: migracao pendente, conferir o backup e o banco"
    fi
fi
# v9.6: gate do NAM -60 dB. Migracao unica dos rigs/presets ajustados a mao (ver gate60.sql), antes de abrir o Evil.
GATE_SQL=/usr/Evil/Scripts/gate60.sql
if [ "$MODE" = boot ] && [ "${NAM_SYNC_DRY:-0}" != 1 ] && [ -f "$DB" ] && [ -r "$GATE_SQL" ] && [ -x "$SQL" ]; then
    if [ "$("$SQL" -readonly "$DB" "select count(*) from settings where id='7b0f6a52-96c1-4c1e-9b1a-6a3e6f0c9a60'")" = 0 ]; then
        gate_backup=$(mktemp "$DB.antes_gate60.XXXXXX") &&
        "$SQL" -bail -cmd ".timeout 4000" -readonly "$DB" ".backup '$gate_backup'" &&
        [ "$("$SQL" -readonly "$gate_backup" 'pragma quick_check')" = ok ] &&
        "$SQL" -bail -cmd ".timeout 4000" "$DB" < "$GATE_SQL" &&
        echo "gate60: rigs migrados, backup em $gate_backup" ||
        echo "gate60: migracao pendente, conferir o backup e o banco"
    fi
fi
[ -d "$NAM" ] && [ -f "$DB" ] && [ -x "$SQL" ] || { echo "nada a fazer (sem pasta NAM, banco ou sqlite)"; exit 0; }
[ -e "$NAM/nam_sync_off.txt" ] && { echo "desligado por nam_sync_off.txt"; exit 0; }

evil_pids() { for p in /proc/[0-9]*; do [ "$(cat "$p/comm" 2>/dev/null)" = "Evil" ] && echo "${p#/proc/}"; done; }

wait_quiet() {
	# espera o banco ficar parado (o aplicativo importa rigs/presets e regrava o banco no Sync)
	sleep 6; quiet=0; n=0; last=
	while [ $n -lt 180 ] && [ $quiet -lt 8 ]; do
		cur=$(ls -ln --full-time "$DB" "$DB-journal" 2>&1)
		if [ "$cur" = "$last" ] && [ ! -e "$DB-journal" ]; then quiet=$((quiet + 1)); else quiet=0; fi
		last=$cur; n=$((n + 1)); sleep 1
	done
	WAITED=$((n + 6))
}
restart_app() {
	echo "reiniciando o aplicativo"
	sync; mkdir -p /tmp/mx5bridge; touch /tmp/mx5bridge/restart
	for p in $(evil_pids); do kill -TERM $p; done
}
WAITED=0
[ "$MODE" = deferred ] && wait_quiet

echo "== $MODE $(date +%H:%M:%S)$([ $WAITED -gt 0 ] && echo " (esperou $WAITED s o banco parar)")"
( sleep 45; kill -9 $$ 2>/dev/null ) >/dev/null 2>&1 &
WD=$!
trap 'kill $WD 2>/dev/null; rm -f $T.*' EXIT
DRY=0; [ "$NAM_SYNC_DRY" = 1 ] && { DRY=1; echo "(simulacao: nada e gravado)"; }

listar() { ls -1 "$NAM" 2>/dev/null | grep -i '[.]nam$' | grep -v '^[.]_' | LC_ALL=C sort; }
q() { printf '%s' "$1" | sed "s/'/''/g"; }
say() { echo "$1"; echo "$1" >> $T.rep; }

listar > $T.lst
[ -s $T.lst ] || { echo "nenhum .nam"; exit 0; }

TARGET=-18; NIVELAR=0
if [ -f "$NAM/nam_sync.txt" ]; then
	v=$(tr -d '\r' < "$NAM/nam_sync.txt" | sed -n 's/^alvo=\(-\{0,1\}[0-9]\{1,2\}\)$/\1/p' | head -n 1)
	[ -n "$v" ] && TARGET=$v
	tr -d '\r' < "$NAM/nam_sync.txt" | grep -q '^nivelar=0$' && NIVELAR=0
fi

# 1) numerar os novos
max=-1
while IFS= read -r f; do
	case "$f" in [0-9][0-9][0-9]" - "*)
		n=$((1${f%% - *} - 1000)); [ $n -gt $max ] && max=$n ;;
	esac
done < $T.lst
ren=0
while IFS= read -r f; do
	case "$f" in [0-9][0-9][0-9]" - "*) continue ;; esac
	[ $max -ge 998 ] && { echo "sem numeros livres para: $f"; continue; }
	max=$((max + 1)); new=$(printf '%03d - %s' $max "$f")
	[ $DRY = 1 ] && { echo "numeraria: $new"; continue; }
	if [ ! -e "$NAM/$new" ] && mv "$NAM/$f" "$NAM/$new"; then say "numerado: $new"; ren=1; else echo "nao consegui numerar: $f"; fi
done < $T.lst
[ $ren -eq 1 ] && { sync; listar > $T.lst; }
cp $T.lst /tmp/mx5_nam_lista.txt 2>/dev/null   # [v10] nomes por numero para a tela do NAM (dois NAM no rig)

# 2) validar cada arquivo e ler o volume (metadata.loudness) -- uma unica chamada ao sqlite
while IFS= read -r f; do
	echo "select case when json_valid(x) then (json_extract(x,'\$.architecture') is not null and ifnull(json_type(x,'\$.config'),'') = 'object') else 0 end, case when json_valid(x) and json_type(x,'\$.metadata.loudness') in ('real','integer') then json_extract(x,'\$.metadata.loudness') else '' end, '$(q "$f")' from (select cast(readfile('$(q "$NAM/$f")') as text) x);"
done < $T.lst > $T.chk.sql
"$SQL" -separator '|' :memory: < $T.chk.sql > $T.chk 2>/dev/null
total=$(wc -l < $T.lst); lidos=$(wc -l < $T.chk); ruins=$(grep -c '^0|' $T.chk)
if [ "$lidos" != "$total" ]; then
	echo "validacao nao rodou ($lidos de $total): nenhum arquivo e descartado, volume nao e calculado"
	sed 's/^/1||/' $T.lst > $T.chk
elif [ "$ruins" -ge "$total" ]; then
	echo "validacao suspeita (todos reprovados): nenhum arquivo e descartado"
	sed -i 's/^0|/1|/' $T.chk
elif [ "$ruins" -gt 0 ]; then
	grep '^0|' $T.chk > $T.bad
	while IFS='|' read -r ok loud f; do
		if [ $DRY = 1 ]; then echo "com defeito (iria para NAM/_com_defeito): $f"
		elif mkdir -p "$NAM/_com_defeito" && mv "$NAM/$f" "$NAM/_com_defeito/$f"; then say "COM DEFEITO, movido para NAM/_com_defeito: $f"
		else echo "com defeito, mas nao consegui mover: $f"; fi
	done < $T.bad
	[ $DRY = 1 ] || sync
fi

# aplicativo aberto: agora so arquivos; o banco fica para o processo separado (ver passo 5 no topo)
if [ "$MODE" != deferred ] && [ $DRY = 0 ] && [ -n "$(evil_pids)" ]; then
	echo "aplicativo aberto: o banco sera atualizado quando ele terminar o Sync"
	rm -f /tmp/nam_sync.rep_files; [ -s $T.rep ] && cp $T.rep /tmp/nam_sync.rep_files
	setsid sh "$0" deferred >>/tmp/nam_sync.log 2>&1 </dev/null &
	exit 0
fi
if [ "$MODE" = deferred ] && [ -s /tmp/nam_sync.rep_files ]; then
	cat /tmp/nam_sync.rep_files >> $T.rep; rm -f /tmp/nam_sync.rep_files
fi

# 3) e 4) rigs e presets, numa transacao
{
	echo "create temp table cfg(t real, niv integer, ofs integer); insert into cfg values($TARGET, $NIVELAR, $OFS0);"
	echo "create temp table want(name text primary key collate nocase, pos integer, loud real, level integer default 50);"
	r=0
	grep '^1|' $T.chk > $T.good
	while IFS='|' read -r ok loud f; do
		[ $r -gt 255 ] && break
		echo "insert or ignore into want(name, pos, loud) values('$(q "${f%.*}")', $r, ${loud:-NULL});"
		r=$((r + 1))
	done < $T.good
	echo "create temp table old(name text primary key collate nocase, pos integer, level integer);"
	if [ -f "$STATE" ]; then
		r=0
		while IFS='|' read -r lvl name; do
			case "$lvl" in ''|*[!0-9]*) continue ;; esac
			echo "insert or ignore into old values('$(q "$name")', $r, $lvl);"
			r=$((r + 1))
		done < "$STATE"
	fi
	cat <<'SQLEOF'
create temp table lv(level integer, cdb integer);
insert into lv values (1,-3398),(2,-2796),(3,-2444),(4,-2194),(5,-2000),(6,-1842),(7,-1708),(8,-1592),(9,-1489),(10,-1398),(11,-1315),(12,-1240),(13,-1170),(14,-1106),(15,-1046),(16,-990),(17,-937),(18,-887),(19,-840),(20,-796),(21,-754),(22,-713),(23,-674),(24,-638),(25,-602),(26,-568),(27,-535),(28,-504),(29,-473),(30,-444),(31,-415),(32,-388),(33,-361),(34,-335),(35,-310),(36,-285),(37,-262),(38,-238),(39,-216),(40,-194),(41,-172),(42,-151),(43,-131),(44,-111),(45,-92),(46,-72),(47,-54),(48,-35),(49,-18);
update want set level = case
	when (select niv from cfg) = 0 or loud is null then 50
	when (select t from cfg) - loud >= 0 then min(100, cast(50 + ((select t from cfg) - loud) / 12.0 * 50 + 0.5 as integer))
	else (select level from lv order by abs(cdb - ((select t from cfg) - want.loud) * 100) limit 1) end;
create temp table log(m text);
-- o estado guardado so vale se bate com os presets que estao no banco (senao: banco restaurado etc.)
create temp table st as select
	(select count(*) from old) > 0 and
	(select count(*) from blocks b join old o on o.name = b.name where b.type = '8-BIT CRUSH' and json_valid(b.content)
		and abs(ifnull(json_extract(b.content, '$.data."8-Bit Crush".children.Resampling.value'), -9) * 1000 - o.pos - (select ofs from cfg)) > 0.5) * 10 <= (select count(*) from old) as ok;
create temp table fix as
	select r.id id, r.name rn, j.fullkey p, o.name mn, o.pos op, w.pos np,
		row_number() over (partition by r.id order by j.fullkey) k
	from rigs r, json_tree(r.content) j
	join old o on o.pos = cast(j.atom * 1000 + 0.5 as integer) - (select ofs from cfg)
	left join want w on w.name = o.name
	where (select ok from st) and json_valid(r.content) and j.key = 'value' and j.type in ('integer', 'real')
		and j.path glob '$.data.Patch.children."8-Bit Crush*".children.Resampling'
		and (w.pos is null or w.pos != o.pos or (select ofs from cfg) != 3);
begin immediate;
insert into log select 'estado guardado nao bate com o banco: rigs nao foram mexidos' where (select count(*) from old) > 0 and not (select ok from st);
insert into log select 'rig corrigido: ' || rn || ': ' || mn || ' (modelo ' || op || ' -> ' || np || ')' from fix where np is not null;
insert into log select 'ATENCAO rig ' || rn || ' usa um modelo que saiu da pasta: ' || mn || ' (modelo ' || op || ')' from fix where np is null;
update rigs set content = json_set(content, (select p from fix f where f.id = rigs.id and f.k = 1 and f.np is not null), (select (np + 3) / 1000.0 from fix f where f.id = rigs.id and f.k = 1 and f.np is not null)) where id in (select id from fix where k = 1 and np is not null);
update rigs set content = json_set(content, (select p from fix f where f.id = rigs.id and f.k = 2 and f.np is not null), (select (np + 3) / 1000.0 from fix f where f.id = rigs.id and f.k = 2 and f.np is not null)) where id in (select id from fix where k = 2 and np is not null);
update rigs set content = json_set(content, (select p from fix f where f.id = rigs.id and f.k = 3 and f.np is not null), (select (np + 3) / 1000.0 from fix f where f.id = rigs.id and f.k = 3 and f.np is not null)) where id in (select id from fix where k = 3 and np is not null);
update rigs set content = json_set(content, (select p from fix f where f.id = rigs.id and f.k = 4 and f.np is not null), (select (np + 3) / 1000.0 from fix f where f.id = rigs.id and f.k = 4 and f.np is not null)) where id in (select id from fix where k = 4 and np is not null);
insert into log select 'preset removido: ' || name from blocks where type = '8-BIT CRUSH'
	and name glob '[0-9][0-9][0-9] - *' and name not in (select name from want);
delete from blocks where type = '8-BIT CRUSH'
	and name glob '[0-9][0-9][0-9] - *' and name not in (select name from want);
-- presets de fabrica do 8-Bit Crush nao servem para o NAM A2 Pro (so estes nomes; os do usuario ficam)
insert into log select 'preset de fabrica do 8-Bit Crush removido: ' || name from blocks where type = '8-BIT CRUSH'
	and name in ('+A DEFAULT','+B DEFAULT','+C DEFAULT','+D DEFAULT','+E DEFAULT','+F DEFAULT','+G DEFAULT','+H DEFAULT','+I DEFAULT','+RECTIFY DEFAULT','REPOSSESED','RESAMPLE 1','RESAMPLE 2','RESO CRUSH');
delete from blocks where type = '8-BIT CRUSH'
	and name in ('+A DEFAULT','+B DEFAULT','+C DEFAULT','+D DEFAULT','+E DEFAULT','+F DEFAULT','+G DEFAULT','+H DEFAULT','+I DEFAULT','+RECTIFY DEFAULT','REPOSSESED','RESAMPLE 1','RESAMPLE 2','RESO CRUSH');
-- a v7 guardava os presets do NAM no Anxiety OD; na v8 ele voltou a ser o pedal original
insert into log select 'preset antigo do Anxiety OD (NAM da v7) removido: ' || name from blocks where type = 'ANXIETY OD'
	and name glob '[0-9][0-9][0-9] - *' and name in (select name from want);
delete from blocks where type = 'ANXIETY OD' and name glob '[0-9][0-9][0-9] - *' and name in (select name from want);
insert into log select 'posicao mudou: ' || b.name || ' -> modelo ' || w.pos from blocks b join want w on w.name = b.name
	where b.type = '8-BIT CRUSH' and json_valid(b.content)
	and abs(ifnull(json_extract(b.content, '$.data."8-Bit Crush".children.Resampling.value'), -9) * 1000 - w.pos - 3) > 0.5;
update blocks set content = json_set(content, '$.data."8-Bit Crush".children.Resampling.value',
		(select (pos + 3) / 1000.0 from want w where w.name = blocks.name))
	where type = '8-BIT CRUSH' and json_valid(content) and name in (select name from want)
	and abs(ifnull(json_extract(content, '$.data."8-Bit Crush".children.Resampling.value'), -9) * 1000
		- 3 - (select pos from want w where w.name = blocks.name)) > 0.5;
insert into log select 'novo preset: ' || name || ' (modelo ' || pos || ')' from want
	where name not in (select name from blocks where type = '8-BIT CRUSH');
insert into blocks (id, type, name, content, is_readonly)
	select lower(hex(randomblob(4)) || '-' || hex(randomblob(2)) || '-4' || substr(hex(randomblob(2)), 2) || '-a'
		|| substr(hex(randomblob(2)), 2) || '-' || hex(randomblob(6))), '8-BIT CRUSH', name,
		'{"data":{"8-Bit Crush":{"childorder":["Freq","Q","Drive","FXOut","Mix","ThresholdExp","ThresholdComp","Resampling","AntiAliasing","Mode","BitGainScale","Bit1","Bit2","Bit3","Bit4","Bit5","Bit6","Bit7","Bit8"],"children":{'
		|| '"AntiAliasing":{"type":0,"value":50},"Bit1":{"string":"Thru","type":4},"Bit2":{"string":"Thru","type":4},"Bit3":{"string":"Thru","type":4},"Bit4":{"string":"Thru","type":4},"Bit5":{"string":"Thru","type":4},"Bit6":{"string":"Thru","type":4},"Bit7":{"string":"Thru","type":4},"Bit8":{"string":"Thru","type":4},'
		|| '"BitGainScale":{"type":0,"value":50},"Drive":{"type":0,"value":6},"FXOut":{"type":0,"value":-12},"Freq":{"type":0,"value":500},"Mix":{"type":0,"value":100},"Mode":{"string":"A","type":4},"Q":{"type":0,"value":50},'
		|| '"Resampling":{"type":0,"value":' || ((pos + 3) / 1000.0) || '},"ThresholdComp":{"type":0,"value":-15},"ThresholdExp":{"type":0,"value":-30}}}},"info":{"version":"1.0.9"}}', 0
	from want where name not in (select name from blocks where type = '8-BIT CRUSH');
-- v9.1: o Drop Starcz mora no Panner; saem os presets de fabrica do Panner e entram os do Drop Starcz
insert into log select 'preset de fabrica do Panner removido: ' || name from blocks where type = 'PANNER' and name in ('+DEFAULT','MACHINE','PING PONG','STEREO FAKE','VIBRO');
delete from blocks where type = 'PANNER' and name in ('+DEFAULT','MACHINE','PING PONG','STEREO FAKE','VIBRO');
create temp table dn(nm text, ct text);
insert into dn values
	('+ DROP 1','{"data":{"Panner":{"childorder":["Sync","Pan","Delay","Rate","Shape","Depth"],"children":{"Delay":{"type":0,"value":0},"Depth":{"type":0,"value":0.0},"Pan":{"type":0,"value":-100},"Rate":{"type":0,"value":0.1},"Shape":{"type":0,"value":50},"Sync":{"state":false,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('+ DROP 2','{"data":{"Panner":{"childorder":["Sync","Pan","Delay","Rate","Shape","Depth"],"children":{"Delay":{"type":0,"value":0},"Depth":{"type":0,"value":9.091},"Pan":{"type":0,"value":-100},"Rate":{"type":0,"value":0.1},"Shape":{"type":0,"value":50},"Sync":{"state":false,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('+ DROP 3','{"data":{"Panner":{"childorder":["Sync","Pan","Delay","Rate","Shape","Depth"],"children":{"Delay":{"type":0,"value":0},"Depth":{"type":0,"value":18.182},"Pan":{"type":0,"value":-100},"Rate":{"type":0,"value":0.1},"Shape":{"type":0,"value":50},"Sync":{"state":false,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('+ DROP 4','{"data":{"Panner":{"childorder":["Sync","Pan","Delay","Rate","Shape","Depth"],"children":{"Delay":{"type":0,"value":0},"Depth":{"type":0,"value":27.273},"Pan":{"type":0,"value":-100},"Rate":{"type":0,"value":0.1},"Shape":{"type":0,"value":50},"Sync":{"state":false,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('+ DROP 5','{"data":{"Panner":{"childorder":["Sync","Pan","Delay","Rate","Shape","Depth"],"children":{"Delay":{"type":0,"value":0},"Depth":{"type":0,"value":36.364},"Pan":{"type":0,"value":-100},"Rate":{"type":0,"value":0.1},"Shape":{"type":0,"value":50},"Sync":{"state":false,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('+ DROP 7','{"data":{"Panner":{"childorder":["Sync","Pan","Delay","Rate","Shape","Depth"],"children":{"Delay":{"type":0,"value":0},"Depth":{"type":0,"value":54.545},"Pan":{"type":0,"value":-100},"Rate":{"type":0,"value":0.1},"Shape":{"type":0,"value":50},"Sync":{"state":false,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('+ OITAVA ABAIXO','{"data":{"Panner":{"childorder":["Sync","Pan","Delay","Rate","Shape","Depth"],"children":{"Delay":{"type":0,"value":0},"Depth":{"type":0,"value":100.0},"Pan":{"type":0,"value":-40},"Rate":{"type":0,"value":0.3},"Shape":{"type":0,"value":50},"Sync":{"state":false,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DJENT -2','{"data":{"Panner":{"childorder":["Sync","Pan","Delay","Rate","Shape","Depth"],"children":{"Delay":{"type":0,"value":0},"Depth":{"type":0,"value":9.091},"Pan":{"type":0,"value":20},"Rate":{"type":0,"value":1.1},"Shape":{"type":0,"value":70},"Sync":{"state":false,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DJENT -4','{"data":{"Panner":{"childorder":["Sync","Pan","Delay","Rate","Shape","Depth"],"children":{"Delay":{"type":0,"value":0},"Depth":{"type":0,"value":27.273},"Pan":{"type":0,"value":20},"Rate":{"type":0,"value":1.1},"Shape":{"type":0,"value":70},"Sync":{"state":false,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DJENT -5','{"data":{"Panner":{"childorder":["Sync","Pan","Delay","Rate","Shape","Depth"],"children":{"Delay":{"type":0,"value":0},"Depth":{"type":0,"value":36.364},"Pan":{"type":0,"value":20},"Rate":{"type":0,"value":1.1},"Shape":{"type":0,"value":70},"Sync":{"state":false,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('INDUSTRIAL -4','{"data":{"Panner":{"childorder":["Sync","Pan","Delay","Rate","Shape","Depth"],"children":{"Delay":{"type":0,"value":0},"Depth":{"type":0,"value":27.273},"Pan":{"type":0,"value":60},"Rate":{"type":0,"value":0.4},"Shape":{"type":0,"value":100},"Sync":{"state":false,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('TCHUG MAX -4','{"data":{"Panner":{"childorder":["Sync","Pan","Delay","Rate","Shape","Depth"],"children":{"Delay":{"type":0,"value":0},"Depth":{"type":0,"value":27.273},"Pan":{"type":0,"value":100},"Rate":{"type":0,"value":2.9},"Shape":{"type":0,"value":60},"Sync":{"state":false,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SUB PESADO -4','{"data":{"Panner":{"childorder":["Sync","Pan","Delay","Rate","Shape","Depth"],"children":{"Delay":{"type":0,"value":0},"Depth":{"type":0,"value":27.273},"Pan":{"type":0,"value":-60},"Rate":{"type":0,"value":0.1},"Shape":{"type":0,"value":30},"Sync":{"state":false,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('PALHETA SECA -4','{"data":{"Panner":{"childorder":["Sync","Pan","Delay","Rate","Shape","Depth"],"children":{"Delay":{"type":0,"value":0},"Depth":{"type":0,"value":27.273},"Pan":{"type":0,"value":-10},"Rate":{"type":0,"value":5.9},"Shape":{"type":0,"value":85},"Sync":{"state":false,"type":1}}}},"info":{"version":"1.0.9"}}');
insert into log select 'novo preset do Drop Starcz: ' || nm from dn where nm not in (select name from blocks where type = 'PANNER');
insert into blocks (id, type, name, content, is_readonly)
	select lower(hex(randomblob(4)) || '-' || hex(randomblob(2)) || '-4' || substr(hex(randomblob(2)), 2) || '-a'
		|| substr(hex(randomblob(2)), 2) || '-' || hex(randomblob(6))), 'PANNER', nm, ct, 0
	from dn where nm not in (select name from blocks where type = 'PANNER');
-- v9.2: o Synth Starcz mora no Smart Harm; saem os 20 presets de fabrica do harmonizador e entram os do synth
insert into log select 'preset de fabrica do Smart Harm removido: ' || name from blocks where type = 'SMART HARM' and name in ('ANSWER 5TH + 7TH','ANSWER 5TH + OCT','DETUNED FIFTH','DETUNED OCT','ECHO FIFTH + FOURTH','ECHO FIFTH','ECHO LOW','ECHO OCT + FOURTH','ECHO TRIAD','FIFTH + OCTAVE','FIFTH + SEVENTH','FIFTH LOW & HIGH','FIFTH','GLIDE THIRD','GLIDE','LOW OCTAVE + FIFTH','OCTAVE','THIRD','TRIAD','DB RISER SIRENE','RD SKRILLA');
delete from blocks where type = 'SMART HARM' and name in ('ANSWER 5TH + 7TH','ANSWER 5TH + OCT','DETUNED FIFTH','DETUNED OCT','ECHO FIFTH + FOURTH','ECHO FIFTH','ECHO LOW','ECHO OCT + FOURTH','ECHO TRIAD','FIFTH + OCTAVE','FIFTH + SEVENTH','FIFTH LOW & HIGH','FIFTH','GLIDE THIRD','GLIDE','LOW OCTAVE + FIFTH','OCTAVE','THIRD','TRIAD','DB RISER SIRENE','RD SKRILLA');
delete from blocks where type = 'SMART HARM' and (name like 'RD %' or name = 'MASSIVO RIDDIM');   -- banco RIDDIM virou STARCZ (prefixo SZ)
create temp table sn(nm text, ct text);
insert into sn values
	('+DEFAULT','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"2nd","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('CL FUNK MOOG','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"2nd","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('CL ARP FUNK','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"3rd","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('CL PLUCK SYNTHPOP','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"4th","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('CL LEAD 80S','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"5th","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('CL NEW WAVE OITAVAS','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"6th","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('CL GRAVE COM GLIDE','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"7th","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('CL SAW SQUELCH','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"Oct","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('CL SQUARE + SUB','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"7th Low","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('CL AUTO FILTRO','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"6th Low","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('CL PWM','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"5th Low","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('CL ACID 303','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"4th Low","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('CL PAD ARCO','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"3rd Low","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('CL SUB GORDO','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"2nd Low","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('CL ONDA ANALOGICA','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"Oct Down","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DB WOBBLE REESE','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"2nd","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DB WUB FRASEADO','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"3rd","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DB HARDSTYLE KICK','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"4th","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DB RAWSTYLE KICK','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"5th","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DB TALK','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"6th","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DB YOI','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"7th","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DB GROWL','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"Oct","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DB NEURO','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"7th Low","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DB SCREECH','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"6th Low","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DB WOOP','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"5th Low","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DB LAZER','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"4th Low","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DB SKRILLA','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"3rd Low","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DB 808 DROP','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"2nd Low","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('DB STUTTER','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"Oct Down","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SZ WIBBLER WUB','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"2nd","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SZ VII WUB','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"3rd","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SZ FLANJET','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"4th","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SZ FUTURE RIDDIM','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"5th","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SZ APHEX','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"6th","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SZ JUG','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"7th","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SZ YOY','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"Oct","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SZ TEAROUT GUN','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"7th Low","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SZ SUSTAIN VIBRATO','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"6th Low","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SZ YOINK','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"5th Low","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SZ COLOR YOINK','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"4th Low","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SZ RIDDIM SQUARE','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"3rd Low","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SZ TEAROUT GROWL','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"2nd Low","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SZ FLANGE REESE','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"0","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"Oct Down","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('MASSIVO REESE','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"1/4","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"2nd","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Mixo","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('MASSIVO STARCZ','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"1/4","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"3rd Low","type":4},"Pitch2":{"string":"4th","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Whole","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('FUNK SUB','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"1/8","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"2nd","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-6.0},"Scale":{"string":"Dori","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('KICK SUB PESADO','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"1/2","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"4th","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('SUB OITAVA PURO','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"0","type":4},"Delay2":{"string":"1/2","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"2nd Low","type":4},"Pitch2":{"string":"2nd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Whole","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('WOBBLE LENTO 1/4','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/4","type":4},"Delay2":{"string":"1/8","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"2nd","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('WOBBLE RAPIDO 1/16','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/16","type":4},"Delay2":{"string":"1/8","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"2nd","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Maj","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}'),
	('GROWL SUJO','{"data":{"Smart Harm":{"childorder":["Scale","Pitch1","Pitch2","Key","Detune1","Detune2","Mix","Pitch2Vol","Glide","Delay1","Delay2","Sync","Learn"],"children":{"Delay1":{"string":"1/8","type":4},"Delay2":{"string":"1/8","type":4},"Detune1":{"type":0,"value":0},"Detune2":{"type":0,"value":0},"Glide":{"type":0,"value":400},"Key":{"string":"E","type":4},"Learn":{"state":false,"type":1},"Mix":{"type":0,"value":50},"Pitch1":{"string":"Oct","type":4},"Pitch2":{"string":"3rd","type":4},"Pitch2Vol":{"type":0,"value":-60.0},"Scale":{"string":"Lydi","type":4},"Sync":{"state":true,"type":1}}}},"info":{"version":"1.0.9"}}');
insert into log select 'preset do Synth Starcz atualizado: ' || nm from sn where exists (select 1 from blocks b where b.type = 'SMART HARM' and b.name = sn.nm and b.content <> sn.ct);
delete from blocks where type = 'SMART HARM' and exists (select 1 from sn where sn.nm = blocks.name and sn.ct <> blocks.content);   -- so regrava o que mudou (antes regravava os 51 a cada partida)
insert into log select 'novo preset do Synth Starcz: ' || nm from sn where nm not in (select name from blocks where type = 'SMART HARM');
insert into blocks (id, type, name, content, is_readonly)
	select lower(hex(randomblob(4)) || '-' || hex(randomblob(2)) || '-4' || substr(hex(randomblob(2)), 2) || '-a'
		|| substr(hex(randomblob(2)), 2) || '-' || hex(randomblob(6))), 'SMART HARM', nm, ct, 0
	from sn where nm not in (select name from blocks where type = 'SMART HARM');
commit;
select m from log;
select (select count(*) from want) || ' modelos, ' || (select count(*) from log) || ' linhas de alteracao';
select 'STATE|' || level || '|' || name from want order by pos;
SQLEOF
} > $T.sql
# copia do banco antes de mexer em rigs: so quando a lista mudou em relacao ao estado guardado
if [ $DRY = 0 ] && [ -f "$STATE" ]; then
	sed 's/^[0-9]*|//' "$STATE" > $T.oldn
	sed 's/^1|[^|]*|//; s/[.][^.]*$//' $T.good > $T.newn
	if ! cmp -s $T.oldn $T.newn || [ $OFS0 != 3 ]; then
		"$SQL" -cmd ".timeout 4000" "file:$DB?mode=ro" ".backup '$BAK'" >/dev/null 2>&1 && echo "copia do banco antes das mudancas: $BAK"
	fi
fi
if [ $DRY = 1 ]; then
	sed -i 's/^commit;$/select m from log; select "(simulacao) " || count(*) || " linhas de alteracao" from log; rollback;/' $T.sql
fi
if "$SQL" -bail -cmd ".timeout 4000" "$DB" < $T.sql > $T.out 2>&1; then
	grep -v '^STATE|' $T.out
	grep -v '^STATE|' $T.out | grep -v ' modelos, [0-9]* linhas de alteracao$' >> $T.rep
	if [ $DRY = 0 ] && grep -q '^STATE|' $T.out; then
		grep '^STATE|' $T.out | sed 's/^STATE|//' > "$STATE.tmp" && mv "$STATE.tmp" "$STATE" && sync
		[ $OFS0 = 3 ] || { echo 3 > "$OFSF"; sync; }
	fi
else
	echo "sqlite falhou (nada gravado):"; tail -n 3 $T.out
fi

# relatorio legivel no drive (so quando algo mudou), para ler no PC na proxima transferencia
if [ $DRY = 0 ] && [ -s $T.rep ]; then
	{ echo "Ultima sincronizacao NAM com mudancas ($MODE). Linhas com ATENCAO pedem conferencia."; cat $T.rep; } | sed "s/\$/$(printf '\r')/" > "$NAM/nam_sync_relatorio.txt"
fi

# 5) aplicativo aberto e algo mudou (pasta ou banco)? ele precisa reabrir para enxergar
sig=$(ls -ln --full-time "$NAM" 2>/dev/null | grep -i '[.]nam$')
if [ $DRY = 1 ]; then
	:
elif [ -z "$(evil_pids)" ]; then
	echo "$sig" > $SIG
else
	changed=0
	[ -s $T.rep ] && changed=1
	[ "$sig" != "$(cat $SIG 2>/dev/null)" ] && changed=1
	echo "$sig" > $SIG
	if [ $changed = 1 ]; then
		if [ -e "$NAM/nam_restart_off.txt" ]; then
			echo "houve mudancas; reinicio desligado por nam_restart_off.txt (desligue e ligue o MX5)"
		else
			restart_app
		fi
	fi
fi
exit 0
