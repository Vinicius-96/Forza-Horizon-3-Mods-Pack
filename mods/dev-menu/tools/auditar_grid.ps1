# Auditoria somente leitura dos grupos da praia em FH3 1.0.125.0.
# Executar na raiz do Azimuth. Os índices são entradas verificadas em GeoChunk1.
$ErrorActionPreference = 'Stop'
$media = (Resolve-Path 'Forza*/*/Mount/media').Path
$dir = "$media/tracks/australia"
[xml]$objects = Get-Content "$dir/ribbon_00/GameObjs.xml" -Raw
function Read-GridString([IO.BinaryReader]$reader) {
    $size = $reader.ReadInt32()
    if ($size -lt 0 -or $size -gt 256) { throw "Tamanho inesperado $size" }
    [Text.Encoding]::ASCII.GetString($reader.ReadBytes($size))
}
function Read-GridEntry($chunk,$index) {
    $file = [IO.File]::OpenRead("$dir/GeoChunk$chunk.minizip")
    try {
        $r = [IO.BinaryReader]::new($file)
        if ([Text.Encoding]::ASCII.GetString($r.ReadBytes(4)) -ne 'PGZP' -or $r.ReadInt32() -ne 100) { throw 'Formato diferente' }
        $file.Position = 12
        $count = $r.ReadInt32()
        $n = $r.ReadInt32()
        if ($index -ge $count -or $r.ReadInt32() -ne 512) { throw 'Índice inválido' }
        $file.Position = 32+4*$n
        if ($r.ReadInt32() -ne $count) { throw 'Contagem inválida' }
        if ($n%2 -eq 0) { $file.Position+=4 }
        $file.Position += 6152*[math]::Floor($index/512)
        $base = $r.ReadInt64()
        $file.Position += 12*($index%512)
        $offset = $base+$r.ReadUInt32()
        $length = $r.ReadUInt32()
        if ($length -gt 65536) { throw 'Entrada diferente' }
        $file.Position = $offset
        if ($r.ReadUInt16() -ne 51016) { throw 'Cabeçalho zlib diferente' }
        $z = [IO.Compression.DeflateStream]::new($file,[IO.Compression.CompressionMode]::Decompress,$true)
        try { $data = ([IO.BinaryReader]::new($z)).ReadBytes($length+1) } finally { $z.Dispose() }
        if ($data.Length -ne $length) { throw 'Tamanho diferente' }
        return ,$data
    } finally { $file.Dispose() }
}
$sha = [Security.Cryptography.SHA256]::Create()
foreach ($index in 8186,8187,8188,8189,8381,8419,12461,12462,12473,36817,63498) {
    $data = Read-GridEntry 1 $index
    $r = [IO.BinaryReader]::new([IO.MemoryStream]::new($data))
    $name = Read-GridString $r
    if ($name -notmatch '^australia_procedural_routeset_(\d+)_') { throw $name }
    $group = $Matches[1]
    $r.BaseStream.Position+=8
    $box = foreach ($j in 0..7) { $r.ReadSingle() }
    $lib = Read-GridString $r
    $r.BaseStream.Position+=4
    $routes = Read-GridString $r
    $key = Read-GridString $r
    if ($routes.Split(';') -notcontains '2500') { throw $routes }
    $names = [regex]::Matches([Text.Encoding]::ASCII.GetString($data),'(?i)(?:PROP_|BARR_|FEST_|RAC_|ANIMATED)[a-zA-Z0-9_]*').Value
    "$index grupo=$group $lib rotas=$routes $key $names"
    if ($key -like 'FINISH_LINE_*') {
        $xmlPos = $objects.SelectSingleNode("//Obj[@GameplayID='$key']").Pos.value.Split(',')
        $xyz = foreach ($axis in 0..2) {
            $u = [BitConverter]::ToUInt16($data,$data.Length-44+2*$axis)
            $box[$axis]+($box[$axis+4]-$box[$axis])*$u/65535
        }
        "  Estimativa pela caixa: $xyz / XML: $xmlPos"
        foreach ($axis in 0..2) {
            if ([math]::Abs($xyz[$axis]-[double]$xmlPos[$axis]) -gt 0.05) {throw 'Posição divergente'}
        }
    }
    if ($index -eq 12462) {
        foreach ($pair in @(@(11,6815),@(22,5340))) {
            $copy = Read-GridEntry $pair[0] $pair[1]
            "  GeoChunk$($pair[0]) id=$($pair[1]) SHA256 igual: "+([BitConverter]::ToString($sha.ComputeHash($copy)) -eq [BitConverter]::ToString($sha.ComputeHash($data)))
        }
    }
    $r.Dispose()
}
$sha.Dispose()
