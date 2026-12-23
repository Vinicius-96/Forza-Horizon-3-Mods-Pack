# ModsFH3.psm1 - funções comuns da infraestrutura dos mods do FH3 (PowerShell 5.1 ou 7).
# Nada aqui altera configuração de segurança do Windows: o estado do Controle Inteligente de Aplicativos é só lido.
$ErrorActionPreference = 'Stop'
$script:Raiz = Split-Path -Parent $PSScriptRoot

function Get-RaizMods { $script:Raiz }
function Get-Componentes {
    param([string[]]$Id)
    $c = (Get-Content -LiteralPath (Join-Path $PSScriptRoot 'componentes.json') -Raw -Encoding UTF8 | ConvertFrom-Json).componentes
    if ($Id) {
        foreach ($i in $Id) { if (-not ($c | Where-Object { $_.id -eq $i })) { throw "Componente desconhecido: $i. Existem: $(($c | ForEach-Object { $_.id }) -join ', ')" } }
        $c = $c | Where-Object { $Id -contains $_.id }
    }
    $c
}
function Get-Hash256([string]$Arquivo) {
    # direto no .NET: Get-FileHash some quando o PowerShell 5.1 é aberto de dentro do 7
    $f = [IO.File]::Open((Convert-Path -LiteralPath $Arquivo), 'Open', 'Read', 'ReadWrite,Delete'); $s = [Security.Cryptography.SHA256]::Create()
    try { -join ($s.ComputeHash($f) | ForEach-Object { $_.ToString('x2') }) } finally { $f.Dispose(); $s.Dispose() }
}
function Test-JogoAberto { [bool](Get-Process -Name 'azimuth', 'forza*' -ErrorAction SilentlyContinue) }

function Get-EstadoSeguranca {
    $r = [ordered]@{ ControleInteligente = 'desconhecido'; Antivirus = 'desconhecido'; TempoReal = 'desconhecido' }
    try {
        $m = Get-MpComputerStatus -ErrorAction Stop
        $r.ControleInteligente = switch ("$($m.SmartAppControlState)") { 'On' { 'Ativado' } 'Off' { 'Desativado' } 'Eval' { 'Avaliação' } default { "$_" } }
        $r.Antivirus = $m.AntivirusEnabled; $r.TempoReal = $m.RealTimeProtectionEnabled
    } catch { }
    [pscustomobject]$r
}

# Significado dos erros de carregamento (os mesmos de refs/MP_corrigido/src/load_errors.hpp).
function Get-TextoErro([int]$Erro) {
    switch ($Erro) {
        0 { 'aceito' }
        4551 { 'barrado pelo Controle Inteligente de Aplicativos: sem assinatura confiável nem reputação conhecida' }
        { $_ -in 4556, 4557 } { 'barrado: o serviço de reputação classificou o arquivo como inseguro' }
        { $_ -in 4558, 4559, 4580, 4581, 4582 } { 'barrado: o serviço de reputação recusou o arquivo ou não respondeu' }
        577 { 'assinatura digital inválida' }
        { $_ -in 225, 226 } { 'barrado pelo antivírus' }
        1260 { 'barrado por uma política deste computador' }
        5 { 'acesso negado' }
        32 { 'arquivo em uso por outro programa' }
        126 { 'falta uma DLL de que ele depende' }
        127 { 'uma DLL de que ele depende é de outra versão' }
        193 { 'arquivo danificado ou que não é de 64 bits' }
        1114 { 'o código de início da DLL falhou' }
        default { 'motivo desconhecido' }
    }
}

