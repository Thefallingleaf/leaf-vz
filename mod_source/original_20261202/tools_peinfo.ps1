param([Parameter(Mandatory=$true)][string]$Path, [string]$Mode='imports')

$b = [IO.File]::ReadAllBytes($Path)
$pe = [BitConverter]::ToInt32($b, 0x3C)
$nsec = [BitConverter]::ToUInt16($b, $pe + 6)
$optSize = [BitConverter]::ToUInt16($b, $pe + 20)
$opt = $pe + 24
$magic = [BitConverter]::ToUInt16($b, $opt)
$is64 = ($magic -eq 0x20B)
$secStart = $opt + $optSize

# Section table
$sections = @()
for ($i = 0; $i -lt $nsec; $i++) {
    $o = $secStart + $i * 40
    $name = [Text.Encoding]::ASCII.GetString($b, $o, 8).TrimEnd([char]0)
    $vsize = [BitConverter]::ToUInt32($b, $o + 8)
    $vaddr = [BitConverter]::ToUInt32($b, $o + 12)
    $rawsize = [BitConverter]::ToUInt32($b, $o + 16)
    $rawptr = [BitConverter]::ToUInt32($b, $o + 20)
    $chars = [BitConverter]::ToUInt32($b, $o + 36)
    $sections += [pscustomobject]@{ Name=$name; VSize=$vsize; VAddr=$vaddr; RawSize=$rawsize; RawPtr=$rawptr; Chars=$chars }
}

function RvaToOff([uint32]$rva) {
    foreach ($s in $script:sections) {
        if ($rva -ge $s.VAddr -and $rva -lt ($s.VAddr + [math]::Max($s.VSize, $s.RawSize))) {
            return [int]($rva - $s.VAddr + $s.RawPtr)
        }
    }
    return $null
}

if ($Mode -eq 'sections') {
    $sections | Format-Table -AutoSize
    "image base 0x{0:X}" -f ([BitConverter]::ToUInt32($b, $opt + 28))
    exit
}

# Data directories
$ddBase = $opt + $(if ($is64) { 112 } else { 96 })
$impRva = [BitConverter]::ToUInt32($b, $ddBase + 8)
$delayRva = [BitConverter]::ToUInt32($b, $ddBase + 13 * 8)

"=== IMPORT TABLE ==="
$off = RvaToOff $impRva
while ($true) {
    $ilt = [BitConverter]::ToUInt32($b, $off)
    $nameRva = [BitConverter]::ToUInt32($b, $off + 12)
    $iat = [BitConverter]::ToUInt32($b, $off + 16)
    if ($nameRva -eq 0) { break }
    $no = RvaToOff $nameRva
    $dll = [Text.Encoding]::ASCII.GetString($b, $no, 64).Split([char]0)[0]
    $funcs = @()
    $fo = RvaToOff $ilt
    $k = 0
    while ($true) {
        if ($is64) { $ent = [BitConverter]::ToUInt64($b, $fo + $k * 8); $step = 8 }
        else { $ent = [BitConverter]::ToUInt32($b, $fo + $k * 4); $step = 4 }
        if ($ent -eq 0) { break }
        $ordFlag = if ($is64) { 0x8000000000000000 } else { 0x80000000 }
        if ($ent -band $ordFlag) {
            $funcs += "#ord$($ent -band 0xFFFF)"
        } else {
            $hn = RvaToOff ([uint32]($ent -band 0x7FFFFFFF))
            $funcs += [Text.Encoding]::ASCII.GetString($b, $hn + 2, 120).Split([char]0)[0]
        }
        $k++
        if ($k -gt 500) { break }
    }
    "{0}  ({1} funcs)  IAT@0x{2:X}" -f $dll, $k, $iat
    foreach ($f in $funcs) { "    $f" }
    $off += 20
}

if ($delayRva -ne 0) {
    "`n=== DELAY IMPORT TABLE ==="
    $d = RvaToOff $delayRva
    while ($true) {
        $nameRva = [BitConverter]::ToUInt32($b, $d + 4)
        if ($nameRva -eq 0) { break }
        $no = RvaToOff $nameRva
        $dll = [Text.Encoding]::ASCII.GetString($b, $no, 64).Split([char]0)[0]
        "  delay: $dll"
        $d += 32
    }
}
