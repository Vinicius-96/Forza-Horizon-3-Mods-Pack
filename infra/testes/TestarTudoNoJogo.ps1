# TestarTudoNoJogo.ps1 - todos os cenários de abertura, na pasta isolada. Cada um leva uns 45 s.
#   -Barrada <dll>          DLL que o Windows recusa de verdade, para o cenário do mod bloqueado
#   -PlataformaAntiga <dll> compara com uma plataforma anterior no mesmo cenário
param([string]$Barrada, [string]$PlataformaAntiga, [int]$Segundos = 35)
$raiz = Split-Path (Split-Path $PSScriptRoot); $iso = Join-Path $raiz 'build-infra\jogo-isolado'; $ps = (Get-Process -Id $PID).Path
function Preparar { & $ps -NoProfile -File (Join-Path $PSScriptRoot 'PrepararJogoIsolado.ps1'); if ($LASTEXITCODE) { throw 'preparo falhou' } }
function Testar($nome, $dlls, [switch]$Sem) { $a = @('-Nome', $nome, '-Segundos', $Segundos); if ($Sem) { $a += '-SemPlataforma' }
    & $ps -NoProfile -Command "& '$iso\infra\testes\TestarJogo.ps1' $($a -join ' ') $(if ($dlls) { '-Esperados ' + ($dlls -join ',') })"; '' }
function Seguro { & $ps -NoProfile -File "$iso\infra\ModoSeguro.ps1" @args }
$base = 'DINPUT8.dll', 'winmm.dll', 'NoPause.dll'; $mods = [ordered]@{ 'dev-menu' = 'DesbloqueioMenus.dll'; aprimoramento = 'EnhancedTuning.dll'; nitro = 'NitroSystemII.dll'; espacadores = 'WheelSpacers.dll' }
Preparar; Testar 'completo' ($base + $mods.Values); Testar 'completo-de-novo' ($base + $mods.Values)
Seguro -Entrar -SemPlataforma; Testar 'so-azimuth' @() -Sem; Seguro -Sair
Seguro -Entrar; Testar 'so-plataforma' $base; Seguro -Sair
foreach ($m in $mods.Keys) { Seguro -Entrar -Manter $m; Testar "so-$m" ($base + $mods[$m]); Seguro -Sair }
Testar 'completo-depois-do-modo-seguro' ($base + $mods.Values)
if ($Barrada) {
    $outros = $base + ($mods.Values | Where-Object { $_ -ne 'DesbloqueioMenus.dll' })
    Copy-Item -LiteralPath $Barrada "$iso\fh3-mods\DesbloqueioMenus.dll" -Force; Testar 'barrada-plataforma-nova' $outros
    if ($PlataformaAntiga) { foreach ($i in 1, 2) { Preparar; Copy-Item -LiteralPath $Barrada "$iso\fh3-mods\DesbloqueioMenus.dll" -Force; Copy-Item -LiteralPath $PlataformaAntiga "$iso\DINPUT8.dll" -Force; Testar "barrada-plataforma-antiga-$i" $outros } }
}
