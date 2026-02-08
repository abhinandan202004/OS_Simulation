<#
run_demo.ps1 - Build and run Mini OS Kernel Simulator (Windows - PowerShell)

Usage: .\run_demo.ps1

This script will:
- Try to compile minios.cpp with g++ (MinGW) if available on PATH.
- If g++ isn't found, try msbuild if a .sln or .vcxproj exists.
- Run the sample demo non-interactively by piping `sample` then `exit` to the executable.
#>

$ErrorActionPreference = 'Stop'

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Definition
Push-Location $scriptDir

Write-Host "[run_demo] Building minios.cpp..."

$gpp = Get-Command g++ -ErrorAction SilentlyContinue
if ($gpp) {
    Write-Host "Found g++ at: $($gpp.Path)"
    & g++ -std=c++17 -O2 "minios.cpp" -o "minios.exe"
    if ($LASTEXITCODE -ne 0) {
        Write-Error "g++ returned exit code $LASTEXITCODE"
        Pop-Location; exit $LASTEXITCODE
    }
    Write-Host "Build succeeded (g++). Running demo..."
    Write-Output "sample`nexit`n" | .\minios.exe
    $exit = $LASTEXITCODE
    Pop-Location
    exit $exit
} else {
    Write-Host "g++ not found. Looking for Visual Studio solution/project to build with msbuild..."
    $sln = Get-ChildItem -Filter *.sln -File -ErrorAction SilentlyContinue | Select-Object -First 1
    $vcx = Get-ChildItem -Filter *.vcxproj -File -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($sln -or $vcx) {
        $msbuild = Get-Command msbuild -ErrorAction SilentlyContinue
        if (-not $msbuild) {
            Write-Error "msbuild not found. Open 'Developer Command Prompt for VS' or ensure MSBuild is on PATH."
            Pop-Location; exit 1
        }
        if ($sln) { Write-Host "Building solution: $($sln.Name)"; & msbuild $sln.FullName /t:Build /p:Configuration=Release }
        else { Write-Host "Building project: $($vcx.Name)"; & msbuild $vcx.FullName /t:Build /p:Configuration=Release }
        if ($LASTEXITCODE -ne 0) { Write-Error "msbuild failed."; Pop-Location; exit $LASTEXITCODE }
        $exe = Get-ChildItem -Filter minios.exe -Recurse -File -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($exe) {
            Write-Host "Build succeeded (msbuild). Running demo..."
            Write-Output "sample`nexit`n" | & $exe.FullName
            $exit = $LASTEXITCODE
            Pop-Location
            exit $exit
        } else {
            Write-Error "Built but minios.exe not found. Check project output paths."
            Pop-Location; exit 1
        }
    } else {
        Write-Error "No build tool found and no Visual Studio solution/project in this folder. Install MinGW (g++) or open Developer Command Prompt for VS."
        Pop-Location; exit 1
    }
}
