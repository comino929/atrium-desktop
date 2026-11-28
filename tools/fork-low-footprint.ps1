# Turns this fork's low-footprint / capture-compatible defaults on in an existing
# %LOCALAPPDATA%\Atrium\settings.json (a fresh install needs nothing: main.cpp
# applies them while the keys are absent). Quit Atrium first, or use the Settings
# app instead. -Off restores live refraction (remoteVisible=false).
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
