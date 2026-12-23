<# BaixarFerramentas.ps1 - baixa o compilador e o CMake dos sites oficiais e confere o SHA-256 antes de extrair em tools\.
   .\infra\BaixarFerramentas.ps1     Não instala nada no Windows e não precisa de administrador. #>
Import-Module (Join-Path $PSScriptRoot 'ModsFH3.psm1') -Force -DisableNameChecking
$ProgressPreference = 'SilentlyContinue'; $t = Join-Path (Get-RaizMods) 'tools'; New-Item -ItemType Directory -Force "$t\dl" | Out-Null
$lista = @(
    @{ pasta = 'llvm-mingw-20261215-ucrt-x86_64'; zip = 'llvm-mingw.zip'; url = 'https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-ucrt-x86_64.zip'; sha = '3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797' }
    @{ pasta = 'cmake-4.5.2-windows-x86_64'; zip = 'cmake.zip'; url = 'https://github.com/Kitware/CMake/releases/download/v4.5.2/cmake-4.5.2-windows-x86_64.zip'; sha = '146cb18047db605762c0ac1297fc52236d6d03ac0b866a40bbd680534d96d01d' }
)
foreach ($f in $lista) {
    if (Test-Path -LiteralPath (Join-Path $t $f.pasta)) { "já existe  $($f.pasta)"; continue }
    $z = Join-Path "$t\dl" $f.zip
    if (-not (Test-Path -LiteralPath $z)) { Invoke-WebRequest -UseBasicParsing -Uri $f.url -OutFile $z }
    if ((Get-Hash256 $z) -ne $f.sha) { throw "$($f.zip): SHA-256 diferente do esperado. Apague o arquivo e baixe de novo; não extraí nada." }
    Expand-Archive -LiteralPath $z -DestinationPath $t; "pronto     $($f.pasta)"
}