# Pergunta ao próprio Windows se ele aceita carregar a DLL. O arquivo é só mapeado (DONT_RESOLVE_DLL_REFERENCES): nenhum
# código dele roda. É a mesma conferência que o Azimuth enfrenta ao carregar os mods.
function Test-AceitoPeloWindows([string]$Arquivo) {
    if (-not ('FH3.Kernel' -as [type])) {
        Add-Type -Namespace FH3 -Name Kernel -MemberDefinition @'
[DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)] public static extern System.IntPtr LoadLibraryExW(string f, System.IntPtr h, uint fl);
[DllImport("kernel32.dll")] public static extern bool FreeLibrary(System.IntPtr h);
[DllImport("kernel32.dll")] public static extern bool SetThreadErrorMode(uint m, out uint old);
'@
    }
    $p = (Resolve-Path -LiteralPath $Arquivo).ProviderPath
    [uint32]$velho = 0; [uint32]$lixo = 0
    [void][FH3.Kernel]::SetThreadErrorMode(1, [ref]$velho)   # sem janela de erro: o resultado vai para quem chamou
    $h = [FH3.Kernel]::LoadLibraryExW($p, [IntPtr]::Zero, 1)
    $e = [Runtime.InteropServices.Marshal]::GetLastWin32Error()
    [void][FH3.Kernel]::SetThreadErrorMode($velho, [ref]$lixo)
    if ($h -ne [IntPtr]::Zero) { [void][FH3.Kernel]::FreeLibrary($h); $e = 0 } elseif ($e -eq 0) { $e = -1 }
    [pscustomobject]@{ Aceito = ($e -eq 0); Erro = $e; Texto = (Get-TextoErro $e) }
}

# Pasta Mount do jogo, lida da configuração do próprio Azimuth (data\azimuth.ini). $null se não achar.
function Get-PastaMount {
    $raiz = Get-RaizMods; $ini = Join-Path $raiz 'data\azimuth.ini'
    if (-not (Test-Path -LiteralPath $ini)) { return $null }
    $l = Get-Content -LiteralPath $ini | Where-Object { $_ -match '^folder=.' } | Select-Object -First 1
    if (-not $l) { return $null }
    $p = $l.Substring(7).Trim(); if (-not [IO.Path]::IsPathRooted($p)) { $p = Join-Path $raiz $p }
    if ((Split-Path -Leaf $p) -ne 'Mount') { $p = Join-Path $p 'Mount' }
    if (Test-Path -LiteralPath $p) { $p } else { $null }
}

# Um arquivo recém-compilado pode ser recusado na primeira consulta e aceito pouco depois, quando a nuvem da Microsoft
# responde. Aqui o MESMO arquivo é consultado de novo de tempos em tempos; ele nunca é alterado nem recompilado.
function Wait-AceitoPeloWindows([string]$Arquivo, [int]$Segundos = 90) {
    $fim = (Get-Date).AddSeconds($Segundos)
    while ($true) {
        $w = Test-AceitoPeloWindows $Arquivo
        if ($w.Aceito -or $w.Erro -notin 4551, 4559, 4581 -or (Get-Date).AddSeconds(15) -gt $fim) { return $w }
        Start-Sleep -Seconds 15
    }
}

# Cabeçalho PE: arquitetura, proteções, seções, importações, exportações, assinatura e identificação.
function Get-InfoPE([string]$Arquivo) {
    $d = [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $Arquivo).ProviderPath)
    if ($d.Length -lt 512 -or $d[0] -ne 0x4D -or $d[1] -ne 0x5A) { throw "não é um executável do Windows: $Arquivo" }
    $u32 = { param($o) [BitConverter]::ToUInt32($d, $o) }; $u16 = { param($o) [BitConverter]::ToUInt16($d, $o) }
    $o = & $u32 0x3C; $oh = $o + 24; $ns = & $u16 ($o + 6); $sec = $oh + (& $u16 ($o + 20))
    if ((& $u16 $oh) -ne 0x20B) { throw "não é de 64 bits: $Arquivo" }
    $secs = for ($i = 0; $i -lt $ns; $i++) { $s = $sec + 40 * $i
        [pscustomobject]@{ Nome = [Text.Encoding]::ASCII.GetString($d, $s, 8).TrimEnd([char]0); Tam = (& $u32 ($s + 8)); Va = (& $u32 ($s + 12)); Bruto = (& $u32 ($s + 16)); Pos = (& $u32 ($s + 20)); Flags = (& $u32 ($s + 36)) } }
    $off = { param($r) foreach ($s in $secs) { if ($r -ge $s.Va -and $r -lt $s.Va + [Math]::Max($s.Tam, $s.Bruto)) { return $r - $s.Va + $s.Pos } } ; throw 'endereço fora das seções' }
    $txt = { param($p) $f = $p; while ($d[$f]) { $f++ }; [Text.Encoding]::ASCII.GetString($d, $p, $f - $p) }
    $imp = @(); $r = & $u32 ($oh + 120)
    if ($r) { $q = & $off $r; while (& $u32 ($q + 12)) { $imp += & $txt (& $off (& $u32 ($q + 12))); $q += 20 } }
    $exp = @(); $r = & $u32 ($oh + 112)
    if ($r) { $q = & $off $r; $n = & $u32 ($q + 24); $t = & $off (& $u32 ($q + 32)); for ($i = 0; $i -lt $n; $i++) { $exp += & $txt (& $off (& $u32 ($t + 4 * $i))) } }
    $f = & $u16 ($oh + 70); $v = [Diagnostics.FileVersionInfo]::GetVersionInfo((Resolve-Path -LiteralPath $Arquivo).ProviderPath)
    [pscustomobject]@{
        X64 = ((& $u16 ($o + 4)) -eq 0x8664); ASLR = [bool]($f -band 0x40); DEP = [bool]($f -band 0x100); Data = (& $u32 ($o + 8))
        EscreveExecuta = [bool]($secs | Where-Object { ($_.Flags -band 0xA0000000L) -eq 0xA0000000L })
        Importa = $imp; Exporta = $exp; TemAssinatura = ((& $u32 ($oh + 148)) -gt 0)
        Versao = $v.FileVersion; Produto = $v.ProductName; Descricao = $v.FileDescription; Original = $v.OriginalFilename
    }
}

