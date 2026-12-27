param(
    [string]$Avd,
    [ValidateSet("auto","host","swiftshader_indirect")][string]$Gpu = "auto",
    [string]$Apk
)
$ErrorActionPreference = 'Stop'
if (!$Apk) {
    $Apk = Join-Path $PSScriptRoot 'Rooftop-Parkour-R30-v1.3.0.apk'
    if (!(Test-Path -LiteralPath $Apk)) { $Apk = Join-Path $PSScriptRoot 'releases/Rooftop-Parkour-R30-v1.3.0.apk' }
}
$sdk = Join-Path $env:LOCALAPPDATA 'Android/Sdk'
$adb = Join-Path $sdk 'platform-tools/adb.exe'
$emulator = Join-Path $sdk 'emulator/emulator.exe'
if (!$Avd) { $Avd = & $emulator -list-avds | Select-Object -First 1 }
if (!$Avd -or !(Test-Path -LiteralPath $Apk)) { throw 'Android 에뮬레이터 또는 APK를 찾을 수 없습니다.' }

function Find-GameEmulator {
    foreach ($line in (& $adb devices)) {
        if ($line -notmatch '^(emulator-\d+)\s+device(?:\s|$)') { continue }
        $device = $Matches[1]
        $deviceAvd = & $adb -s $device emu avd name 2>$null | Select-Object -First 1
        if ($deviceAvd -eq $Avd) { return $device }
    }
}

$serial = Find-GameEmulator
if (!$serial) {
    Start-Process -FilePath $emulator -ArgumentList @('-avd', $Avd, '-gpu', $Gpu, '-feature', '-Vulkan')
}
$deadline = (Get-Date).AddMinutes(4)
do {
    if (!$serial) { $serial = Find-GameEmulator }
    if ($serial -and ((& $adb -s $serial shell getprop sys.boot_completed 2>$null) -eq '1')) { break }
    Start-Sleep -Seconds 2
} while ((Get-Date) -lt $deadline)
if (!$serial -or ((& $adb -s $serial shell getprop sys.boot_completed 2>$null) -ne '1')) {
    throw 'Android 에뮬레이터가 제한시간 안에 부팅되지 않았습니다.'
}
$package = 'com.desktopobby.rooftopparkour'
$installed = & $adb -s $serial shell pm path $package
if (!$installed) {
    & $adb -s $serial install -r $Apk
    if ($LASTEXITCODE -ne 0) { throw 'Rooftop Parkour APK 설치 실패' }
}
& $adb -s $serial shell am start -W -n "$package/.ParkourActivity"
if ($LASTEXITCODE -ne 0) { throw 'Rooftop Parkour 시작 실패' }
