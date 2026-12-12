@echo off
rem MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
rem Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
rem Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
rem MX5_Diagnostico_Memoria.bat - SO LEITURA. Precisa do mod (V10 ou mais nova). Le a memoria interna e o banco de presets pela conexao USB do mod e gera um ZIP na Area de Trabalho.
setlocal
set "MX5_SELF=%~f0"
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -Command "$lines=[IO.File]::ReadAllLines($env:MX5_SELF); $marker=[Array]::IndexOf($lines,'# PowerShell payload'); & ([scriptblock]::Create(($lines[($marker+1)..($lines.Length-1)] -join [Environment]::NewLine)))"
set "MX5_RESULT=%ERRORLEVEL%"
pause
exit /b %MX5_RESULT%
# PowerShell payload
$ErrorActionPreference = 'Stop'
$Host.UI.RawUI.WindowTitle = 'MX5 - Diagnostico da memoria e do banco'
$NL = [string][char]10; $CR = [string][char]13
function Say($t, $c = 'Gray') { Write-Host $t -ForegroundColor $c }
Say '=================================================================' Cyan
Say '  MX5 - DIAGNOSTICO DA MEMORIA INTERNA E DO BANCO DE PRESETS' Cyan
Say '  So le informacoes. Nao muda nenhum preset, rig ou setlist.' Cyan
Say '=================================================================' Cyan
Say ''
$CS = @'
using System; using System.Runtime.InteropServices; using System.Text; using System.Collections.Generic; using System.Threading;
public class MX5Midi : IDisposable {
  [StructLayout(LayoutKind.Sequential)] struct HDR { public IntPtr lpData; public int dwBufferLength; public int dwBytesRecorded; public IntPtr dwUser; public int dwFlags; public IntPtr lpNext; public IntPtr reserved; public int dwOffset; public IntPtr r0,r1,r2,r3,r4,r5,r6,r7; }
  [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)] struct INCAPS { public ushort wMid, wPid; public uint ver; [MarshalAs(UnmanagedType.ByValTStr, SizeConst=32)] public string name; public uint sup; }
  [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)] struct OUTCAPS { public ushort wMid, wPid; public uint ver; [MarshalAs(UnmanagedType.ByValTStr, SizeConst=32)] public string name; public ushort tech, voices, notes, mask; public uint sup; }
  [DllImport("winmm.dll")] static extern uint midiInGetNumDevs();
  [DllImport("winmm.dll")] static extern uint midiOutGetNumDevs();
  [DllImport("winmm.dll", CharSet=CharSet.Unicode, EntryPoint="midiInGetDevCapsW")] static extern int midiInGetDevCaps(UIntPtr id, ref INCAPS c, int sz);
  [DllImport("winmm.dll", CharSet=CharSet.Unicode, EntryPoint="midiOutGetDevCapsW")] static extern int midiOutGetDevCaps(UIntPtr id, ref OUTCAPS c, int sz);
  [DllImport("winmm.dll")] static extern int midiInOpen(out IntPtr h, uint id, IntPtr cb, IntPtr inst, uint fl);
  [DllImport("winmm.dll")] static extern int midiInPrepareHeader(IntPtr h, IntPtr hdr, int sz);
  [DllImport("winmm.dll")] static extern int midiInUnprepareHeader(IntPtr h, IntPtr hdr, int sz);
  [DllImport("winmm.dll")] static extern int midiInAddBuffer(IntPtr h, IntPtr hdr, int sz);
  [DllImport("winmm.dll")] static extern int midiInStart(IntPtr h);
  [DllImport("winmm.dll")] static extern int midiInReset(IntPtr h);
  [DllImport("winmm.dll")] static extern int midiInClose(IntPtr h);
  [DllImport("winmm.dll")] static extern int midiOutOpen(out IntPtr h, uint id, IntPtr cb, IntPtr inst, uint fl);
  [DllImport("winmm.dll")] static extern int midiOutPrepareHeader(IntPtr h, IntPtr hdr, int sz);
  [DllImport("winmm.dll")] static extern int midiOutUnprepareHeader(IntPtr h, IntPtr hdr, int sz);
  [DllImport("winmm.dll")] static extern int midiOutLongMsg(IntPtr h, IntPtr hdr, int sz);
  [DllImport("winmm.dll")] static extern int midiOutClose(IntPtr h);
  static readonly string[] KEYS = { "mx5", "headrush", "gadget", "f_midi" };
  static bool Hit(string n) { n = (n ?? "").ToLower(); foreach (var k in KEYS) if (n.Contains(k)) return true; return false; }
  public static List<string> InNames() { var l = new List<string>(); uint n = midiInGetNumDevs(); for (uint i = 0; i < n; i++) { var c = new INCAPS(); midiInGetDevCaps((UIntPtr)i, ref c, Marshal.SizeOf(c)); l.Add(c.name); } return l; }
  public static List<string> OutNames() { var l = new List<string>(); uint n = midiOutGetNumDevs(); for (uint i = 0; i < n; i++) { var c = new OUTCAPS(); midiOutGetDevCaps((UIntPtr)i, ref c, Marshal.SizeOf(c)); l.Add(c.name); } return l; }
  public static List<int[]> Pairs() { var ins = InNames(); var outs = OutNames(); var r = new List<int[]>();
    for (int i = 0; i < ins.Count; i++) if (Hit(ins[i])) for (int o = 0; o < outs.Count; o++) if (Hit(outs[o])) r.Add(new int[] { i, o });
    r.Sort((a, b) => Score(ins[a[0]]).CompareTo(Score(ins[b[0]]))); return r; }
  static int Score(string n) { return n.ToUpper().StartsWith("MIDIIN") ? 1 : 0; }
  const int NBUF = 48, BUFSZ = 65536; static readonly int HSZ = Marshal.SizeOf(typeof(HDR));
  static readonly int OFF_REC = (int)Marshal.OffsetOf(typeof(HDR), "dwBytesRecorded"), OFF_FL = (int)Marshal.OffsetOf(typeof(HDR), "dwFlags");
  IntPtr hin = IntPtr.Zero, hout = IntPtr.Zero; IntPtr[] hdrs = new IntPtr[NBUF]; Queue<int> q = new Queue<int>(); List<byte> stream = new List<byte>(); int seq = 0;
  public MX5Midi(int inId, int outId) {
    int e = midiInOpen(out hin, (uint)inId, IntPtr.Zero, IntPtr.Zero, 0); if (e != 0) throw new Exception("midiInOpen " + e + " (porta ocupada? feche o MX-Edit)");
    e = midiOutOpen(out hout, (uint)outId, IntPtr.Zero, IntPtr.Zero, 0); if (e != 0) { midiInClose(hin); hin = IntPtr.Zero; throw new Exception("midiOutOpen " + e + " (porta ocupada? feche o MX-Edit)"); }
    for (int i = 0; i < NBUF; i++) { hdrs[i] = Marshal.AllocHGlobal(HSZ); var h = new HDR(); h.lpData = Marshal.AllocHGlobal(BUFSZ); h.dwBufferLength = BUFSZ; Marshal.StructureToPtr(h, hdrs[i], false); Add(i); }
    midiInStart(hin); Thread.Sleep(300); }
  void Add(int i) { Marshal.WriteInt32(hdrs[i], OFF_REC, 0); Marshal.WriteInt32(hdrs[i], OFF_FL, 0); midiInPrepareHeader(hin, hdrs[i], HSZ); midiInAddBuffer(hin, hdrs[i], HSZ); q.Enqueue(i); }
  List<byte[]> Poll() { var msgs = new List<byte[]>();
    while (q.Count > 0) { int i = q.Peek(); if ((Marshal.ReadInt32(hdrs[i], OFF_FL) & 1) == 0) break; q.Dequeue();
      int n = Marshal.ReadInt32(hdrs[i], OFF_REC); IntPtr d = Marshal.ReadIntPtr(hdrs[i], 0); var b = new byte[n]; Marshal.Copy(d, b, 0, n);
      midiInUnprepareHeader(hin, hdrs[i], HSZ); Add(i);
      foreach (byte x in b) { if (x == 0xF0) stream.Clear(); else if (x == 0xF7) { msgs.Add(stream.ToArray()); stream.Clear(); } else stream.Add(x); } }
    return msgs; }
  public void Drain() { Thread.Sleep(50); Poll(); }
  void Send(byte[] data) { IntPtr buf = Marshal.AllocHGlobal(data.Length); Marshal.Copy(data, 0, buf, data.Length); IntPtr hp = Marshal.AllocHGlobal(HSZ);
    var h = new HDR(); h.lpData = buf; h.dwBufferLength = data.Length; Marshal.StructureToPtr(h, hp, false);
    midiOutPrepareHeader(hout, hp, HSZ); int e = midiOutLongMsg(hout, hp, HSZ); var t = DateTime.Now;
    while ((Marshal.ReadInt32(hp, OFF_FL) & 1) == 0 && (DateTime.Now - t).TotalSeconds < 10) Thread.Sleep(1);
    midiOutUnprepareHeader(hout, hp, HSZ); Marshal.FreeHGlobal(hp); Marshal.FreeHGlobal(buf); if (e != 0) throw new Exception("midiOutLongMsg " + e); }
  public int LastCode;
  public string Request(int cmd, string text, bool longHdr, double timeout) {
    seq = seq % 127 + 1; var data = new List<byte> { 0xF0, 0x7D, 0x48, 0x52, (byte)seq, (byte)(cmd | (longHdr ? 0x20 : 0)) };
    foreach (char c in text) data.Add((byte)(c & 0x7F)); data.Add(0xF7); Send(data.ToArray());
    var parts = new Dictionary<int, string>(); int total = -1; var deadline = DateTime.Now.AddSeconds(timeout);
    while (DateTime.Now < deadline) {
      foreach (var d in Poll()) {
        if (d.Length < 5 || d[0] != 0x7D || d[1] != 0x48 || d[2] != 0x52 || d[3] != seq) continue;
        LastCode = d[4]; string body;
        if (longHdr && d.Length >= 9) { total = d[7] << 7 | d[8]; parts[d[5] << 7 | d[6]] = Str(d, 9); deadline = DateTime.Now.AddSeconds(timeout); if (parts.Count < total) continue; body = Join(parts, total); }
        else if (!longHdr && d.Length >= 7 && d[5] < d[6] && d[6] <= 127 && (d[5] == 0 || parts.Count > 0)) { total = d[6]; parts[d[5]] = Str(d, 7); deadline = DateTime.Now.AddSeconds(timeout); if (parts.Count < total) continue; body = Join(parts, total); }
        else body = Str(d, 5);
        if (LastCode == 0x7F) throw new Exception("Bridge: " + body);
        return body; }
      Thread.Sleep(2); }
    if (parts.Count > 0) throw new Exception("INCOMPLETA " + parts.Count + "/" + total);
    throw new Exception("SEM RESPOSTA"); }
  static string Str(byte[] d, int s) { var sb = new StringBuilder(); for (int i = s; i < d.Length; i++) sb.Append((char)d[i]); return sb.ToString(); }
  static string Join(Dictionary<int, string> p, int t) { var sb = new StringBuilder(); for (int i = 0; i < t; i++) sb.Append(p[i]); return sb.ToString(); }
  public void Dispose() { if (hin != IntPtr.Zero) { midiInReset(hin); for (int i = 0; i < NBUF; i++) { midiInUnprepareHeader(hin, hdrs[i], HSZ); } midiInClose(hin); hin = IntPtr.Zero; }
    if (hout != IntPtr.Zero) { midiOutClose(hout); hout = IntPtr.Zero; } }
}
'@
$DEVSH = @'
S=/usr/Evil/Scripts/mx5bridge-sqlite3
DB=/media/az01-internal/Evil/evil.db
Q() { $S -readonly -cmd ".timeout 8000" "$@" 2>&1; }
echo "### VERSAO"; uname -r; uptime; pidof Evil >/dev/null && echo "app Evil rodando" || echo "app Evil PARADO"
ls /usr/Evil/Scripts/ | grep -c -i -E "^Vn|mx5bridge" | sed 's/^/arquivos do mod: /'
echo "### MONTAGEM"; mount | grep -E "mmcblk|az01| / "
echo "### ESPACO"; df -h; df -i /media/az01-internal 2>/dev/null
echo "### SAUDE_EMMC"
for d in /sys/block/mmcblk*/device; do echo "$d"; for f in name manfid date life_time pre_eol_info; do printf "%s=" $f; cat $d/$f 2>/dev/null || echo "-"; done; done
echo "### ERROS_KERNEL"
dmesg | grep -i -E "mmc|ext4|fat-fs|blk_update|i/o" | grep -i -E "error|fail|timeout|timed out|crc|corrupt|i/o|abort|remount|read-only file" | grep -v -i "Opts:" | tail -60
echo "### TESTE_GRAVACAO"
T=/media/az01-internal/.mx5diag_teste
if echo "teste $$" > $T && sync && grep -q "teste $$" $T && rm -f $T && sync; then echo "GRAVACAO_OK"; else echo "GRAVACAO_FALHOU"; rm -f $T; fi
echo "### ARQUIVOS"; ls -la /media/az01-internal/ /media/az01-internal/Evil/ 2>&1 | head -80
echo "### BANCO_CHECK"; Q $DB "pragma quick_check;"
echo "### BANCO_INFO"; Q $DB "pragma journal_mode; pragma foreign_key_check;"
Q -header $DB "select (select count(*) from rigs) rigs, (select count(*) from blocks) blocks, (select count(*) from setlists) setlists, (select count(*) from setlist_rigs) vinculos, (select count(*) from rigs where is_readonly<>0) rigs_ro, (select count(*) from rigs where id is null or id='') rigs_sem_id, (select count(*) from setlist_rigs where rig_id not in (select id from rigs)) orfaos;"
echo "### SETLISTS"; Q -header $DB "select s.name, s.id, s.is_readonly ro, s.created_at, count(r.id) n from setlists s left join setlist_rigs r on r.setlist_id=s.id group by s.id order by s.name, s.created_at;"
echo "### SETLISTS_REPETIDAS"; Q $DB "select count(*) from (select name from setlists group by name having count(*)>1);"
echo "### RIGS_REPETIDOS"; Q -header $DB "select name, count(*) n from rigs group by name having count(*)>1 order by n desc limit 40;"
echo "### RIGS_RECENTES"; Q -header $DB "select name, id, is_readonly ro, datetime(created_at,'unixepoch') criado, length(content) tam from rigs order by created_at desc limit 20;"
echo "### SETTINGS"; Q -header $DB "select id, name, substr(value,1,300) from settings;" | head -60
echo "### STATE"
for f in $(find /media/az01-internal -maxdepth 3 -iname "*state*" 2>/dev/null | head -5); do echo "== $f"; ls -la "$f"; head -c 3000 "$f"; echo; done
echo "### LOG_APP"
journalctl -b --no-pager 2>/dev/null | grep -i -E "sqlite|database|locked|readonly|read-only|i/o|disk|save|setlist|error|fail|exception" | tail -120
echo "### FIM"
'@
$m = $null
try {
    Add-Type -TypeDefinition $CS
    Say '[1/4] Procurando a MX5 no USB...' White
    $pairs = [MX5Midi]::Pairs()
    if ($pairs.Count -eq 0) { throw 'A MX5 nao apareceu no Windows. Ligue a MX5, espere a tela principal, conecte o cabo USB e rode de novo. (NAO entre em USB Transfer/Sync.)' }
    $ver = $null; $err = $null
    foreach ($p in $pairs) {
        try { $m = New-Object MX5Midi($p[0], $p[1]) } catch { $err = $_.Exception.Message; $m = $null; continue }
        for ($i = 0; $i -lt 5 -and -not $ver; $i++) { try { $ver = $m.Request(1, '', $false, 1.5) } catch { Start-Sleep -Milliseconds (300 * ($i + 1)); $m.Drain() } }
        if ($ver) { break }
        $m.Dispose(); $m = $null
    }
    if (-not $ver) {
        if ($err) { throw ('Nao consegui abrir a MX5: ' + $err + '. Feche o MX-Edit e qualquer programa de musica e rode de novo.') }
        throw 'A MX5 apareceu, mas nao respondeu. Isso acontece quando o MOD (V10) nao esta instalado. Instale a V10, reinicie a MX5 e rode de novo.'
    }
    Say ('      Encontrada: ' + $ver) Green
    if ($ver -notmatch 'MX5Bridge-0\.([6-9]|\d\d)') { throw ('Versao da conexao antiga (' + $ver + '). Instale a V10 e rode de novo.') }
    function Sh([string]$cmd, [double]$t = 90) {
        $raw = $m.Request(0x0B, $cmd.Replace($CR, ''), $true, $t)
        $raw = [regex]::Replace($raw, [string][char]0x7F + '([0-9A-Fa-f]{4})', { param($x) [string][char][Convert]::ToInt32($x.Groups[1].Value, 16) })
        $j = $raw | ConvertFrom-Json
        if (-not $j.ok) { throw ('Erro na MX5: ' + $j.err) }
        return $j.rows[0]
    }
    function ShRetry([string]$cmd, [double]$t = 90) {
        for ($k = 1; $k -le 4; $k++) { try { return (Sh $cmd $t) } catch { if ($k -eq 4) { throw }; Start-Sleep -Milliseconds 800; $m.Drain() } }
    }
    $stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
    $desk = [Environment]::GetFolderPath('Desktop')
    $work = Join-Path $env:TEMP ('MX5_DIAGNOSTICO_' + $stamp)
    $zip = Join-Path $desk ('MX5_DIAGNOSTICO_' + $stamp + '.zip')
    New-Item -ItemType Directory -Path $work -Force | Out-Null

    Say '[2/4] Lendo memoria interna, erros do sistema e banco de presets...' White
    $r = ShRetry $DEVSH 120
    $out = ([string]$r.out).Replace($CR, '')
    [IO.File]::WriteAllText((Join-Path $work 'RELATORIO_MX5_INTERNO.txt'), ('MX5 diagnostico ' + (Get-Date -Format 's') + ' | ' + $ver + $NL + $NL + $out), (New-Object Text.UTF8Encoding $false))

    Say '[3/4] Copiando o banco de presets da MX5 para o PC (pode levar 1-2 minutos)...' White
    $dbok = $false
    try {
        $prep = ShRetry 'rm -f /tmp/mx5diag.db /tmp/mx5diag.db.gz; /usr/Evil/Scripts/mx5bridge-sqlite3 -readonly -cmd ".timeout 8000" /media/az01-internal/Evil/evil.db ".backup /tmp/mx5diag.db" >/dev/null 2>&1 || cp /media/az01-internal/Evil/evil.db /tmp/mx5diag.db; gzip -c /tmp/mx5diag.db > /tmp/mx5diag.db.gz && wc -c < /tmp/mx5diag.db.gz && sha1sum /tmp/mx5diag.db.gz | cut -c1-40' 120
        $lines = @(([string]$prep.out).Trim() -split $NL | ForEach-Object { $_.Trim() } | Where-Object { $_ })
        $size = [int]$lines[-2]; $want = $lines[-1]
        $P = 49152; $n = [Math]::Ceiling($size / $P); $buf = New-Object IO.MemoryStream
        for ($k = 0; $k -lt $n; $k++) {
            Write-Progress -Activity 'Copiando banco' -PercentComplete ([int](100 * $k / $n))
            $c = ShRetry ('dd if=/tmp/mx5diag.db.gz bs=' + $P + ' skip=' + $k + ' count=1 2>/dev/null | base64 -w 0') 60
            $bytes = [Convert]::FromBase64String(([string]$c.out).Trim()); $buf.Write($bytes, 0, $bytes.Length)
        }
        Write-Progress -Activity 'Copiando banco' -Completed
        $data = $buf.ToArray()
        $sha = -join ([Security.Cryptography.SHA1]::Create().ComputeHash($data) | ForEach-Object { $_.ToString('x2') })
        if ($sha -ne $want) { throw 'copia veio diferente (tente de novo)' }
        [IO.File]::WriteAllBytes((Join-Path $work 'evil.db.gz'), $data)
        $dbok = $true
        Say ('      Banco copiado ({0:N0} KB).' -f ($data.Length / 1KB)) Green
    } catch { Say ('      Nao deu para copiar o banco: ' + $_.Exception.Message + ' (o resto do diagnostico continua valendo)') Yellow }
    try { Sh 'rm -f /tmp/mx5diag.db /tmp/mx5diag.db.gz' 30 | Out-Null } catch {}
    $m.Dispose(); $m = $null

    Say '[4/4] Montando o resultado...' White
    function Sec($name) { $mm = [regex]::Match($out, '(?m)^### ' + $name + '\n([\s\S]*?)(?=^### |\z)'); if ($mm.Success) { $mm.Groups[1].Value.Trim() } else { '' } }
    $grava = if ($out -match 'GRAVACAO_OK') { 'OK (gravou e apagou um arquivo de teste)' } else { 'FALHOU - a memoria nao aceitou gravacao' }
    $errs = @((Sec 'ERROS_KERNEL') -split $NL | Where-Object { $_.Trim() })
    $mont = Sec 'MONTAGEM'
    $ro = @($mont -split $NL | Where-Object { $_ -match 'az01-internal' -and $_ -match '\(ro[,)]' }).Count -gt 0
    $chk = Sec 'BANCO_CHECK'
    $esp = ((Sec 'ESPACO') -split $NL | Where-Object { $_ -match 'az01-internal' } | Select-Object -First 1)
    $rep = Sec 'SETLISTS_REPETIDAS'
    $emmc = Sec 'SAUDE_EMMC'
    $eol = ''
    $lt = [regex]::Match($emmc, 'life_time=0x([0-9a-fA-F]+) 0x([0-9a-fA-F]+)')
    $pe = [regex]::Match($emmc, 'pre_eol_info=0x([0-9a-fA-F]+)')
    if ($lt.Success) {
        $v = [Math]::Max([Convert]::ToInt32($lt.Groups[1].Value, 16), [Convert]::ToInt32($lt.Groups[2].Value, 16))
        $eol = if ($v -ge 11) { 'VIDA UTIL ESGOTADA' } elseif ($v -ge 1) { ('{0}-{1}% usado' -f (($v - 1) * 10), ($v * 10)) } else { 'nao informado' }
        if ($pe.Success) { $pv = [Convert]::ToInt32($pe.Groups[1].Value, 16); $eol += $(if ($pv -eq 1) { ', estado normal' } elseif ($pv -eq 2) { ', ALERTA (reserva quase no fim)' } elseif ($pv -eq 3) { ', URGENTE (reserva no fim)' } else { '' }) }
    }
    $sum = New-Object 'System.Collections.Generic.List[string]'
    $sum.Add('RESUMO')
    $sum.Add('Teste de gravacao na memoria interna: ' + $grava)
    $sum.Add('Memoria travada so para leitura:      ' + $(if ($ro) { 'SIM' } else { 'nao' }))
    $sum.Add('Erros de memoria no sistema:          ' + $(if ($errs.Count) { [string]$errs.Count + ' linha(s) - ver relatorio' } else { 'nenhum' }))
    $sum.Add('Desgaste da memoria (eMMC):           ' + $(if ($eol) { $eol } else { 'nao informado' }))
    $sum.Add('Espaco da memoria interna:            ' + $(if ($esp) { ($esp -replace '\s+', ' ') } else { '?' }))
    $sum.Add('Banco de presets (verificacao):       ' + $(if ($chk -eq 'ok') { 'OK' } else { 'COM PROBLEMA: ' + $chk }))
    $sum.Add('Setlists repetidas dentro do banco:   ' + $(if ($rep) { $rep } else { '?' }))
    $sum.Add('Copia do banco no ZIP:                ' + $(if ($dbok) { 'sim' } else { 'nao' }))
    [IO.File]::WriteAllLines((Join-Path $work 'RESUMO.txt'), $sum, (New-Object Text.UTF8Encoding $false))
    Compress-Archive -Path (Join-Path $work '*') -DestinationPath $zip -Force
    Remove-Item -LiteralPath $work -Recurse -Force
    Say ''
    Say '=================================================================' Cyan
    foreach ($l in $sum) { Say ('  ' + $l) White }
    Say '=================================================================' Cyan
    Say ''
    Say 'PRONTO! Arquivo criado na Area de Trabalho:' Green
    Say ('  ' + $zip) Green
    Say ''
    Say 'AGORA: arraste esse ZIP para a caixa de comentario da issue no GitHub.' Yellow
    Say 'Nada foi alterado nos seus presets. Pode fechar esta janela.' Yellow
    if (-not $env:MX5_NOEXPLORER) { Start-Process explorer.exe ('/select,"' + $zip + '"') }
    exit 0
} catch {
    Say ''
    Say ('ERRO: ' + $_.Exception.Message) Red
    Say 'Tire um print desta janela e mande no GitHub.' Yellow
    exit 2
} finally { if ($m) { $m.Dispose() } }
