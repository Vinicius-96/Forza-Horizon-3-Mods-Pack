<# PrepararJogoIsolado.ps1 - monta uma pasta para abrir o jogo em testes sem encostar no save nem na instalação de verdade.
   .\infra\testes\PrepararJogoIsolado.ps1            Cria (ou atualiza) build-infra\jogo-isolado
   .\infra\testes\PrepararJogoIsolado.ps1 -Apagar    Remove a pasta isolada
   Copia Azimuth, plataforma, mods, configurações, saves e o jogo inteiro (uns 51 GB; na segunda vez só o que mudou).
   Atalhos não servem: o Azimuth recusa "Runtime storage path is a link". Apague a pasta quando terminar. #>
param([switch]$Apagar)
Import-Module (Join-Path (Split-Path $PSScriptRoot) 'ModsFH3.psm1') -Force -DisableNameChecking
$raiz = Get-RaizMods; $iso = Join-Path $raiz 'build-infra\jogo-isolado'; $mount = Get-PastaMount; if (-not $mount) { throw 'Não achei o jogo em data\azimuth.ini.' }
if (-not $mount.StartsWith($raiz, 'OrdinalIgnoreCase')) { throw "O jogo está fora desta pasta ($mount); este preparo supõe caminho relativo." }
if (Test-JogoAberto) { throw 'Feche o jogo antes.' }
if (-not $Apagar -and -not (Test-Path -LiteralPath (Join-Path $iso 'ISOLADO.txt')) -and (Get-Item -LiteralPath $raiz).PSDrive.Free -lt 80GB) { throw 'São precisos uns 80 GB livres no disco.' }
$titulo = Split-Path $mount; $rel = $titulo.Substring($raiz.Length + 1); $dest = Join-Path $iso $rel
if (Test-Path -LiteralPath $iso) { if (-not (Test-Path -LiteralPath (Join-Path $iso 'ISOLADO.txt'))) { throw "$iso existe e não foi feita por este script." } }
if ($Apagar) { if (Test-Path -LiteralPath $iso) { Remove-Item -LiteralPath $iso -Recurse -Force }; 'Pasta isolada removida.'; exit 0 }
New-Item -ItemType Directory -Force (Join-Path $dest 'Mount') | Out-Null
Set-Content -LiteralPath (Join-Path $iso 'ISOLADO.txt') 'Pasta de testes feita por infra\testes\PrepararJogoIsolado.ps1. É uma cópia: pode apagar com -Apagar.' -Encoding UTF8
foreach ($a in 'azimuth.exe', 'DINPUT8.dll', 'winmm.dll', 'FH3_ExtraOptions.ini') { Copy-Item -LiteralPath (Join-Path $raiz $a) -Destination $iso -Force }
function Espelhar($de, $para, [string[]]$mais) { robocopy $de $para /MIR /MT:8 /NFL /NDL /NJH /NJS /NP @mais | Out-Null; if ($LASTEXITCODE -ge 8) { throw "robocopy falhou em $de ($LASTEXITCODE)" } }
Espelhar (Join-Path $raiz 'fh3-mods') (Join-Path $iso 'fh3-mods') @('/XD', 'platform-logs', 'crashes')
Espelhar (Join-Path $raiz 'mods') (Join-Path $iso 'mods') @(); Espelhar (Join-Path $raiz 'infra') (Join-Path $iso 'infra') @()
Espelhar (Join-Path $raiz 'data') (Join-Path $iso 'data') @('/XF', '*.dmp', 'azimuth.log')
Get-ChildItem -LiteralPath $titulo -File | Copy-Item -Destination $dest -Force
Get-ChildItem -LiteralPath $mount -File | Copy-Item -Destination (Join-Path $dest 'Mount') -Force
Espelhar (Join-Path $titulo 'EmbeddedXvd') (Join-Path $dest 'EmbeddedXvd') @()
Espelhar (Join-Path $mount 'mediaoverride') (Join-Path $dest 'Mount\mediaoverride') @()
Espelhar (Join-Path $mount 'media') (Join-Path $dest 'Mount\media') @()
New-Item -ItemType Directory -Force (Join-Path $iso 'fh3-mods\crashes'), (Join-Path $iso 'fh3-mods\platform-logs') | Out-Null
$n = foreach ($d in $mount, (Join-Path $dest 'Mount')) { $m = Get-ChildItem -LiteralPath (Join-Path $d 'media') -Recurse -File | Measure-Object Length -Sum; "$($m.Count) $($m.Sum)" }
if ($n[0] -ne $n[1]) { throw "A cópia do jogo não bate: $($n -join ' x ')" }
"Pronta: $iso"
