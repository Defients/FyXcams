# Only on an isolated lab with an operator-verified device and module.
param(
    [Parameter(Mandatory)][string]$BuildDir,
    [Parameter(Mandatory)][ValidateSet("A","B","C")][string]$Fixture,
    [ValidateRange(320,7680)][int]$Width=1280,
    [ValidateRange(240,4320)][int]$Height=720,
    [ValidateRange(1,120)][int]$Fps=30
)
$ErrorActionPreference='Stop'
$exe=Join-Path $BuildDir 'FyXcams.ReceiverProbe.exe'
$probe=Start-Process -FilePath $exe -ArgumentList @($Fixture,$Width,$Height,$Fps) -NoNewWindow -PassThru
if(!$probe.WaitForExit(45000)) {
    $probe.Kill()
    [void]$probe.WaitForExit(3000)
    throw 'Receiver exceeded 45 seconds. Quarantine this run.'
}
if($probe.ExitCode) { throw "Receiver rejected the run with code $($probe.ExitCode)" }
