<# Diagnostico.ps1 - confere segurança, arquivos, carregamento e logs dos mods, sem abrir o jogo e sem mudar nada.
   Uso:  .\infra\Diagnostico.ps1            Relatório na tela e em fh3-mods\diagnostico.txt
         .\infra\Diagnostico.ps1 -Dias 7    Olha mais dias de bloqueios
   Sai com 0 (tudo certo), 1 (há avisos) ou 2 (há erros). Funciona mesmo quando o Dev Menu ou a plataforma não carregam. #>
param([int]$Dias = 3, [string]$Saida)
Import-Module (Join-Path $PSScriptRoot 'ModsFH3.psm1') -Force -DisableNameChecking
$raiz = Get-RaizMods
if (-not $Saida) { $Saida = Join-Path $raiz 'fh3-mods\diagnostico.txt' }
$linhas = New-Object Collections.Generic.List[string]; $script:pior = 0
function Diz([string]$Nivel, [string]$Texto) {
    $linhas.Add(('{0} {1,-8} {2}' -f (Get-Date -Format 'HH:mm:ss'), $Nivel, $Texto))
    $cor = @{ INFO = 'Gray'; OK = 'Green'; WARNING = 'Yellow'; ERROR = 'Red'; CRITICAL = 'Magenta' }[$Nivel]
    Write-Host ('{0,-8} {1}' -f $Nivel, $Texto) -ForegroundColor $cor
    $n = @{ WARNING = 1; ERROR = 2; CRITICAL = 2 }[$Nivel]; if ($n -gt $script:pior) { $script:pior = $n }
}
Diz INFO "Diagnóstico dos mods do FH3, $(Get-Date -Format 'dd/MM/yyyy HH:mm')"
$s = Get-EstadoSeguranca
Diz INFO "Controle Inteligente de Aplicativos: $($s.ControleInteligente); antivírus: $($s.Antivirus); tempo real: $($s.TempoReal)"

$desligados = @(); $pd = Join-Path $raiz 'fh3-mods\platform-disabled.txt'
if (Test-Path -LiteralPath $pd) { $desligados = @(Get-Content -LiteralPath $pd -Encoding UTF8 | Where-Object { $_ -and -not $_.StartsWith('#') } | ForEach-Object { $_.ToLower() }) }
$todos = Get-Componentes
Diz INFO '--- Arquivos: existem, estão íntegros e o Windows aceita?'
foreach ($c in $todos) {
    $p = Join-Path $raiz $c.instalado; $grave = if ($c.critico) { 'CRITICAL' } else { 'ERROR' }
    if (-not (Test-Path -LiteralPath $p)) { Diz $(if ($c.critico -or $c.id -eq 'azimuth') { 'CRITICAL' } else { 'WARNING' }) "$($c.nome): não está instalado ($($c.instalado))"; continue }
    try { $i = Get-InfoPE $p } catch { Diz $grave "$($c.nome): $($_.Exception.Message)"; continue }
    $h = Get-Hash256 $p; $nota = @()
    if ($desligados -contains (Split-Path -Leaf $p).ToLower()) { $nota += 'desligado na página MODS' }
    if (-not $i.TemAssinatura) { $nota += 'sem assinatura digital' }
    if (-not $i.Versao) { $nota += 'sem identificação de versão' }
    if ($c.sha256 -and $c.sha256 -ne $h) { Diz WARNING "$($c.nome): o arquivo não é o registrado em componentes.json ($($h.Substring(0,12)))" }
    if ($c.versao -and $i.Versao -and -not $i.Versao.StartsWith($c.versao)) { $nota += "no código-fonte já é a $($c.versao)" }
    if ($c.id -ne 'azimuth') {
        $w = Test-AceitoPeloWindows $p
        if (-not $w.Aceito) {
            Diz $grave "$($c.nome): $($w.Texto) (erro $($w.Erro)). $(if ($c.critico) { 'O jogo não abre assim.' } else { 'O jogo abre sem ele.' })"; continue
        }
    }
    Diz OK ("{0} {1} [{2}]{3}" -f $c.nome, $i.Versao, $h.Substring(0, 12), $(if ($nota) { ': ' + ($nota -join ', ') } else { '' }))
}
$conhecidos = $todos | ForEach-Object { (Split-Path -Leaf $_.instalado).ToLower() }
foreach ($f in Get-ChildItem -LiteralPath (Join-Path $raiz 'fh3-mods') -Filter *.dll) {
    if ($conhecidos -contains $f.Name.ToLower()) { continue }
    $w = Test-AceitoPeloWindows $f.FullName; $x = @(); try { $x = (Get-InfoPE $f.FullName).Exporta } catch { }
    Diz $(if ($w.Aceito) { 'WARNING' } else { 'ERROR' }) "$($f.Name): DLL fora de componentes.json; Windows: $($w.Texto)$(if ($x -notcontains 'fh3mod_init') { '; não exporta fh3mod_init' })"
}

