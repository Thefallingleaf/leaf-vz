param(
    [string]$Name = 'DwarvenTodcraft18',
    [string]$OutPrefix = 'font18',
    [string]$InputDir = '',
    [string]$OutDir = ''
)

Add-Type -AssemblyName System.Drawing
if (-not $InputDir) { $InputDir = Join-Path $env:TEMP 'pvz_sens_build\fonts' }
if (-not $OutDir) { $OutDir = Join-Path $PSScriptRoot '..\mod_source\embedded' }
$dir = $InputDir
$png = Join-Path $dir "$Name.png"
$txt = Join-Path $dir "$Name.txt"
$emb = [System.IO.Path]::GetFullPath($OutDir)
if (-not (Test-Path -LiteralPath $png) -or -not (Test-Path -LiteralPath $txt)) {
    Write-Host "Font source files not found: $png / $txt"
    Write-Host 'Pass -InputDir pointing to the directory containing <Name>.png and <Name>.txt.'
    exit 1
}
New-Item -ItemType Directory -Force -Path $emb | Out-Null

# --- atlas -> raw BGRA with a small header ---
$img = [Drawing.Bitmap]::FromFile($png)
$w = $img.Width; $h = $img.Height
$bytes = New-Object byte[] ($w * $h * 4)
for ($y = 0; $y -lt $h; $y++) {
  for ($x = 0; $x -lt $w; $x++) {
    $c = $img.GetPixel($x, $y)
    $i = ($y * $w + $x) * 4
    $bytes[$i] = $c.B
    $bytes[$i + 1] = $c.G
    $bytes[$i + 2] = $c.R
    $bytes[$i + 3] = $c.A
  }
}
$img.Dispose()
$hdr = [BitConverter]::GetBytes([int]$w) + [BitConverter]::GetBytes([int]$h)
$outBin = Join-Path $emb "$OutPrefix-atlas.bin"
[IO.File]::WriteAllBytes($outBin, [byte[]]($hdr + $bytes))
"atlas: $w x $h -> $outBin"

# --- metrics ---
$text = Get-Content -Raw $txt

function Get-Quoted([string]$body) {
  $res = @()
  $ms = [regex]::Matches($body, "'[^']*'|`"[^`"]*`"")
  foreach ($m in $ms) {
    $s = $m.Value
    $res += $s.Substring(1, $s.Length - 2)
  }
  return $res
}

$mChar = [regex]::Match($text, 'Define CharList\s*\((.*?)\);', 'Singleline')
$chars = Get-Quoted $mChar.Groups[1].Value

$mW = [regex]::Match($text, 'Define WidthList\s*\((.*?)\);', 'Singleline')
$widths = @()
foreach ($m in [regex]::Matches($mW.Groups[1].Value, '-?\d+')) { $widths += [int]$m.Value }

$mRect = [regex]::Match($text, 'Define RectList\s*\((.*?)\);', 'Singleline')
$rects = @()
foreach ($m in [regex]::Matches($mRect.Groups[1].Value, '\(\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*\)')) {
  $rects += ,@([int]$m.Groups[1].Value, [int]$m.Groups[2].Value, [int]$m.Groups[3].Value, [int]$m.Groups[4].Value)
}

$mOff = [regex]::Match($text, 'Define OffsetList\s*\((.*?)\);', 'Singleline')
$offs = @()
foreach ($m in [regex]::Matches($mOff.Groups[1].Value, '\(\s*(-?\d+)\s*,\s*(-?\d+)\s*\)')) {
  $offs += ,@([int]$m.Groups[1].Value, [int]$m.Groups[2].Value)
}

"chars=$($chars.Count) widths=$($widths.Count) rects=$($rects.Count) offsets=$($offs.Count)"

$n = [Math]::Min([Math]::Min($chars.Count, $widths.Count), [Math]::Min($rects.Count, $offs.Count))
$adv = New-Object int[] 256
$rx = New-Object int[] 256
$ry = New-Object int[] 256
$rw = New-Object int[] 256
$rh = New-Object int[] 256
$ox = New-Object int[] 256
$oy = New-Object int[] 256
for ($i = 0; $i -lt $n; $i++) {
  $c = $chars[$i]
  if ($c.Length -ne 1) { continue }
  $code = [int][char]$c
  if ($code -lt 0 -or $code -gt 255) { continue }
  $adv[$code] = $widths[$i]
  $rx[$code] = $rects[$i][0]; $ry[$code] = $rects[$i][1]
  $rw[$code] = $rects[$i][2]; $rh[$code] = $rects[$i][3]
  $ox[$code] = $offs[$i][0]; $oy[$code] = $offs[$i][1]
}

$sb = New-Object System.Text.StringBuilder
[void]$sb.AppendLine("// generated from $Name.txt - do not edit")
[void]$sb.AppendLine("static const int k${OutPrefix}AtlasW = $w;")
[void]$sb.AppendLine("static const int k${OutPrefix}AtlasH = $h;")
[void]$sb.AppendLine("static const unsigned char k${OutPrefix}Adv[256] = { " + ($adv -join ',') + " };")
[void]$sb.AppendLine("static const unsigned short k${OutPrefix}Rx[256] = { " + ($rx -join ',') + " };")
[void]$sb.AppendLine("static const unsigned short k${OutPrefix}Ry[256] = { " + ($ry -join ',') + " };")
[void]$sb.AppendLine("static const unsigned char k${OutPrefix}Rw[256] = { " + ($rw -join ',') + " };")
[void]$sb.AppendLine("static const unsigned char k${OutPrefix}Rh[256] = { " + ($rh -join ',') + " };")
[void]$sb.AppendLine("static const signed char k${OutPrefix}Ox[256] = { " + ($ox -join ',') + " };")
[void]$sb.AppendLine("static const signed char k${OutPrefix}Oy[256] = { " + ($oy -join ',') + " };")
$hdrFile = Join-Path $emb "$OutPrefix-data.h"
Set-Content -LiteralPath $hdrFile -Value $sb.ToString() -Encoding ASCII
"header -> $hdrFile"
