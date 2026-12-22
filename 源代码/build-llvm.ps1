[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$OutDir)
$ErrorActionPreference='Stop'
$dest=[IO.Path]::GetFullPath($OutDir)
$repo=[IO.Path]::GetFullPath($PSScriptRoot).TrimEnd('\')
if($dest.TrimEnd('\') -eq $repo){throw 'Choose a separate output directory.'}
if(Test-Path -LiteralPath $dest){throw 'Use a new output directory to avoid overwriting artifacts.'}
[IO.Directory]::CreateDirectory($dest)|Out-Null
$rc=Join-Path $dest 'resource.o'
$exe=Join-Path $dest '截图宝.exe'
Push-Location -LiteralPath $PSScriptRoot
try {
    & windres --codepage=65001 -i resource.rc -o $rc
    if($LASTEXITCODE){throw "windres exited $LASTEXITCODE"}
    & clang++ -std=c++17 -Os -s -mwindows -municode -static main.cpp $rc -o $exe -luser32 -lgdi32 -lshell32 -ladvapi32 -lole32 -lcomctl32 -lmsimg32 -lgdiplus
    if($LASTEXITCODE){throw "clang++ exited $LASTEXITCODE"}
    Get-FileHash -LiteralPath $exe -Algorithm SHA256
} finally {Pop-Location}
