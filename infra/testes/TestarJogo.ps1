<# TestarJogo.ps1 - abre o jogo de verdade até a tela inicial, confere o que carregou e fecha. Não aperta nenhuma tecla.
   ATENÇÃO: basta alguém apertar A na tela inicial para o jogo regravar o perfil. Por isso este teste só roda numa pasta isolada (PrepararJogoIsolado.ps1).
   .\infra\testes\TestarJogo.ps1 [-Nome texto] [-Segundos 35] [-Esperados DesbloqueioMenus.dll,...]
   Usa a opção do próprio Azimuth --skip-launcher. Saída: uma linha por conferência e build-infra\testes-jogo\<nome>.txt/.png #>
param([string]$Nome = 'completo', [int]$Segundos = 35, [string[]]$Esperados, [switch]$SemPlataforma)
Import-Module (Join-Path (Split-Path $PSScriptRoot) 'ModsFH3.psm1') -Force -DisableNameChecking
$raiz = Get-RaizMods; $pasta = Join-Path $raiz 'build-infra\testes-jogo'; New-Item -ItemType Directory -Force $pasta | Out-Null
if (-not (Test-Path (Join-Path $raiz 'ISOLADO.txt'))) { throw 'Rode numa pasta feita por PrepararJogoIsolado.ps1: o jogo regrava o save se alguém passar da tela inicial.' }
if (Test-JogoAberto) { throw 'O jogo já está aberto.' }
if (-not ('Janela' -as [type])) { Add-Type @"
using System; using System.Runtime.InteropServices; using System.Text; using System.Collections.Generic;
public static class Janela {
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  delegate bool E(IntPtr h, IntPtr l); [DllImport("user32.dll")] static extern bool EnumWindows(E e, IntPtr l);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern IntPtr FindWindowEx(IntPtr p, IntPtr a, string c, string t);
  [DllImport("user32.dll")] static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  public struct R { public int a, b, c, d; }
  // texto dos avisos (MessageBox) deste processo
  public static List<string> Avisos(uint pid, bool fechar) { var l = new List<string>(); EnumWindows((h, x) => { uint p; GetWindowThreadProcessId(h, out p); if (p == pid && IsWindowVisible(h)) { var c = new StringBuilder(64); GetClassName(h, c, 64); if (c.ToString() == "#32770") { var t = new StringBuilder(2000); GetWindowText(h, t, 2000); var s = t.ToString(); IntPtr k = IntPtr.Zero; while ((k = FindWindowEx(h, k, "Static", null)) != IntPtr.Zero) { GetWindowText(k, t, 2000); if (t.Length > 0) s += " | " + t; } l.Add(s); if (fechar) PostMessage(h, 0x10, IntPtr.Zero, IntPtr.Zero); } } return true; }, IntPtr.Zero); return l; }
}
"@ }
Add-Type -AssemblyName System.Drawing
function Foto([IntPtr]$h, [string]$arq) {
    [void][Janela]::SetProcessDPIAware(); $r = New-Object Janela+R; [void][Janela]::GetWindowRect($h, [ref]$r)
    $b = New-Object Drawing.Bitmap ($r.c - $r.a), ($r.d - $r.b); $g = [Drawing.Graphics]::FromImage($b); $dc = $g.GetHdc()
    [void][Janela]::PrintWindow($h, $dc, 2); $g.ReleaseHdc($dc); $b.Save($arq); $g.Dispose(); $b.Dispose()
}
$saida = [Collections.Generic.List[string]]::new(); $script:falhas = 0
function Conferir($ok, $txt) { if (-not $ok) { $script:falhas++ }; $l = "$(if ($ok) { 'PASSOU' } else { 'FALHOU' })  $txt"; $saida.Add($l); $l }
$t0 = Get-Date
"== $Nome, $($t0.ToString('dd/MM HH:mm:ss')), Controle Inteligente: $((Get-EstadoSeguranca).ControleInteligente)" | Tee-Object -Variable cab; $saida.Add($cab)
$p = Start-Process (Join-Path $raiz 'azimuth.exe') -ArgumentList '--skip-launcher' -WorkingDirectory $raiz -PassThru
$avisos = @()
while (((Get-Date) - $t0).TotalSeconds -lt $Segundos -and -not $p.HasExited) { Start-Sleep -Milliseconds 700; $avisos += [Janela]::Avisos($p.Id, $true) }
$p.Refresh(); $vivo = -not $p.HasExited
Conferir $vivo "o jogo continua aberto depois de $Segundos s$(if (-not $vivo) { " (saiu com $('0x{0:X}' -f $p.ExitCode))" })"
if ($vivo) {
    Conferir $p.Responding 'a janela responde'
    $dlls = @($p.Modules | Where-Object { $_.FileName -like "$raiz\*" } | ForEach-Object { $_.ModuleName }); $saida.Add("INFO    módulos da pasta: $($dlls -join ', ')"); $saida[-1]
    foreach ($e in $Esperados) { Conferir ($dlls -contains $e) "$e está carregada no processo" }
    if ($SemPlataforma) { Conferir (-not ($dlls | Where-Object { $_ -in 'DINPUT8.dll', 'winmm.dll' -or $_ -match 'Desbloqueio|Enhanced|Nitro|Spacers|NoPause' })) 'nenhuma DLL de mod no processo' }
    try { Foto $p.MainWindowHandle (Join-Path $pasta "$Nome.png") } catch { $saida.Add("INFO    sem foto: $_") }
    [void]$p.CloseMainWindow(); $fechou = $p.WaitForExit(20000); Conferir $fechou 'fechou pela janela, sem ser morto'
    if (-not $fechou) { Stop-Process -Id $p.Id }   # só o processo que este teste abriu
}
foreach ($a in $avisos) { $saida.Add("AVISO   $a"); $saida[-1] }
if (-not $SemPlataforma) {
    $log = Get-Content -LiteralPath (Join-Path $raiz 'fh3-mods\platform.log') -Encoding UTF8; $novo = (Get-Item (Join-Path $raiz 'fh3-mods\platform.log')).LastWriteTime -ge $t0
    Conferir $novo "a plataforma registrou a sessão: $($log[0] -replace '^\S+ ', '' -replace ' in .*')"
    foreach ($e in $Esperados | Where-Object { $_ -notin 'DINPUT8.dll', 'winmm.dll', 'NoPause.dll' }) { Conferir ([bool]($log -match "^\S+ loaded $([regex]::Escape($e))")) "registro: loaded $e" }
    $ruins = @($log | Where-Object { $_ -cmatch 'FAILED|faulted|fh3mod_init (crashed|returned)|CRASH:|too old' }); Conferir (-not $ruins) "sem falhas no registro$(if ($ruins) { ': ' + ($ruins[0..2] -join ' / ') })"
}
$quedas = @(Get-ChildItem (Join-Path $raiz 'fh3-mods\crashes'), (Join-Path $raiz 'data\logs') -File | Where-Object { $_.LastWriteTime -ge $t0 -and $_.Name -match 'crash|\.dmp$' }); Conferir (-not $quedas) "nenhuma queda registrada$(if ($quedas) { ': ' + $quedas[0].Name })"
$bl = @(Get-BloqueiosWindows $t0 | Where-Object { $_.Quando -ge $t0 }); Conferir (-not $bl) "nenhum bloqueio novo do Windows$(if ($bl) { ': ' + $bl[0].Arquivo })"
[IO.File]::WriteAllLines((Join-Path $pasta "$Nome.txt"), $saida, (New-Object Text.UTF8Encoding $true)); exit $(if ($script:falhas) { 1 } else { 0 })
