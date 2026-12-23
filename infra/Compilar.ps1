<# Compilar.ps1 - compila do zero, testa, valida, (assina) e registra os mods que têm código-fonte. NÃO instala nada.
   .\infra\Compilar.ps1                         Todos
   .\infra\Compilar.ps1 -Id dev-menu,nitro      Só os citados
   .\infra\Compilar.ps1 -Conferir               Compila duas vezes e exige arquivos idênticos (compilação reproduzível)
   .\infra\Compilar.ps1 -Assinar                Assina com o certificado de FH3_CERT_THUMBPRINT (ver BUILD_AND_SIGNING.md)
   Resultado: build-infra\saida\<id>\ e build-infra\saida\manifesto.json. Sai com 0 se nada falhou.
   Se o Windows recusar um arquivo novo, NÃO recompile para tentar outra vez: confira o MESMO arquivo mais tarde. #>
param([string[]]$Id, [switch]$Conferir, [switch]$Assinar, [int]$Tarefas = 6)
Import-Module (Join-Path $PSScriptRoot 'ModsFH3.psm1') -Force -DisableNameChecking
$ErrorActionPreference = 'Continue'   # os compiladores escrevem avisos na saída de erro; o que vale é o código de saída
$raiz = Get-RaizMods; $obra = Join-Path $raiz 'build-infra'; $saida = Join-Path $obra 'saida'
$bin = (Get-ChildItem -LiteralPath (Join-Path $raiz 'tools') -Directory -Filter 'llvm-mingw-*' | Select-Object -Last 1).FullName + '\bin'
$cm = (Get-ChildItem -LiteralPath (Join-Path $raiz 'tools') -Directory -Filter 'cmake-*' | Select-Object -Last 1).FullName + '\bin\cmake.exe'
foreach ($f in "$bin\x86_64-w64-mingw32-clang++.exe", $cm) { if (-not (Test-Path -LiteralPath $f)) { throw "Ferramenta não encontrada: $f" } }
$env:PATH = "$bin;$(Split-Path $cm);$env:PATH"
$cxx = "$bin\x86_64-w64-mingw32-clang++.exe" -replace '\\', '/'; $rc = "$bin\x86_64-w64-mingw32-windres.exe" -replace '\\', '/'; $mk = "$bin\mingw32-make.exe" -replace '\\', '/'
New-Item -ItemType Directory -Force -Path $saida | Out-Null