Diz INFO "--- Bloqueios do Windows nos últimos $Dias dias (só nesta pasta)"
$instalados = @($todos | ForEach-Object { ($_.instalado -replace '/', '\').ToLower() })
$b = @(Get-BloqueiosWindows (Get-Date).AddDays(-$Dias))
if (-not $b) { Diz OK 'nenhum' }
foreach ($g in $b | Group-Object Arquivo) {
    $u = $g.Group | Sort-Object Quando | Select-Object -Last 1; $p = Join-Path $raiz $u.Arquivo
    $agora = if (Test-Path -LiteralPath $p) { if ((Get-Hash256 $p) -eq $u.Hash) { $w = Test-AceitoPeloWindows $p; if ($w.Aceito) { 'o mesmo arquivo agora é aceito' } else { 'continua barrado' } } else { 'o arquivo já foi trocado' } } else { 'o arquivo não existe mais' }
    $instalado = $instalados -contains $u.Arquivo.ToLower()
    Diz $(if ($instalado -and $agora -eq 'continua barrado') { 'ERROR' } else { 'INFO' }) ("{0}{1}: {2}x, o último em {3:dd/MM HH:mm} por {4}; {5}" -f $(if ($instalado) { '' } else { '(ferramenta/teste) ' }), $u.Arquivo, $g.Count, $u.Quando, $u.Processo, $agora)
}

Diz INFO '--- Última sessão do jogo'
$log = Join-Path $raiz 'fh3-mods\platform.log'
if (Test-Path -LiteralPath $log) {
    $t = Get-Content -LiteralPath $log -Encoding UTF8
    Diz INFO "platform.log de $((Get-Item -LiteralPath $log).LastWriteTime.ToString('dd/MM HH:mm')): $($t[0] -replace '^\S+ ','')"
    $t | Where-Object { $_ -match '^\S+ loaded (\S+\.dll)' } | ForEach-Object { Diz OK ($_ -replace '^\S+ ', '') }
    $t | Where-Object { $_ -cmatch 'FAILED|faulted|fh3mod_init (crashed|returned)|too old|needs FH3 Mod Platform' } | Select-Object -First 15 | ForEach-Object { Diz ERROR ($_ -replace '^\S+ ', '') }
    $t | Where-Object { $_ -match 'CRASH:' } | ForEach-Object { Diz CRITICAL ($_ -replace '^\S+ ', '') }
} else { Diz WARNING 'não há platform.log: a plataforma ainda não rodou' }
$q = Get-ChildItem -LiteralPath (Join-Path $raiz 'fh3-mods\crashes') -Filter *.txt -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -gt (Get-Date).AddDays(-$Dias) }
# queda anterior à última sessão é histórico: não vira aviso de agora
$inicio = if ($t -and (Get-Content -LiteralPath $log -TotalCount 3 | Select-Object -Last 1) -match 'started (\d{4}-\d\d-\d\d \d\d:\d\d:\d\d)') { [datetime]$Matches[1] } else { [datetime]::MinValue }
foreach ($f in $q) { $c = Get-Content -LiteralPath $f.FullName -Encoding UTF8; Diz $(if ($f.LastWriteTime -ge $inicio) { 'WARNING' } else { 'INFO' }) "$(if ($f.LastWriteTime -lt $inicio) { '(sessão antiga) ' })relatório de queda $($f.Name): $($c[0])$(if ($c -match 'no mod was on') { ' (nenhum mod na pilha)' })" }
$eo = Join-Path $raiz 'FH3_ExtraOptions.log'
if (Test-Path -LiteralPath $eo) { Get-Content -LiteralPath $eo | Where-Object { $_ -match 'ERROR|FAILED|could not (load|start)|refused' } | Select-Object -First 8 | ForEach-Object { Diz WARNING "Opções Extras: $_" } }
Diz INFO "Resultado: $(@('tudo certo', 'há avisos', 'há erros')[$script:pior])"
[IO.File]::WriteAllLines($Saida, $linhas, (New-Object Text.UTF8Encoding $true))
exit $script:pior
