Add-Type -AssemblyName System.Drawing
$dir='D:\Program Files (x86)\Plants_Vs_Zombies_V1.0.0.1051_EN\Plants_Vs_Zombies_V1.0.0.1051_EN\PvZ_Tools_v2.6.0\63063904\data'
$out="$env:TEMP\pvz_sens_build\restored\orig_full\src\embedded"
New-Item -ItemType Directory -Force -Path $out | Out-Null

$raw=[IO.File]::ReadAllBytes("$dir\DwarvenTodcraft18.txt")
$txt=[Text.Encoding]::GetEncoding(1252).GetString($raw)

function Section([string]$name) {
  $i = $txt.IndexOf("Define $name")
  if ($i -lt 0) { return $null }
  $s = $txt.IndexOf('(', $i)
  $depth=0; $j=$s
  while ($j -lt $txt.Length) {
    if ($txt[$j] -eq '(') { $depth++ }
    elseif ($txt[$j] -eq ')') { $depth--; if ($depth -eq 0) { break } }
    $j++
  }
  return $txt.Substring($s, $j-$s+1)
}
function SplitTop([string]$inner) {
  $res=@(); $cur=''; $q=$false; $quote=[char]0
  foreach($c in $inner.ToCharArray()){
    if($q){ if($c -eq $quote){ $q=$false } else { $cur += $c }; continue }
    if($c -eq "'" -or $c -eq '"'){ $q=$true; $quote=$c; continue }
    if($c -eq ','){ if($cur.Trim().Length -gt 0){ $res += $cur.Trim() }; $cur=''; continue }
    $cur += $c
  }
  if($cur.Trim().Length -gt 0){ $res += $cur.Trim() }
  return $res
}

$charSec = Section 'CharList'
$inner = $charSec.Substring(1, $charSec.Length-2)
$tokens = SplitTop $inner
"char tokens = $($tokens.Count)"
$chars = $tokens | ForEach-Object { if($_.Length -gt 0){ [int][char]$_[0] } else { 32 } }

$widthSec = Section 'WidthList'
$widths = [regex]::Matches($widthSec, '\d+') | ForEach-Object { [int]$_.Value }
$rectSec = Section 'RectList'
$rects = [regex]::Matches($rectSec, '\(\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*\)') |
         ForEach-Object { ,@([int]$_.Groups[1].Value, [int]$_.Groups[2].Value, [int]$_.Groups[3].Value, [int]$_.Groups[4].Value) }
$offSec = Section 'OffsetList'
$offs = [regex]::Matches($offSec, '\(\s*(-?\d+)\s*,\s*(-?\d+)\s*\)') |
        ForEach-Object { ,@([int]$_.Groups[1].Value, [int]$_.Groups[2].Value) }
"widths=$($widths.Count) rects=$($rects.Count) offs=$($offs.Count)"

$kpSec = Section 'KerningPairs'
$pairs = [regex]::Matches($kpSec, '"(..)"') | ForEach-Object { $_.Groups[1].Value }
$kvSec = Section 'KerningValues'
$kvals = [regex]::Matches($kvSec, '-?\d+') | ForEach-Object { [int]$_.Value }

$n = [Math]::Min([Math]::Min($chars.Count,$widths.Count), [Math]::Min($rects.Count,$offs.Count))
"using $n glyphs"

$charArr = (($chars | Select-Object -First $n) -join ',')
$widthArr = (($widths | Select-Object -First $n) -join ',')
$rectArr = ((($rects | Select-Object -First $n) | ForEach-Object { "  { $($_[0]),$($_[1]),$($_[2]),$($_[3]) }" }) -join ",`n")
$offArr  = ((($offs  | Select-Object -First $n) | ForEach-Object { "  { $($_[0]),$($_[1]) }" }) -join ",`n")
$pairArr = ((($pairs | ForEach-Object { "  { '$($_[0])','$($_[1])' }" }) -join ",`n"))
$kvArr   = ($kvals -join ',')

$hdr = @"
// Generated from DwarvenTodcraft18 (PvZ 1.0.0.1051)
#define FONT_CHAR_COUNT $n
#define FONT_ASCENT 21
#define FONT_HEIGHT 28
#define FONT_STRIP_W 2943
#define FONT_STRIP_H 28
#define FONT_SPACE_WIDTH 11
#define FONT_KERN_COUNT $($pairs.Count)

static const unsigned char g_fontChars[FONT_CHAR_COUNT] = { $charArr };
static const short g_fontWidths[FONT_CHAR_COUNT] = { $widthArr };
static const short g_fontRects[FONT_CHAR_COUNT][4] = {
$rectArr
};
static const signed char g_fontOffs[FONT_CHAR_COUNT][2] = {
$offArr
};
static const char g_kernPairs[FONT_KERN_COUNT][2] = {
$pairArr
};
static const signed char g_kernValues[FONT_KERN_COUNT] = { $kvArr };
"@
[IO.File]::WriteAllText("$out\fontdata.h", $hdr, (New-Object Text.UTF8Encoding $false))

$bmp=[Drawing.Bitmap]::new("$dir\DwarvenTodcraft18.png")
$w=$bmp.Width; $h=$bmp.Height
$rect=[Drawing.Rectangle]::new(0,0,$w,$h)
$data=$bmp.LockBits($rect,[Drawing.Imaging.ImageLockMode]::ReadOnly,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
$bytes=[byte[]]::new($data.Stride*$h)
[Runtime.InteropServices.Marshal]::Copy($data.Scan0,$bytes,0,$bytes.Length)
$stride=$data.Stride
$bmp.UnlockBits($data)
$bmp.Dispose()
$packed=[byte[]]::new($w*4*$h)
for($y=0;$y -lt $h;$y++){ [Array]::Copy($bytes, $y*$stride, $packed, $y*$w*4, $w*4) }
[IO.File]::WriteAllBytes("$out\font_strip.bin", $packed)
"strip $($w)x$($h) bytes=$($packed.Length)"
Get-ChildItem $out | Select-Object Name,Length | Format-Table -AutoSize
"--- first lines of header ---"
Get-Content "$out\fontdata.h" -TotalCount 8
