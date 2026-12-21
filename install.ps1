# Copies the two plugins into the standard VST3 folder, where FL Studio looks for them.
# Needs admin rights for that folder, so it asks for them.

$admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $admin) {
    Start-Process powershell -Verb RunAs -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
    exit
}

$dest = Join-Path $env:CommonProgramFiles "VST3"
New-Item -ItemType Directory -Force $dest | Out-Null

if (-not (Test-Path (Join-Path $PSScriptRoot "SampleFocus for FL.vst3"))) {
    Write-Host "There are no built plugins in this folder."
    Write-Host ""
    Write-Host "This looks like the source code. The plugins (.vst3) are made by GitHub Actions:"
    Write-Host "open your repo on github.com > Actions > the latest Build run > Artifacts,"
    Write-Host "download SampleFocus-for-FL-Setup and run the installer inside it."
    Write-Host ""
    Read-Host "Press Enter to close"
    exit 1
}

# files downloaded from GitHub are marked as "from the internet"
Get-ChildItem -Recurse $PSScriptRoot | Unblock-File

foreach ($name in "SampleFocus for FL.vst3", "SampleFocus for FL FX.vst3") {
    $src = Join-Path $PSScriptRoot $name
    if (-not (Test-Path $src)) { Write-Host "Not found next to this script: $name"; continue }
    $target = Join-Path $dest $name
    if (Test-Path $target) { Remove-Item -Recurse -Force $target }
    Copy-Item -Recurse $src $dest
    Write-Host "Installed $name"
}

Write-Host ""
Write-Host "Done. In FL Studio: Options > Manage plugins > Find plugins."
Read-Host "Press Enter to close"
