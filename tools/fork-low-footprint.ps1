# Re-applies (or with -Off undoes) this fork's low-footprint defaults in an existing
# %LOCALAPPDATA%\Atrium\settings.json. A fresh install needs nothing: main.cpp applies
# them while the keys are absent, and the first start of an existing install migrates
# once on its own (marker: fork-low-footprint.applied). Use this script to re-apply after
# a manual change, or -Off to turn live refraction back on. Quit Atrium first.
param([switch]$Off)

$ErrorActionPreference = 'Stop'
$path = Join-Path $env:LOCALAPPDATA 'Atrium\settings.json'
if (-not (Test-Path -LiteralPath $path)) {
    Write-Host "No settings.json yet - a fresh Atrium start already uses the fork defaults."
    exit 0
}

try {
    $json = Get-Content -LiteralPath $path -Raw -Encoding UTF8 | ConvertFrom-Json
}
catch {
    Write-Error "settings.json is not valid JSON: $path"
    exit 1
}

if ($Off) {
    $json | Add-Member -NotePropertyName remoteVisible -NotePropertyValue $false -Force
} else {
    $json | Add-Member -NotePropertyName remoteVisible -NotePropertyValue $true -Force
    $json | Add-Member -NotePropertyName widgetBackdrop -NotePropertyValue 'wallpaper' -Force
}

$backup = "$path.bak"
Copy-Item -LiteralPath $path -Destination $backup -Force
$json | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $path -Encoding UTF8

Write-Host "Updated $path (backup: $backup)."
if ($Off) { Write-Host 'remoteVisible = false: live refraction, screen capture excluded again.' }
else { Write-Host 'remoteVisible = true, widgetBackdrop = wallpaper: restart Atrium if it was running.' }
