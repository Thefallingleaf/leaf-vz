# LeafVZ source build helper (i686 MinGW-w64 required)
# Usage (run from the repository root or the scripts directory):
#   .\scripts\build.ps1
#   .\scripts\build.ps1 -ToolchainBin "C:\path\to\mingw32\bin" -OutDir "C:\path\to\out"
#   .\scripts\build.ps1 -SourceDir "C:\path\to\mod_source"
# The toolchain must provide 32-bit g++, gcc and the Windows import libraries used here.
param(
    [string]$ToolchainBin = "",
    [string]$OutDir = "",
    [string]$SourceDir = "",
    [switch]$AchievementQA,
    [switch]$AchievementSuite
)

$ErrorActionPreference = 'Stop'
if ($ToolchainBin) {
    if (-not (Test-Path -LiteralPath (Join-Path $ToolchainBin 'g++.exe'))) {
        Write-Host "ToolchainBin does not contain g++.exe: $ToolchainBin"
        exit 1
    }
    $env:PATH = "$ToolchainBin;$env:PATH"
}

if (-not (Get-Command g++.exe -ErrorAction SilentlyContinue)) {
    # Convenience fallback for the environment used while freezing this build.
    $fallback = "$env:TEMP\pvz_sens_build\msys\mingw32\bin"
    if (Test-Path -LiteralPath (Join-Path $fallback 'g++.exe')) {
        $env:PATH = "$fallback;$env:PATH"
    } else {
        Write-Host "g++.exe was not found. Install a 32-bit MinGW-w64 toolchain and pass -ToolchainBin."
        exit 1
    }
}
if (-not (Get-Command gcc.exe -ErrorAction SilentlyContinue)) {
    Write-Host "gcc.exe was not found in PATH. Pass -ToolchainBin pointing to the i686 MinGW-w64 bin directory."
    exit 1
}

$repoRoot = Split-Path -Parent $PSScriptRoot
$src = if ($SourceDir) { $SourceDir } else { Join-Path $repoRoot 'mod_source' }
if (-not [System.IO.Path]::IsPathRooted($src)) {
    $src = [System.IO.Path]::GetFullPath((Join-Path (Get-Location).Path $src))
}
foreach ($required in @('pvzopt.cpp', 'hookstub.S', 'bass.def', 'embedded\showtext.bin', 'embedded\sbstrings.h', 'embedded\yankai.ttf', 'embedded\yankai-license.txt')) {
    if (-not (Test-Path -LiteralPath (Join-Path $src $required))) {
        Write-Host "SourceDir is missing $required : $src"
        exit 1
    }
}
# stb_truetype only receives this verified, embedded build input.
if ((Get-FileHash -LiteralPath (Join-Path $src 'embedded\yankai.ttf')).Hash -ne
        '43CF72CC77355FC17F8D148DE871435F0BEAE1AACF3127076C498D3374C46598' -or
    (Get-FileHash -LiteralPath (Join-Path $src 'embedded\yankai-license.txt')).Hash -ne
        'D5C5A2E3DEB6E800BDD902441904D6E3F7CF247E0F755A92124B7517AA38831A') {
    throw 'Run scripts/prepare_yankai.py with the official DongFangDaKai ZIP.'
}
if (-not $OutDir) {
    $OutDir = Join-Path $src 'build'
} elseif (-not [System.IO.Path]::IsPathRooted($OutDir)) {
    $OutDir = [System.IO.Path]::GetFullPath((Join-Path (Get-Location).Path $OutDir))
}
New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

$pvzoptObj = Join-Path $OutDir 'pvzopt.o'
$hookObj = Join-Path $OutDir 'hookstub.o'
$outDll = Join-Path $OutDir 'bass.dll'

