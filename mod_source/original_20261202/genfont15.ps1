param(
  [string]$FontName = 'DwarvenTodcraft15',
  [string]$Prefix   = 'F15',
  [string]$OutDir   = "$env:TEMP\pvz_sens_build\restored\orig_full\src\embedded"
)
Add-Type -AssemblyName System.Drawing
$dir='D:\Program Files (x86)\Plants_Vs_Zombies_V1.0.0.1051_EN\Plants_Vs_Zombies_V1.0.0.1051_EN\PvZ_Tools_v2.6.0\63063904\data'
$txt=[Text.Encoding]::GetEncoding(1252).GetString([IO.File]::ReadAllBytes("$dir\$FontName.txt"))

function Section([string]$name,$text) {
  $i = $text.IndexOf("Define $name"); if ($i -lt 0) { return $null }
  $s = $text.IndexOf('(', $i); $depth=0; $j=$s
  while ($j -lt $text.Length) {
    if ($text[$j] -eq '(') { $depth++ } elseif ($text[$j] -eq ')') { $depth--; if ($depth -eq 0) { break } }
    $j++
  }
  return $text.Substring($s, $j-$s+1)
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

$charSec = Section 'CharList' $txt
$inner = $charSec.Substring(1,$charSec.Length-2)
$tokens = SplitTop $inner
$chars = $tokens | ForEach-Object { if($_.Length -gt 0){ [int][char]$_[0] } else { 32 } }
$widthSec = Section 'WidthList' $txt
$widths = [regex]::Matches($widthSec,'\d+') | ForEach-Object { [int]$_.Value }
$rectSec = Section 'RectList' $txt
$rects = [regex]::Matches($rectSec,'\(\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*\)') |
         ForEach-Object { ,@([int]$_.Groups[1].Value,[int]$_.Groups[2].Value,[int]$_.Groups[3].Value,[int]$_.Groups[4].Value) }
$offSec = Section 'OffsetList' $txt
$offs = [regex]::Matches($offSec,'\(\s*(-?\d+)\s*,\s*(-?\d+)\s*\)') |
        ForEach-Object { ,@([int]$_.Groups[1].Value,[int]$_.Groups[2].Value) }
$ascent = if($txt -match 'LayerSetAscent\s+Main\s+(\d+)'){ [int]$Matches[1] } else { 18 }
$n = [Math]::Min([Math]::Min($chars.Count,$widths.Count), [Math]::Min($rects.Count,$offs.Count))
"$FontName : chars=$($chars.Count) widths=$($widths.Count) rects=$($rects.Count) offs=$($offs.Count) ascent=$ascent -> use $n"

$bmp=[Drawing.Bitmap]::new("$dir\$FontName.png")
$w=$bmp.Width; $h=$bmp.Height
$rect=[Drawing.Rectangle]::new(0,0,$w,$h)
$data=$bmp.LockBits($rect,[Drawing.Imaging.ImageLockMode]::ReadOnly,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
$bytes=[byte[]]::new($data.Stride*$h)
[Runtime.InteropServices.Marshal]::Copy($data.Scan0,$bytes,0,$bytes.Length)
$stride=$data.Stride; $bmp.UnlockBits($data); $bmp.Dispose()
$packed=[byte[]]::new($w*4*$h)
for($y=0;$y -lt $h;$y++){ [Array]::Copy($bytes,$y*$stride,$packed,$y*$w*4,$w*4) }
[IO.File]::WriteAllBytes("$OutDir\font15_strip.bin",$packed)
"strip ${w}x${h}"

$charArr = (($chars | Select-Object -First $n) -join ',')
$widthArr = (($widths | Select-Object -First $n) -join ',')
$rectArr = ((($rects | Select-Object -First $n) | ForEach-Object { "  { $($_[0]),$($_[1]),$($_[2]),$($_[3]) }" }) -join ",`n")
$offArr  = ((($offs  | Select-Object -First $n) | ForEach-Object { "  { $($_[0]),$($_[1]) }" }) -join ",`n")
$hdr = @"
// Generated from $FontName (PvZ 1.0.0.1051)
#define ${Prefix}_CHAR_COUNT $n
#define ${Prefix}_ASCENT $ascent
#define ${Prefix}_HEIGHT $h
#define ${Prefix}_STRIP_W $w
#define ${Prefix}_STRIP_H $h

static const unsigned char g_${Prefix}Chars[${Prefix}_CHAR_COUNT] = { $charArr };
static const short g_${Prefix}Widths[${Prefix}_CHAR_COUNT] = { $widthArr };
static const short g_${Prefix}Rects[${Prefix}_CHAR_COUNT][4] = {
$rectArr
};
static const signed char g_${Prefix}Offs[${Prefix}_CHAR_COUNT][2] = {
$offArr
};
"@
[IO.File]::WriteAllText("$OutDir\fontdata15.h",$hdr,(New-Object Text.UTF8Encoding $false))
"wrote fontdata15.h"
# report the width of the strings we care about
$idx=@{}
for($i=0;$i -lt $n;$i++){ $idx[[int]$chars[$i]] = $i }
foreach($s in '1.00x','4.00x','0.20x','2.50x'){
  $tot=0
  foreach($ch in $s.ToCharArray()){ $i=$idx[[int]$ch]; if($null -ne $i){ $tot += $widths[$i] } }
  "  width('$s') = $tot"
}
