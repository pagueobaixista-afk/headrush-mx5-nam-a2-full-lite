@echo off
rem MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
rem Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
rem Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
rem MX5_Coleta_Suporte.bat - so LEITURA no disco HEADRUSH. Junta Rigs/Setlists/Blocks/System Logs e um relatorio num ZIP na Area de Trabalho.
setlocal
set "MX5_SELF=%~f0"
set "MX5_ROOT=%~1"
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -Command "$lines=[IO.File]::ReadAllLines($env:MX5_SELF); $marker=[Array]::IndexOf($lines,'# PowerShell payload'); & ([scriptblock]::Create(($lines[($marker+1)..($lines.Length-1)] -join [Environment]::NewLine)))"
set "MX5_RESULT=%ERRORLEVEL%"
pause
exit /b %MX5_RESULT%
# PowerShell payload
$ErrorActionPreference = 'Stop'
try {
    Write-Output '=== MX5 - coleta para suporte (somente leitura no disco da MX5) ==='
    $root = $env:MX5_ROOT
    $vol = $null
    if (-not $root) {
        $drives = @(Get-Volume | Where-Object { $_.DriveLetter -and $_.FileSystemLabel -match '^HEADRUSH' })
        if ($drives.Count -eq 0) { throw 'Disco HEADRUSH nao encontrado. Na MX5 abra Global Settings > USB Transfer, espere o disco aparecer no Windows e rode de novo (ou arraste a unidade/pasta sobre este BAT).' }
        if ($drives.Count -gt 1) { throw 'Mais de um disco HEADRUSH. Arraste a unidade certa sobre este BAT.' }
        $vol = $drives[0]
        $root = '{0}:\' -f $vol.DriveLetter
    }
    $root = (Get-Item -LiteralPath $root -Force).FullName
    $prefix = $root.TrimEnd('\') + '\'
    $stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
    $desk = [Environment]::GetFolderPath('Desktop')
    $work = Join-Path $env:TEMP ('MX5_SUPORTE_' + $stamp)
    $zip = Join-Path $desk ('MX5_SUPORTE_' + $stamp + '.zip')
    New-Item -ItemType Directory -Path $work -Force | Out-Null
    $rep = New-Object 'System.Collections.Generic.List[string]'
    $rep.Add('MX5 coleta ' + (Get-Date -Format 's') + ' | origem: ' + $root)
    $rep.Add('Windows: ' + [Environment]::OSVersion.VersionString)
    if ($vol) {
        $rep.Add(('Volume: {0} | {1} | saude {2} | total {3:N0} MB | livre {4:N0} MB' -f $vol.FileSystemLabel, $vol.FileSystem, $vol.HealthStatus, ($vol.Size/1MB), ($vol.SizeRemaining/1MB)))
    }
    Write-Output 'Lendo todos os arquivos e pastas...'
    $all = @(Get-ChildItem -LiteralPath $root -Recurse -Force -ErrorAction SilentlyContinue)
    $rep.Add('')
    $rep.Add('=== PASTAS DA RAIZ ===')
    foreach ($d in @(Get-ChildItem -LiteralPath $root -Force -ErrorAction SilentlyContinue)) {
        if ($d.PSIsContainer) {
            $n = @($all | Where-Object { -not $_.PSIsContainer -and $_.FullName.StartsWith($d.FullName + '\') }).Count
            $rep.Add(('[pasta] {0}  ({1} arquivos)  atrib={2}  modif={3:s}' -f $d.Name, $n, $d.Attributes, $d.LastWriteTime))
        } else {
            $rep.Add(('[arq]   {0}  {1} bytes  atrib={2}  modif={3:s}' -f $d.Name, $d.Length, $d.Attributes, $d.LastWriteTime))
        }
    }
    $rep.Add('')
    $rep.Add('=== SETLISTS (arquivo | nome | id | rigs) ===')
    $seen = @{}
    foreach ($f in @($all | Where-Object { -not $_.PSIsContainer -and $_.Extension -eq '.setlist' })) {
        $rel = $f.FullName.Substring($prefix.Length)
        try {
            $j = Get-Content -LiteralPath $f.FullName -Raw -Encoding UTF8 | ConvertFrom-Json
            $cnt = @($j.rigs | Where-Object { $_ }).Count
            $mark = ''
            if ($seen.ContainsKey([string]$j.id)) { $mark = '  <== MESMO ID de ' + $seen[[string]$j.id] } else { $seen[[string]$j.id] = $rel }
            $rep.Add(('{0} | {1} | {2} | {3}{4}' -f $rel, $j.name, $j.id, $cnt, $mark))
        } catch { $rep.Add($rel + ' | ILEGIVEL: ' + $_.Exception.Message.Split([char]10)[0]) }
    }
    $rep.Add('')
    $rep.Add('=== CONTAGEM POR TIPO ===')
    $all | Where-Object { -not $_.PSIsContainer } | Group-Object Extension | Sort-Object Count -Descending | ForEach-Object { $rep.Add(('{0,-12} {1}' -f $_.Name, $_.Count)) }
    $rep.Add('')
    $rep.Add('=== LISTA COMPLETA (tamanho | modificado | atributos | caminho) ===')
    foreach ($f in $all) {
        $rel = $f.FullName.Substring($prefix.Length)
        if ($f.PSIsContainer) { $rep.Add(('<DIR>      | {0:s} | {1} | {2}' -f $f.LastWriteTime, $f.Attributes, $rel)) }
        else { $rep.Add(('{0,10} | {1:s} | {2} | {3}' -f $f.Length, $f.LastWriteTime, $f.Attributes, $rel)) }
    }
    [IO.File]::WriteAllLines((Join-Path $work 'RELATORIO_MX5.txt'), $rep, (New-Object Text.UTF8Encoding $false))
    Write-Output 'Copiando Rigs, Setlists, Blocks e System Logs (arquivos ate 20 MB)...'
    $copied = 0
    foreach ($f in $all) {
        if ($f.PSIsContainer -or $f.Length -gt 20MB) { continue }
        $rel = $f.FullName.Substring($prefix.Length)
        $top = $rel.Split('\')[0]
        $take = ($top -match 'rig|setlist|block|log') -or ($rel -notmatch '\\' -and $f.Length -lt 1MB)
        if (-not $take) { continue }
        $dest = Join-Path (Join-Path $work 'HEADRUSH') $rel
        New-Item -ItemType Directory -Path (Split-Path $dest) -Force | Out-Null
        Copy-Item -LiteralPath $f.FullName -Destination $dest -Force
        $copied++
    }
    Write-Output ('Arquivos copiados: {0}' -f $copied)
    Compress-Archive -Path (Join-Path $work '*') -DestinationPath $zip -Force
    Remove-Item -LiteralPath $work -Recurse -Force
    $mb = (Get-Item -LiteralPath $zip).Length / 1MB
    Write-Output ''
    Write-Output ('PRONTO: {0}  ({1:N1} MB)' -f $zip, $mb)
    Write-Output 'Nada foi alterado no disco da MX5. Anexe este ZIP no GitHub (arraste para a caixa de comentario).'
    Write-Output 'Depois: ejete o disco no Windows. NAO aperte Sync.'
    Start-Process explorer.exe ('/select,"' + $zip + '"')
    exit 0
} catch {
    Write-Output ('ERRO: ' + $_.Exception.Message)
    exit 2
}
