# Builds Ashgate.exe. Run from the repository root:  .\build.ps1
param([switch]$NoAot)

$ErrorActionPreference = "Stop"

if ($NoAot) {
    dotnet publish -c Release -r win-x64 --self-contained true `
        -p:PublishAot=false -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true
} else {
    dotnet publish -c Release -r win-x64
}

$exe = Get-ChildItem -Recurse -Filter Ashgate.exe bin\Release | Select-Object -Last 1
if ($exe) { Write-Host "`nBuilt: $($exe.FullName)" -ForegroundColor Green }