# Bloqueios do Controle Inteligente (eventos 3077) ligados à pasta dos mods.
function Get-BloqueiosWindows([datetime]$Desde) {
    $e = Get-WinEvent -FilterHashtable @{ LogName = 'Microsoft-Windows-CodeIntegrity/Operational'; Id = 3077; StartTime = $Desde } -ErrorAction SilentlyContinue
    foreach ($x in $e) {
        $c = @{}; foreach ($n in ([xml]$x.ToXml()).Event.EventData.Data) { $c[$n.Name] = $n.'#text' }
        $pasta = Split-Path -Leaf $script:Raiz
        if ("$($c['File Name'])" -notmatch [regex]::Escape("\$pasta\")) { continue }
        [pscustomobject]@{ Quando = $x.TimeCreated; Arquivo = ("$($c['File Name'])" -replace ".*\\$([regex]::Escape($pasta))\\", ''); Processo = Split-Path -Leaf "$($c['Process Name'])"; Hash = "$($c['SHA256 Flat Hash'])".ToLower() }
    }
}
# Assina com um certificado que JÁ está no repositório do Windows (token, nuvem ou importado pelo dono). Nenhum certificado,
# senha ou chave fica nestes arquivos: só a impressão digital, na variável de ambiente FH3_CERT_THUMBPRINT.
function Add-AssinaturaMod([string]$Arquivo) {
    $t = "$env:FH3_CERT_THUMBPRINT" -replace '\s', ''
    if (-not $t) { return [pscustomobject]@{ Ok = $false; Texto = 'BLOQUEADO POR REQUISITO EXTERNO: não há certificado (defina FH3_CERT_THUMBPRINT)' } }
    $c = Get-ChildItem Cert:\CurrentUser\My, Cert:\LocalMachine\My -CodeSigningCert | Where-Object { $_.Thumbprint -eq $t } | Select-Object -First 1
    if (-not $c) { return [pscustomobject]@{ Ok = $false; Texto = 'certificado não encontrado no Windows' } }
    if ($c.Subject -eq $c.Issuer) { return [pscustomobject]@{ Ok = $false; Texto = 'certificado autoassinado: o Controle Inteligente não o aceita' } }
    $url = if ($env:FH3_TIMESTAMP_URL) { $env:FH3_TIMESTAMP_URL } else { 'http://timestamp.digicert.com' }
    $r = Set-AuthenticodeSignature -LiteralPath $Arquivo -Certificate $c -HashAlgorithm SHA256 -IncludeChain NotRoot -TimestampServer $url
    [pscustomobject]@{ Ok = ($r.Status -eq 'Valid'); Texto = $(if ($r.Status -eq 'Valid') { "assinado: $($c.Subject)" } else { "assinatura falhou: $($r.StatusMessage)" }) }
}
Export-ModuleMember -Function *-*
