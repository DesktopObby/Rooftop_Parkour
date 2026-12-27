param(
    [string]$Sdk = (Join-Path $env:LOCALAPPDATA 'Android/Sdk'),
    [string]$Output = (Join-Path $PSScriptRoot 'build/Rooftop-Parkour-R30-v1.4.0.apk')
)
$ErrorActionPreference = 'Stop'
function Invoke-Checked([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program 실패 ($LASTEXITCODE)" }
}
$tools = Join-Path $Sdk 'build-tools/35.0.0'
$platform = Join-Path $Sdk 'platforms/android-35/android.jar'
$build = Join-Path $PSScriptRoot 'build'
$classes = Join-Path $build 'classes'
$dex = Join-Path $build 'dex'
New-Item -ItemType Directory -Force -Path $classes,$dex,(Split-Path -Parent $Output) | Out-Null
Invoke-Checked "$tools/aapt2.exe" @('compile','--dir',"$PSScriptRoot/res",'-o',"$build/resources.zip")
Invoke-Checked "$tools/aapt2.exe" @('link','-I',$platform,'--manifest',"$PSScriptRoot/AndroidManifest.xml",'-A',"$PSScriptRoot/assets",'-o',"$build/asset-base.apk","$build/resources.zip")
Invoke-Checked 'javac' @('-encoding','UTF-8','--release','8','-classpath',$platform,'-d',$classes,"$PSScriptRoot/src/com/desktopobby/rooftopparkour/ParkourActivity.java")
Invoke-Checked 'jar' @('cf',"$build/classes.jar",'-C',$classes,'.')
Invoke-Checked "$tools/d8.bat" @('--release','--min-api','26','--lib',$platform,'--output',$dex,"$build/classes.jar")
Copy-Item "$build/asset-base.apk" "$build/unaligned.apk" -Force
Invoke-Checked 'jar' @('uf',"$build/unaligned.apk",'-C',$dex,'classes.dex')
Invoke-Checked "$tools/zipalign.exe" @('-f','4',"$build/unaligned.apk","$build/aligned.apk")
$keyDir = Join-Path $env:LOCALAPPDATA 'RooftopParkour/signing'
$key = Join-Path $keyDir 'android-release.p12'
$passwordFile = Join-Path $keyDir 'android-release.password'
New-Item -ItemType Directory -Force -Path $keyDir | Out-Null
try {
    if (!(Test-Path -LiteralPath $key)) {
        $secret = [Convert]::ToBase64String([Security.Cryptography.RandomNumberGenerator]::GetBytes(32))
        ConvertFrom-SecureString -SecureString (ConvertTo-SecureString $secret -AsPlainText -Force) | Set-Content -LiteralPath $passwordFile
        $env:ROOFTOP_APK_SIGN_PASSWORD = $secret
        Invoke-Checked 'keytool' @('-genkeypair','-alias','rooftop-android','-keyalg','RSA','-keysize','3072','-validity','10000','-storetype','PKCS12','-dname','CN=Rooftop Parkour Android','-keystore',$key,'-storepass:env','ROOFTOP_APK_SIGN_PASSWORD')
    } else {
        $stored = Get-Content -LiteralPath $passwordFile | ConvertTo-SecureString
        $env:ROOFTOP_APK_SIGN_PASSWORD = [System.Net.NetworkCredential]::new('', $stored).Password
    }
    Invoke-Checked "$tools/apksigner.bat" @('sign','--ks',$key,'--ks-key-alias','rooftop-android','--ks-pass','env:ROOFTOP_APK_SIGN_PASSWORD','--out',$Output,"$build/aligned.apk")
} finally {
    Remove-Item Env:ROOFTOP_APK_SIGN_PASSWORD -ErrorAction SilentlyContinue
}
Invoke-Checked "$tools/apksigner.bat" @('verify','--verbose',$Output)
Invoke-Checked "$tools/zipalign.exe" @('-c','4',$Output)
