<# TestarInfra.ps1 - testa Instalar.ps1 e ModoSeguro.ps1 numa pasta de mentira, sem tocar na instalação de verdade.
   .\infra\testes\TestarInfra.ps1 [-Barrada <dll que o Windows recusa>]     Precisa de um Compilar.ps1 já feito e do jogo fechado.
   Rode no PowerShell 7 e no 5.1, um depois do outro: o "jogo aberto" de um faria o outro recusar. #>
param([string]$Barrada)
Import-Module (Join-Path (Split-Path $PSScriptRoot) 'ModsFH3.psm1') -Force -DisableNameChecking
$real = Get-RaizMods; $Caixa = Join-Path $real "build-infra\caixa-$($PSVersionTable.PSVersion.Major)"
if (Test-JogoAberto) { throw 'Feche o jogo antes.' }
if (Test-Path -LiteralPath $Caixa) { Remove-Item -LiteralPath $Caixa -Recurse -Force }
foreach ($d in 'fh3-mods', 'data', 'jogo\Mount\mediaoverride', 'backups', 'build-infra\saida') { New-Item -ItemType Directory -Force (Join-Path $Caixa $d) | Out-Null }
Copy-Item (Join-Path $real 'infra') $Caixa -Recurse; Copy-Item (Join-Path $real 'build-infra\saida\*') (Join-Path $Caixa 'build-infra\saida') -Recurse
Copy-Item (Join-Path $real 'fh3-mods\*.dll') (Join-Path $Caixa 'fh3-mods'); 'a' | Set-Content (Join-Path $Caixa 'jogo\Mount\mediaoverride\a.txt')
[IO.File]::WriteAllText((Join-Path $Caixa 'data\azimuth.ini'), "[title-4ce1dfab]`r`nfolder=jogo`r`n", [Text.Encoding]::Unicode)
[IO.File]::WriteAllText((Join-Path $Caixa 'fh3-mods\platform-disabled.txt'), "# lista de antes`r`n")
# arquivos do próprio Windows fazem o papel da versão anterior das DLLs e do jogo aberto
Copy-Item "$env:SystemRoot\System32\version.dll" (Join-Path $Caixa 'DINPUT8.dll'); Copy-Item "$env:SystemRoot\System32\winmm.dll" (Join-Path $Caixa 'winmm.dll'); Copy-Item "$env:SystemRoot\System32\ping.exe" (Join-Path $Caixa 'azimuth.exe')
Add-Content (Join-Path $Caixa 'build-infra\saida\nitro\NitroSystemII.dll') 'x'
Set-Location $Caixa; $ps = (Get-Process -Id $PID).Path; $ok = 0; $ruim = 0
function T($c, $n) { if ($c) { $script:ok++ } else { $script:ruim++; "FALHOU: $n`n$($script:x.S)" } }
function Rodar { param($s) $a = $args; $o = & $ps -NoProfile -File ".\infra\$s" @a 2>&1 | Out-String; [pscustomobject]@{ S = $o; C = $LASTEXITCODE } }
function Foto { Get-ChildItem -Recurse -File . | Where-Object { $_.FullName.Substring($Caixa.Length) -notmatch '^\\(infra|build-infra|backups)\\' } | Sort-Object FullName | ForEach-Object { "$($_.FullName) $(Get-Hash256 $_.FullName)" } }
$f0 = Foto
$x = Rodar Instalar.ps1 -Id nitro; T ($x.C -eq 1 -and $x.S -match 'RECUSADO') 'arquivo alterado depois de compilado é recusado'
T (-not (Compare-Object $f0 (Foto))) 'nada mudou na recusa por hash'
if ($Barrada) {
# manifesto apontando para uma DLL que o Windows barra
$m = Get-Content build-infra\saida\manifesto.json -Raw -Encoding UTF8; $bom = Get-Item build-infra\saida\dev-menu\DesbloqueioMenus.dll; Copy-Item $bom.FullName .\boa.guardada
Copy-Item $Barrada $bom.FullName -Force; $h = Get-Hash256 $Barrada; $j = $m | ConvertFrom-Json; ($j.componentes | Where-Object id -eq 'dev-menu').sha256 = $h; $j | ConvertTo-Json -Depth 6 | Set-Content build-infra\saida\manifesto.json -Encoding UTF8
$f1 = Foto; $x = Rodar Instalar.ps1 -Id dev-menu -Esperar 0
if ($x.S -match 'INSTALADO      Dev') { 'NOTA: o Windows passou a aceitar a DLL que estava barrada; o caso de recusa ficou sem teste aqui' } else { T ($x.C -eq 1 -and $x.S -match 'NÃO INSTALADO|N.O INSTALADO') 'DLL barrada não é instalada'; T (-not (Compare-Object $f1 (Foto))) 'a versão boa continua no lugar' }
Move-Item .\boa.guardada $bom.FullName -Force; Set-Content build-infra\saida\manifesto.json $m -Encoding UTF8 -NoNewline
} else { "NÃO EXECUTADO: recusa de DLL barrada (use -Barrada)" }
$x = Rodar Instalar.ps1 -Id mod-platform; T ($x.C -eq 0 -and $x.S -match 'INSTALADO') "instala a plataforma: $($x.S)"
T ((Get-Hash256 DINPUT8.dll) -eq (Get-Hash256 build-infra\saida\mod-platform\DINPUT8.dll)) 'hash confere no lugar'
$x = Rodar Instalar.ps1 -Id mod-platform; T ($x.S -match 'INSTALADO' -and (Get-ChildItem backups\instalacoes).Count -eq 1) 'instalar de novo não faz cópia repetida'
$n = @(Get-ChildItem backups\instalacoes)[0].Name; $x = Rodar Instalar.ps1 -Voltar $n
T ($x.C -eq 0 -and ($f0 -match 'DINPUT8') -like "*$((Get-Hash256 DINPUT8.dll))") 'voltar devolve a DLL anterior'
# modo seguro
$f2 = Foto; $x = Rodar ModoSeguro.ps1 -Entrar; T ($x.C -eq 0 -and (Get-Content fh3-mods\platform-disabled.txt).Count -eq 5) 'modo seguro desliga os 4 mods'
$x = Rodar ModoSeguro.ps1 -Entrar; T ($x.C -ne 0) 'entrar duas vezes é recusado'
$x = Rodar ModoSeguro.ps1 -Sair; T ($x.C -eq 0 -and -not (Compare-Object $f2 (Foto))) 'sair volta byte a byte'
$x = Rodar ModoSeguro.ps1 -Entrar -Manter dev-menu; T (-not ((Get-Content fh3-mods\platform-disabled.txt) -match 'desbloqueio')) 'mantém o Dev Menu'; [void](Rodar ModoSeguro.ps1 -Sair)
$x = Rodar ModoSeguro.ps1 -Entrar -SemPlataforma; T (-not (Test-Path DINPUT8.dll) -and -not (Test-Path winmm.dll)) 'sem plataforma tira as duas DLLs'
T (-not (Test-Path jogo\Mount\mediaoverride) -and (Test-Path jogo\Mount\mediaoverride.modo-seguro\a.txt)) 'sem plataforma guarda a mediaoverride'
$x = Rodar ModoSeguro.ps1 -Sair; T (-not (Compare-Object $f2 (Foto))) 'sem plataforma: volta byte a byte'
[void](Rodar ModoSeguro.ps1 -Entrar -SemPlataforma); New-Item -ItemType Directory jogo\Mount\mediaoverride | Out-Null; $x = Rodar ModoSeguro.ps1 -Sair; T ($x.C -ne 0 -and (Test-Path jogo\Mount\mediaoverride.modo-seguro\a.txt)) 'mediaoverride nova: não escreve por cima'
Remove-Item jogo\Mount\mediaoverride; $x = Rodar ModoSeguro.ps1 -Sair; T ($x.C -eq 0 -and -not (Compare-Object $f2 (Foto))) 'depois de resolver, volta tudo'
Rename-Item fh3-mods\platform-disabled.txt x.bak; [void](Rodar ModoSeguro.ps1 -Entrar); [void](Rodar ModoSeguro.ps1 -Sair); T (-not (Test-Path fh3-mods\platform-disabled.txt)) 'sem lista antes: sem lista depois'; Rename-Item fh3-mods\x.bak platform-disabled.txt
# com o "jogo" aberto
$p = Start-Process .\azimuth.exe -ArgumentList '-n','15','127.0.0.1' -PassThru -WindowStyle Hidden; Start-Sleep 1
$x = Rodar Instalar.ps1 -Id mod-platform; T ($x.C -ne 0 -and $x.S -match 'Feche o jogo') 'jogo aberto: não instala'
$x = Rodar ModoSeguro.ps1 -Entrar; T ($x.C -ne 0 -and $x.S -match 'Feche o jogo') 'jogo aberto: modo seguro recusado'
Stop-Process -Id $p.Id
"$ok ok, $ruim falhas (PowerShell $($PSVersionTable.PSVersion))"
Set-Location $real; Remove-Item -LiteralPath $Caixa -Recurse -Force; exit $(if ($ruim) { 1 } else { 0 })
