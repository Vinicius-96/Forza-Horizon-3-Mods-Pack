<# Instalar.ps1 - instala o que o Compilar.ps1 gerou, só se o Windows aceitar o arquivo, com cópia do anterior.
   .\infra\Instalar.ps1 -Id dev-menu            Instala build-infra\saida\dev-menu
   .\infra\Instalar.ps1 -Listar                 Mostra as cópias guardadas
   .\infra\Instalar.ps1 -Voltar <pasta>         Volta uma cópia guardada (nome mostrado por -Listar)
   -Esperar <segundos> é quanto insistir com o mesmo arquivo se a primeira consulta for recusada (padrão 90).
   Se o Windows recusar o arquivo novo, nada muda: a versão que funciona continua instalada. #>
param([string[]]$Id, [switch]$Listar, [string]$Voltar, [int]$Esperar = 90)
Import-Module (Join-Path $PSScriptRoot 'ModsFH3.psm1') -Force -DisableNameChecking
$raiz = Get-RaizMods; $guarda = Join-Path $raiz 'backups\instalacoes'
if ($Listar) { Get-ChildItem -LiteralPath $guarda -Directory -ErrorAction SilentlyContinue | ForEach-Object { $_.Name }; exit 0 }
if (-not $Id -and -not $Voltar) { throw 'Diga o que instalar: -Id <componente> (ver componentes.json)' }
if (Test-JogoAberto) { throw 'Feche o jogo (Azimuth) antes de instalar.' }

function Troca([string]$Novo, [string]$Destino, [string]$Nome, [string]$Marca) {
    $w = Wait-AceitoPeloWindows $Novo $Esperar
    if (-not $w.Aceito) { "NÃO INSTALADO  ${Nome}: $($w.Texto) (erro $($w.Erro)). A versão atual continua. Confira este mesmo arquivo mais tarde; não recompile só para tentar de novo."; return $false }
    $h = Get-Hash256 $Novo; $tmp = "$Destino.novo"
    if (Test-Path -LiteralPath $Destino) {
        if ((Get-Hash256 $Destino) -eq $h) { "JÁ INSTALADO   $Nome [$($h.Substring(0,12))]"; return $true }
        $b = Join-Path $guarda "$(Get-Date -Format 'yyyyMMdd-HHmmss')-$Marca"; New-Item -ItemType Directory -Force -Path $b | Out-Null
        Copy-Item -LiteralPath $Destino -Destination $b
        $ini = [IO.Path]::ChangeExtension($Destino, '.ini'); if (Test-Path -LiteralPath $ini) { Copy-Item -LiteralPath $ini -Destination $b }
        "CÓPIA          $(Split-Path -Leaf $b)"
    }
    # copia ao lado, confere e só então troca: nunca fica uma DLL pela metade no lugar da boa
    Copy-Item -LiteralPath $Novo -Destination $tmp -Force
    if ((Get-Hash256 $tmp) -ne $h) { Remove-Item -LiteralPath $tmp; throw "a cópia de $Nome saiu diferente do original" }
    Move-Item -LiteralPath $tmp -Destination $Destino -Force
    $w = Test-AceitoPeloWindows $Destino
    if (-not $w.Aceito) {
        if ($b) { Copy-Item -LiteralPath (Join-Path $b (Split-Path -Leaf $Destino)) -Destination $Destino -Force; "VOLTOU         ${Nome}: o Windows recusou o arquivo já no lugar; a versão anterior foi posta de volta"; return $false }
        "ATENÇÃO        ${Nome}: instalado, mas o Windows recusa ($($w.Texto))"; return $false
    }
    "INSTALADO      $Nome $((Get-InfoPE $Destino).Versao) [$($h.Substring(0,12))]"; return $true
}
$ruim = 0
if ($Voltar) {
    $p = Join-Path $guarda $Voltar; if (-not (Test-Path -LiteralPath $p)) { throw "Cópia não encontrada: $Voltar (use -Listar)" }
    foreach ($f in Get-ChildItem -LiteralPath $p -Filter *.dll) {
        $c = Get-Componentes | Where-Object { (Split-Path -Leaf $_.instalado) -eq $f.Name }
        $x = @(Troca $f.FullName (Join-Path $raiz $c.instalado) $c.nome $c.id); $x | Where-Object { $_ -is [string] }; if (-not $x[-1]) { $ruim++ }
    }
} else {
    $mf = Join-Path $raiz 'build-infra\saida\manifesto.json'; if (-not (Test-Path -LiteralPath $mf)) { throw 'Rode antes .\infra\Compilar.ps1' }
    $man = (Get-Content -LiteralPath $mf -Raw -Encoding UTF8 | ConvertFrom-Json).componentes
    foreach ($c in Get-Componentes $Id) {
        $m = $man | Where-Object { $_.id -eq $c.id }; $novo = Join-Path $raiz "build-infra\saida\$($c.id)\$($c.saida)"
        if (-not $m -or -not $m.compilou -or -not (Test-Path -LiteralPath $novo)) { "SEM ARQUIVO    $($c.nome): compile antes"; $ruim++; continue }
        if ($m.validacao -or ($m.testes -match 'FALHOU')) { "RECUSADO       $($c.nome): a compilação tem problemas no manifesto"; $ruim++; continue }
        if ((Get-Hash256 $novo) -ne $m.sha256) { "RECUSADO       $($c.nome): o arquivo mudou depois de compilado (hash diferente do manifesto)"; $ruim++; continue }
        $x = @(Troca $novo (Join-Path $raiz $c.instalado) $c.nome $c.id); $x | Where-Object { $_ -is [string] }; if (-not $x[-1]) { $ruim++ }
    }
}
exit [int]($ruim -gt 0)