function Limpa([string]$Pasta) {   # só pastas desta ferramenta, dentro de build-infra
    if (-not $Pasta.StartsWith("$obra\")) { throw "fora de build-infra: $Pasta" }
    if (Test-Path -LiteralPath $Pasta) { Remove-Item -LiteralPath $Pasta -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $Pasta | Out-Null
}
function Compila($c, [string]$Pasta) {
    Limpa $Pasta; $src = Join-Path $raiz $c.fonte; $log = "$Pasta\compilacao.log"
    if ($c.tipo -like 'cmake*') {
        $a = @('-S', $src, '-B', $Pasta, '-G', 'MinGW Makefiles', '-DCMAKE_BUILD_TYPE=Release', "-DCMAKE_MAKE_PROGRAM=$mk")
        $a += if ($c.toolchain) { "-DCMAKE_TOOLCHAIN_FILE=$(($src + '/' + $c.toolchain) -replace '\\','/')" } else { "-DCMAKE_CXX_COMPILER=$cxx", "-DCMAKE_RC_COMPILER=$rc" }
        & $cm @a *> $log; if ($LASTEXITCODE) { return $false }
        & $cm --build $Pasta --target $c.alvo -j $Tarefas *>> $log; return ($LASTEXITCODE -eq 0)
    }
    Push-Location $src
    try {
        $extra = @()
        if ($c.recurso) { & $rc $c.recurso -O coff -o "$Pasta\versao.o" *> $log; if ($LASTEXITCODE) { return $false }; $extra = @("$Pasta\versao.o") }
        $op = $c.opcoes | ForEach-Object { if ($PSVersionTable.PSVersion.Major -lt 7) { $_ -replace '"', '\"' } else { $_ } }
        & $cxx @op @($c.fontes) @extra @($c.libs) '-Wl,--no-insert-timestamp' -o "$Pasta\$($c.saida)" *>> $log; return ($LASTEXITCODE -eq 0)
    } finally { Pop-Location }
}
function RodaTeste([string]$Exe) {   # um teste recém-compilado também pode ser barrado pelo Windows: isso não é falha do código
    $w = Wait-AceitoPeloWindows $Exe
    if (-not $w.Aceito) { return [pscustomobject]@{ Estado = 'BLOQUEADO POR REQUISITO EXTERNO'; Texto = $w.Texto } }
    $t = & $Exe 2>&1 | Out-String; [pscustomobject]@{ Estado = $(if ($LASTEXITCODE -eq 0) { 'PASSOU' } else { 'FALHOU' }); Texto = ($t.Trim() -split "`n")[-1].Trim() }
}

$sac = (Get-EstadoSeguranca).ControleInteligente; "Controle Inteligente de Aplicativos: $sac"
$man = @(); $falhas = 0
foreach ($c in Get-Componentes $Id | Where-Object { $_.fonte }) {
    $r = [ordered]@{ id = $c.id; versao = $c.versao; arquivo = $c.saida; sha256 = ''; compilou = $false; reproduzivel = 'NÃO EXECUTADO'; validacao = @(); testes = @(); assinatura = 'sem assinatura'; windows = 'NÃO EXECUTADO' }
    $relogio = [Diagnostics.Stopwatch]::StartNew(); $pasta = Join-Path $obra "obra\$($c.id)"
    if (-not (Compila $c $pasta)) { "FALHOU    $($c.nome): não compilou, ver $pasta\compilacao.log"; $falhas++; $man += [pscustomobject]$r; continue }
    $r.compilou = $true; $dll = Join-Path $pasta $c.saida; $i = Get-InfoPE $dll; $v = @()
    if (-not $i.X64) { $v += 'não é x64' }; if (-not $i.ASLR -or -not $i.DEP) { $v += 'sem ASLR/DEP' }; if ($i.EscreveExecuta) { $v += 'seção gravável e executável' }
    if (-not $i.Versao -or -not $i.Versao.StartsWith($c.versao)) { $v += "versão do arquivo ($($i.Versao)) diferente da registrada ($($c.versao))" }
    if ($i.Original -ne $c.saida) { $v += "nome original '$($i.Original)'" }
    foreach ($n in $c.exporta) { if ($i.Exporta -notcontains $n) { $v += "não exporta $n" } }
    $fora = $i.Importa | Where-Object { $_ -notmatch '^api-ms-win-crt-' -and -not (Test-Path -LiteralPath "$env:SystemRoot\System32\$_") }
    if ($fora) { $v += "depende de DLL que não é do Windows: $($fora -join ', ')" }
    $r.validacao = $v; if ($v) { $falhas++ }
    if ($Conferir) {
        $p2 = Join-Path $obra "obra\$($c.id)-2"
        $r.reproduzivel = if ((Compila $c $p2) -and (Get-Hash256 $dll) -eq (Get-Hash256 (Join-Path $p2 $c.saida))) { 'PASSOU' } else { $falhas++; 'FALHOU' }
    }
    foreach ($t in $c.testes) {
        Push-Location (Join-Path $raiz $c.fonte); $exe = "$pasta\teste_$($t.nome).exe"
        $op = $t.opcoes | ForEach-Object { if ($PSVersionTable.PSVersion.Major -lt 7) { $_ -replace '"', '\"' } else { $_ } }
        & $cxx -std=c++20 -O2 -fms-extensions -static -DNOMINMAX -DWIN32_LEAN_AND_MEAN -DUNICODE -D_UNICODE @op @($t.fontes) '-Wl,--no-insert-timestamp' -o $exe *> "$pasta\teste.log"; $ruim = $LASTEXITCODE; Pop-Location
        $x = if ($ruim) { [pscustomobject]@{ Estado = 'FALHOU'; Texto = 'não compilou' } } else { RodaTeste $exe }
        if ($x.Estado -eq 'FALHOU') { $falhas++ }; $r.testes += "$($t.nome): $($x.Estado) ($($x.Texto))"
    }
    foreach ($t in $c.testes_prontos) { $x = RodaTeste (Join-Path $pasta $t); if ($x.Estado -eq 'FALHOU') { $falhas++ }; $r.testes += "$($t): $($x.Estado) ($($x.Texto))" }
    if ($Assinar) { $a = Add-AssinaturaMod $dll; $r.assinatura = $a.Texto; if (-not $a.Ok) { $falhas++ } }
    $r.sha256 = Get-Hash256 $dll; $w = Wait-AceitoPeloWindows $dll; $r.windows = $w.Texto
    $d = Join-Path $saida $c.id; New-Item -ItemType Directory -Force -Path $d | Out-Null; Copy-Item -LiteralPath $dll -Destination $d -Force
    "{0,-9} {1} {2} [{3}] em {4:n0} s; Windows: {5}{6}{7}{8}" -f $(if ($v) { 'FALHOU' } else { 'OK' }), $c.nome, $c.versao, $r.sha256.Substring(0, 12), $relogio.Elapsed.TotalSeconds, $w.Texto,
        $(if ($Conferir) { "; reproduzível: $($r.reproduzivel)" }), $(if ($r.testes) { '; testes: ' + ($r.testes -join ', ') }), $(if ($v) { '; problemas: ' + ($v -join ', ') })
    $man += [pscustomobject]$r
}
# o manifesto guarda também o que foi compilado antes e não entrou nesta rodada
$mf = Join-Path $saida 'manifesto.json'; $velho = @(if (Test-Path -LiteralPath $mf) { (Get-Content -LiteralPath $mf -Raw -Encoding UTF8 | ConvertFrom-Json).componentes | Where-Object { @($man | ForEach-Object { $_.id }) -notcontains $_.id } })
[ordered]@{ gerado = (Get-Date -Format s); compilador = (& $cxx --version | Select-Object -First 1); controle_inteligente = $sac; componentes = @($velho) + $man } | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $mf -Encoding UTF8
"Falhas: $falhas. Manifesto: build-infra\saida\manifesto.json"
exit [int]($falhas -gt 0)