Push-Location -LiteralPath $src
try {
    Write-Host '[1/3] compiling pvzopt.cpp ...'
    $defines = @()
    if ($AchievementQA -or $AchievementSuite) {
        if ((Split-Path -Leaf $OutDir) -notlike 'LeafVZ-live2-ach*') { throw 'Use a disposable build/LeafVZ-live2-ach* directory' }
        $defines = @('-DLEAFVZ_QA', '-DLEAFVZ_QA_ACH')
        if ($AchievementSuite) {
            if ((Split-Path -Leaf $OutDir) -notmatch '^LeafVZ-live2-ach-suite(-[0-9]+)?$') { throw 'Use the dedicated achievement suite directory' }
            $defines += '-DLEAFVZ_QA_SUITE'
        }
    }
    & g++.exe '-c' '-O2' '-std=c++17' '-m32' @defines 'pvzopt.cpp' '-o' $pvzoptObj
    if ($LASTEXITCODE -ne 0) { throw "g++ pvzopt.cpp failed: $LASTEXITCODE" }

    Write-Host '[2/3] compiling hookstub.S (from mod_source so embedded/* resolves) ...'
    if (Test-Path -LiteralPath 'embedded\menu43.mp3' -PathType Leaf) {
        Write-Host '  Embedding local 4:3 STRETCH menu music (embedded/menu43.mp3).'
    } else {
        Write-Host '  Optional embedded/menu43.mp3 absent. Keeping stock menu music.'
    }
    if (Test-Path -LiteralPath 'embedded\d6e.mp3' -PathType Leaf) {
        Write-Host '  Embedding D6E battle music (embedded/d6e.mp3).'
    } else {
        Write-Host '  Optional embedded/d6e.mp3 absent. Keeping stock D6E music.'
    }
    if (Test-Path -LiteralPath 'embedded\n6e.mp3' -PathType Leaf) {
        Write-Host '  Embedding N6E battle music (embedded/n6e.mp3).'
    } else {
        Write-Host '  Optional embedded/n6e.mp3 absent. Keeping stock N6E music.'
    }
    if (Test-Path -LiteralPath 'embedded\mg6e.mp3' -PathType Leaf) {
        Write-Host '  Embedding MG6E battle music (embedded/mg6e.mp3).'
    } else {
        Write-Host '  Optional embedded/mg6e.mp3 absent. Keeping stock MG6E music.'
    }
    if (Test-Path -LiteralPath 'embedded\m6e.mp3' -PathType Leaf) {
        Write-Host '  Embedding M6E battle music (embedded/m6e.mp3).'
    } else {
        Write-Host '  Optional embedded/m6e.mp3 absent. Keeping stock M6E music.'
    }
    if (Test-Path -LiteralPath 'embedded\r6e.mp3' -PathType Leaf) {
        Write-Host '  Embedding R6E battle music (embedded/r6e.mp3).'
    } else {
        Write-Host '  Optional embedded/r6e.mp3 absent. Keeping stock R6E music.'
    }
    if (Test-Path -LiteralPath 'embedded\fle.mp3' -PathType Leaf) {
        Write-Host '  Embedding Flood battle music (embedded/fle.mp3).'
    } else {
        Write-Host '  Optional embedded/fle.mp3 absent. Keeping stock Flood music.'
    }
    if (Test-Path -LiteralPath 'embedded\pre.mp3' -PathType Leaf) {
        Write-Host '  Embedding Pool-Reversed battle music (embedded/pre.mp3).'
    } else {
        Write-Host '  Optional embedded/pre.mp3 absent. Keeping stock Pool-Reversed music.'
    }
    & gcc.exe '-c' '-m32' 'hookstub.S' '-o' $hookObj
    if ($LASTEXITCODE -ne 0) { throw "gcc hookstub.S failed: $LASTEXITCODE" }

    Write-Host '[3/3] linking bass.dll ...'
    & g++.exe '-m32' '-shared' '-Wl,--image-base,0x63340000' '-o' $outDll $pvzoptObj $hookObj 'bass.def' `
        '-lgdiplus' '-luser32' '-lgdi32' '-lshell32' '-lshlwapi' '-ldxguid' '-lddraw' `
        '-static' '-static-libgcc' '-static-libstdc++'
    if ($LASTEXITCODE -ne 0) { throw "link failed: $LASTEXITCODE" }
}
catch {
    Write-Host "BUILD FAILED: $_"
    exit 1
}
finally {
    Pop-Location
}

if (-not (Test-Path -LiteralPath $outDll)) {
    Write-Host "BUILD FAILED: $outDll was not created"
    exit 1
}
$f = Get-Item -LiteralPath $outDll
$h = (Get-FileHash -LiteralPath $outDll -Algorithm SHA256).Hash
Write-Host "BUILD OK"
Write-Host "  $outDll"
Write-Host "  size=$($f.Length) sha256=$h"
Write-Host 'Note: rebuild output may differ from the canonical release DLL hash because the PE timestamp changes.'
exit 0
