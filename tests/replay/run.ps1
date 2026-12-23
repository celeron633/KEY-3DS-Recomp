param([Parameter(Mandatory=$true)][ValidateSet('stage','check')][string]$Mode)
$ErrorActionPreference='Stop'
$root = (Resolve-Path "$PSScriptRoot\..\..").Path
$work = Join-Path $root 'local\run'
$rom = Join-Path $root "local\dumped\Kirby's Extra Epic Yarn.cci"
if (!(Test-Path -LiteralPath $rom -PathType Leaf)) { $rom = [IO.Path]::ChangeExtension($rom, '.3ds') }
$out = Join-Path $work ('replay-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Path "$out\frames" | Out-Null
$env:KEY3DS_HOME="$out\data"
$env:KEY3DS_STATE_DIR="$out\state"
$env:KEY3DS_FPS='1'
$env:KEY3DS_HIDDEN='1'
$env:KEY3DS_DIAG='1'
$env:SDL_AUDIO_DRIVER='dummy'
$env:KEY3DS_SCALE='2'
$env:KEY3DS_ASYNC_GPU=$env:KEY3DS_HEADLESS=$env:KEY3DS_DUMP_FRAMES=$env:KEY3DS_PRESS=$null
$env:KEY3DS_WINDOW_SCREENSHOT='frames/scene_:600:1:1'
$last=0
$timeout=60
if ($Mode -eq 'stage') {
    # Baseline inputs through Patch Castle, then hold right to test movement.
    $env:KEY3DS_PRESS='a@800,start@960,a@1100,a@1400,a@1650,a@1860,start@2050,a@2250,a@2450,a@2650,start@2830,a@3050,x@3350,a@3500,a@3750,a@4050,x@4300,a@4600,a@4900,a@5200,a@5550,up@5850,a@6150,a@6400,up@6650,a@6950,a@7200,a@7500,right@7800,a@7800,right@7810,right@7820,right@7830,right@7840,right@7850,right@7860,right@7870,right@7880,right@7890,right@7900,right@7910,right@7920,right@7930,right@7940,right@7950,right@7960,right@7970,right@7980,right@7990,right@8000'
    $env:KEY3DS_WINDOW_SCREENSHOT='frames/scene_:100:100:83'
    $last=82
    $timeout=300
}
Write-Host "KEY-3DS $Mode -> $out"
$p=Start-Process -FilePath "$root\build\bin\KEY-3DS.exe" -ArgumentList @('--play',('"' + $rom + '"')) -WorkingDirectory $out -WindowStyle Hidden -PassThru -RedirectStandardOutput "$out\out.log" -RedirectStandardError "$out\boot.log"
$null = $p.Handle
if (!$p.WaitForExit($timeout*1000)) {
    $p.Kill()
    throw "Replay timed out. See $out\boot.log"
}
$p.Refresh()
Write-Host "KEY-3DS process exit code $($p.ExitCode)"
$log = Get-Content "$out\boot.log" -Raw
if ($p.ExitCode -ne 0 -or $log -match 'fatal:' -or $log -notmatch 'renderer active \(vulkan\)' -or
    $log -notmatch '39940 functions' -or $log -notmatch 'APT GetSharedFont: CFNU' -or
    !(Test-Path "$out\frames\scene_$last.png")) {
    Get-Content "$out\boot.log" -Tail 15
    throw "KEY-3DS replay failed. See $out\boot.log"
}
# BE4E updates both screens at 30 Hz from a shared 240x400 target. Counting
# input heights doubles the reported FPS and leaves the bottom pass empty.
$samples = [regex]::Matches($log, '(?m)^fps: ([0-9.]+)')
if (!$samples.Count -or $log -notmatch 'scene: top [1-9]\d* draws .*bottom [1-9]\d* draws') {
    throw "Missing dual-screen statistics. See $out\boot.log"
}
$fps = [double]::Parse($samples[$samples.Count - 1].Groups[1].Value, [cultureinfo]::InvariantCulture)
if ($fps -le 0 -or $fps -gt 35) { throw "Unexpected top-screen FPS $fps. See $out\boot.log" }
Write-Host "Replay finished. Inspect $out\frames\scene_$last.png to confirm the scene."



