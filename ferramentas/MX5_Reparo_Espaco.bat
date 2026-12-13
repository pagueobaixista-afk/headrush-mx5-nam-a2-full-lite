@echo off
rem MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
rem Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
rem Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
rem MX5_Reparo_Espaco.bat - Precisa do mod (V10 ou mais nova). Apaga copias repetidas evil.db.antes_* que lotam a memoria interna (mantem 1 de cada tipo). Pede confirmacao antes.
setlocal
set "MX5_SELF=%~f0"
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -Command "$lines=[IO.File]::ReadAllLines($env:MX5_SELF); $marker=[Array]::IndexOf($lines,'# PowerShell payload'); & ([scriptblock]::Create(($lines[($marker+1)..($lines.Length-1)] -join [Environment]::NewLine)))"
set "MX5_RESULT=%ERRORLEVEL%"
pause
exit /b %MX5_RESULT%
# PowerShell payload
$ErrorActionPreference = 'Stop'
$Host.UI.RawUI.WindowTitle = 'MX5 - Reparo de espaco da memoria interna'
$CR = [string][char]13
function Say($t, $c = 'Gray') { Write-Host $t -ForegroundColor $c }
Say '=================================================================' Cyan
Say '  MX5 - REPARO DE ESPACO DA MEMORIA INTERNA' Cyan
Say '  Apaga copias de seguranca repetidas do banco (evil.db.antes_*)' Cyan
Say '  que lotaram a memoria. Mantem 1 copia de cada tipo.' Cyan
Say '  NAO apaga rigs, presets, setlists, IRs nem modelos NAM.' Cyan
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
$REPSH = @'
D=/media/az01-internal/Evil
cd $D || exit 3
echo "### ANTES"; df -k /media/az01-internal | awk 'NR==2{print "livre_kb="$4" uso="$5}'
ls -1 | grep -c '^evil\.db\.antes_' | sed 's/^/copias=/'
du -ck evil.db.antes_* 2>/dev/null | tail -1 | sed 's/\t.*//; s/^/copias_kb=/'
r=0
for f in evil.db.antes_*-journal; do [ -e "$f" ] && r=$((r+1)); done
for f in evil.db.antes_*; do case "$f" in *-journal) continue;; esac; [ -f "$f" ] && [ ! -s "$f" ] && r=$((r+1)); done
for pre in $(ls -1 | grep '^evil\.db\.antes_' | grep -v -- '-journal$' | sed -E 's/\.[A-Za-z0-9]{6}$//' | sort -u); do
  c=0; for f in $(ls -1 "$pre".?????? 2>/dev/null); do [ -s "$f" ] && c=$((c+1)); done
  [ $c -gt 1 ] && r=$((r+c-1))
done
echo "repetidas=$r"
echo "### APAGANDO"
n=0
for f in evil.db.antes_*-journal; do [ -e "$f" ] && rm -f "$f" && n=$((n+1)); done
for f in evil.db.antes_*; do [ -f "$f" ] && [ ! -s "$f" ] && rm -f "$f" && n=$((n+1)); done
for pre in $(ls -1 | grep '^evil\.db\.antes_' | sed -E 's/\.[A-Za-z0-9]{6}$//' | sort -u); do
  keep=$(ls -1t "$pre".?????? 2>/dev/null | head -1)
  for f in $(ls -1 "$pre".?????? 2>/dev/null); do [ "$f" != "$keep" ] && rm -f "$f" && n=$((n+1)); done
  [ -n "$keep" ] && echo "mantida: $keep"
done
sync
echo "apagados=$n"
echo "### DEPOIS"; df -k /media/az01-internal | awk 'NR==2{print "livre_kb="$4" uso="$5}'
ls -1 | grep -c '^evil\.db\.antes_' | sed 's/^/copias=/'
T=/media/az01-internal/.mx5diag_teste
if echo "teste" > $T && sync && rm -f $T; then echo "GRAVACAO_OK"; else echo "GRAVACAO_FALHOU"; fi
echo "### FIM"
'@
$m = $null
try {
    Add-Type -TypeDefinition $CS
    Say '[1/3] Procurando a MX5 no USB...' White
    $pairs = [MX5Midi]::Pairs()
    if ($pairs.Count -eq 0) { throw 'A MX5 nao apareceu no Windows. Ligue a MX5, espere a tela principal, conecte o cabo USB e rode de novo.' }
    $ver = $null; $err = $null
    foreach ($p in $pairs) {
        try { $m = New-Object MX5Midi($p[0], $p[1]) } catch { $err = $_.Exception.Message; $m = $null; continue }
        for ($i = 0; $i -lt 5 -and -not $ver; $i++) { try { $ver = $m.Request(1, '', $false, 1.5) } catch { Start-Sleep -Milliseconds (300 * ($i + 1)); $m.Drain() } }
        if ($ver) { break }
        $m.Dispose(); $m = $null
    }
    if (-not $ver) { if ($err) { throw ('Nao consegui abrir a MX5: ' + $err + '. Feche o MX-Edit e rode de novo.') }; throw 'A MX5 nao respondeu. Instale a V10, reinicie a MX5 e rode de novo.' }
    if ($ver -notmatch 'MX5Bridge-0\.([6-9]|\d\d)') { throw ('Versao da conexao antiga (' + $ver + '). Instale a V10.') }
    Say ('      Encontrada: ' + $ver) Green
    function Sh([string]$cmd) {
        for ($k = 1; $k -le 4; $k++) {
            try { $raw = $m.Request(0x0B, $cmd.Replace($CR, ''), $true, 90); $j = $raw | ConvertFrom-Json; if (-not $j.ok) { throw ('Erro na MX5: ' + $j.err) }; return ([string]$j.rows[0].out).Replace($CR, '') }
            catch { if ($k -eq 4) { throw }; Start-Sleep -Milliseconds 800; $m.Drain() }
        }
    }
    Say '[2/3] Verificando o espaco...' White
    $pre = Sh ($REPSH -replace '(?s)\n[^\n]*### APAGANDO.*', '')
    Say $pre Gray
    $copias = if ($pre -match 'repetidas=(\d+)') { [int]$Matches[1] } else { 0 }
    if ($copias -eq 0) { Say ''; Say 'Nao ha copias repetidas para apagar. Nada foi alterado.' Green; exit 0 }
    Say ''
    $ok = Read-Host ('Apagar ' + $copias + ' copias repetidas? Digite S e Enter para continuar')
    if ($ok -notmatch '^[sS]') { Say 'Cancelado. Nada foi alterado.' Yellow; exit 1 }
    Say '[3/3] Liberando espaco...' White
    $out = Sh $REPSH
    $m.Dispose(); $m = $null
    Say $out Gray
    Say ''
    if ($out -match 'GRAVACAO_OK') {
        Say 'PRONTO! A memoria voltou a aceitar gravacao.' Green
        Say 'AGORA: desligue e ligue a MX5, espere uns 30 segundos na tela principal' Yellow
        Say 'e teste: altere um rig, salve, desligue e ligue de novo.' Yellow
    } else {
        Say 'A memoria ainda nao aceitou gravacao. Tire um print desta janela e mande no GitHub.' Red
    }
    exit 0
} catch {
    Say ''; Say ('ERRO: ' + $_.Exception.Message) Red; Say 'Tire um print desta janela e mande no GitHub.' Yellow; exit 2
} finally { if ($m) { $m.Dispose() } }
