<# ModoSeguro.ps1 - abre o jogo com menos mods, para achar qual causa um problema. Tudo volta com -Sair.
   .\infra\ModoSeguro.ps1 -Entrar                       Desliga todos os mods (plataforma e Opções Extras continuam)
   .\infra\ModoSeguro.ps1 -Entrar -Manter dev-menu      Desliga todos menos os citados
   .\infra\ModoSeguro.ps1 -Entrar -SemPlataforma        Tira também DINPUT8.dll, winmm.dll e a pasta mediaoverride (arquivos que os
                                                        mods entregam ao jogo): só o Azimuth e o jogo
   .\infra\ModoSeguro.ps1 -Sair                         Volta exatamente como estava
   .\infra\ModoSeguro.ps1                               Diz o estado atual #>
param([switch]$Entrar, [switch]$Sair, [string[]]$Manter = @(), [switch]$SemPlataforma)
Import-Module (Join-Path $PSScriptRoot 'ModsFH3.psm1') -Force -DisableNameChecking
$raiz = Get-RaizMods; $lista = Join-Path $raiz 'fh3-mods\platform-disabled.txt'; $guarda = Join-Path $raiz 'fh3-mods\modo-seguro'
$ativo = Test-Path -LiteralPath (Join-Path $guarda 'estado.json')
if (-not $Entrar -and -not $Sair) { "Modo seguro: $(if ($ativo) { 'LIGADO' } else { 'desligado' })"; exit 0 }
if (Test-JogoAberto) { throw 'Feche o jogo (Azimuth) antes.' }
if ($Entrar) {
    if ($ativo) { throw 'O modo seguro já está ligado. Use -Sair primeiro.' }
    if ($SemPlataforma -and $Manter) { throw 'Sem a plataforma nenhum mod carrega: use -SemPlataforma sem -Manter.' }
    $manterDll = @(if ($Manter) { Get-Componentes $Manter | ForEach-Object { (Split-Path -Leaf $_.instalado).ToLower() } })
    New-Item -ItemType Directory -Force -Path $guarda | Out-Null
    $tinha = Test-Path -LiteralPath $lista
    if ($tinha) { Copy-Item -LiteralPath $lista -Destination (Join-Path $guarda 'platform-disabled.txt') -Force }
    $tirar = @(if ($SemPlataforma) { 'DINPUT8.dll', 'winmm.dll' | Where-Object { Test-Path -LiteralPath (Join-Path $raiz $_) } })
    $sobras = $null
    if ($SemPlataforma) {
        $mount = Get-PastaMount; if (-not $mount) { throw 'Não achei a pasta do jogo em data\azimuth.ini; nada foi mudado.' }
        $m = Join-Path $mount 'mediaoverride'
        if (Test-Path -LiteralPath $m) { $sobras = $m; if (Test-Path -LiteralPath "$m.modo-seguro") { throw "$m.modo-seguro já existe; nada foi mudado." } }
    }
    # o estado é gravado antes de mexer: se algo falhar no meio, -Sair ainda sabe voltar
    @{ tinhaLista = $tinha; tirados = $tirar; mediaoverride = $sobras; quando = (Get-Date -Format s) } | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $guarda 'estado.json') -Encoding UTF8
    foreach ($a in $tirar) { Move-Item -LiteralPath (Join-Path $raiz $a) -Destination (Join-Path $guarda $a) }
    if ($sobras) { Rename-Item -LiteralPath $sobras -NewName 'mediaoverride.modo-seguro' -ErrorAction Stop }
    $off = Get-ChildItem -LiteralPath (Join-Path $raiz 'fh3-mods') -Filter *.dll | Where-Object { $manterDll -notcontains $_.Name.ToLower() } | ForEach-Object { $_.Name.ToLower() }
    [IO.File]::WriteAllLines($lista, [string[]](@("# DLLs in fh3-mods turned off on the MODS tab; the platform doesn't load them.") + $off), (New-Object Text.UTF8Encoding $true))
    "Modo seguro LIGADO. Desligados: $($off -join ', ')$(if ($tirar) { '; retirados: ' + ($tirar -join ', ') })"
    'Abra o jogo para testar. Para voltar: .\infra\ModoSeguro.ps1 -Sair'
} else {
    if (-not $ativo) { throw 'O modo seguro não está ligado.' }
    $e = Get-Content -LiteralPath (Join-Path $guarda 'estado.json') -Raw -Encoding UTF8 | ConvertFrom-Json
    foreach ($a in $e.tirados) { if ($a -and (Test-Path -LiteralPath (Join-Path $guarda $a))) {
        if (Test-Path -LiteralPath (Join-Path $raiz $a)) { throw "$a já existe na pasta do Azimuth; não vou escrever por cima. A cópia guardada está em $guarda" }
        Move-Item -LiteralPath (Join-Path $guarda $a) -Destination (Join-Path $raiz $a) } }
    if ($e.mediaoverride -and (Test-Path -LiteralPath "$($e.mediaoverride).modo-seguro")) {
        if (Test-Path -LiteralPath $e.mediaoverride) { throw "$($e.mediaoverride) foi criada de novo durante o modo seguro; a cópia guardada continua ao lado, em mediaoverride.modo-seguro. Confira as duas antes de juntar." }
        Rename-Item -LiteralPath "$($e.mediaoverride).modo-seguro" -NewName 'mediaoverride' -ErrorAction Stop
    }
    if ($e.tinhaLista) { Copy-Item -LiteralPath (Join-Path $guarda 'platform-disabled.txt') -Destination $lista -Force } elseif (Test-Path -LiteralPath $lista) { Remove-Item -LiteralPath $lista }
    Remove-Item -LiteralPath (Join-Path $guarda 'estado.json'); if (Test-Path -LiteralPath (Join-Path $guarda 'platform-disabled.txt')) { Remove-Item -LiteralPath (Join-Path $guarda 'platform-disabled.txt') }
    'Modo seguro DESLIGADO: tudo voltou como estava.'
}
