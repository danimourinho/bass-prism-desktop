# Plays a player who copied the plugin by hand (no installer) and presses Continue:
# the pedal must set up Bass Prism Link alone, and Windows must then bring bassprism:// addresses to the inbox.
$ErrorActionPreference = 'Stop'
$dir = "$env:APPDATA\HLG Audio Labs\Bass Prism\TONE3000"
function Clear-Link { Remove-Item "HKCU:\Software\Classes\bassprism" -Recurse -Force -ErrorAction SilentlyContinue }
function Test-Link($name) {
    & build\link-setup-win.exe
    if ($LASTEXITCODE -ne 0) { Write-Error "$name`: the link was not set up" }
    $drop = "$dir\inbox\$name.url"
    Start-Process "bassprism://callback?code=ci&state=$name&tone_id=1"
    for ($i = 0; $i -lt 40 -and -not (Test-Path $drop); $i++) { Start-Sleep -Milliseconds 250 }
    if (-not (Test-Path $drop)) { Write-Error "$name`: the address did not arrive" }
    if ((Get-Content $drop -Raw) -notlike "bassprism://callback*state=$name*") { Write-Error "$name`: wrong address" }
    Remove-Item $drop
    Write-Host "self set-up OK: $name"
}
Clear-Link
Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
Test-Link "nothing_there"
Test-Link "already_done"
Remove-Item "$dir\bass-prism-link.exe"
Test-Link "helper_deleted"
Set-ItemProperty "HKCU:\Software\Classes\bassprism\shell\open\command" "(default)" '"C:\gone\bass-prism-link.exe" "%1"'
Test-Link "old_place_gone"
Clear-Link
Remove-Item $dir -Recurse -Force
