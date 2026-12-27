param(
    [string]$Inno = (Join-Path $env:LOCALAPPDATA 'Programs/Inno Setup 6/ISCC.exe')
)
$ErrorActionPreference = 'Stop'
function Invoke-Checked([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program 실패 ($LASTEXITCODE)" }
}
function Replace-GameText([string]$Text, [string]$Before, [string]$After) {
    if ([regex]::Matches($Text, [regex]::Escape($Before)).Count -ne 1) { throw "게임 입력 통합 위치 확인: $Before" }
    return $Text.Replace($Before, $After)
}

$build = Join-Path $PSScriptRoot 'build'
$app = Join-Path $build 'app'
$sdk = Join-Path $build 'webview2'
$game = Join-Path $app 'game'
$licenses = Join-Path $app 'licenses'
New-Item -ItemType Directory -Force -Path $app,$game,$licenses | Out-Null

if (!(Test-Path "$sdk/lib/net462/Microsoft.Web.WebView2.WinForms.dll")) {
    Invoke-WebRequest -Uri 'https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.3595.46/microsoft.web.webview2.1.0.3595.46.nupkg' -OutFile "$build/webview2.zip"
    Expand-Archive -LiteralPath "$build/webview2.zip" -DestinationPath $sdk -Force
}
$bootstrapper = Join-Path $build 'MicrosoftEdgeWebview2Setup.exe'
if (!(Test-Path -LiteralPath $bootstrapper)) {
    Invoke-WebRequest -Uri 'https://go.microsoft.com/fwlink/p/?LinkId=2124703' -OutFile $bootstrapper
}
$signature = Get-AuthenticodeSignature -LiteralPath $bootstrapper
if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'CN=Microsoft Corporation(?:,|$)') {
    throw 'Microsoft WebView2 설치 프로그램 서명을 확인할 수 없습니다.'
}

$page = Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $PSScriptRoot '../android/assets/index.html')
$bridge = Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $PSScriptRoot 'desktop-pointer.js')
$captureAnchor = 'const capture=$(''capture''),gameCursor='
$page = Replace-GameText $page $captureAnchor ($bridge + $captureAnchor)
$page = Replace-GameText $page "if(document.pointerLockElement===R.domElement)document.exitPointerLock?.();" "if(desktopPointer)desktopPointer.postMessage('release');else if(document.pointerLockElement===R.domElement)document.exitPointerLock?.();"
$page = Replace-GameText $page "if(native||pendingLock||!R.domElement.requestPointerLock)return;" "if(desktopPointer){if(!native)desktopPointer.postMessage('capture');return;}if(native||pendingLock||!R.domElement.requestPointerLock)return;"
$page = Replace-GameText $page "aiming=true;setPointer(native?'locked':'aim');" "aiming=true;if(!desktopPointer||native)setPointer(native?'locked':'aim');"
$page = Replace-GameText $page "if(native&&aiming&&!rag)cameraDelta(e.movementX,e.movementY);" "if(!desktopPointer&&native&&aiming&&!rag)cameraDelta(e.movementX,e.movementY);"
$page = Replace-GameText $page '</head><body>' '<style>#rp-artifact-clone[data-pointer="locked"] #game-cursor{display:none;}</style></head><body>'
[IO.File]::WriteAllText((Join-Path $game 'index.html'), $page, [Text.UTF8Encoding]::new($false))
if (!(Test-Path "$licenses/Three.js.txt")) {
    Invoke-WebRequest -Uri 'https://raw.githubusercontent.com/mrdoob/three.js/r128/LICENSE' -OutFile "$licenses/Three.js.txt"
}
Copy-Item -LiteralPath "$sdk/LICENSE.txt" -Destination "$licenses/WebView2.txt" -Force
Copy-Item -LiteralPath "$sdk/NOTICE.txt" -Destination "$licenses/WebView2-NOTICE.txt" -Force
Copy-Item -LiteralPath (Join-Path $PSScriptRoot '../android/assets/Rooftop-Bailed-OFL.txt') -Destination $licenses -Force
Copy-Item -LiteralPath "$sdk/build/native/x64/WebView2Loader.dll","$sdk/lib/net462/Microsoft.Web.WebView2.WinForms.dll","$sdk/lib/net462/Microsoft.Web.WebView2.Core.dll" -Destination $app -Force

$csc = Join-Path $env:WINDIR 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
Push-Location $PSScriptRoot
try {
    Invoke-Checked $csc @('/nologo','/target:winexe','/platform:x64','/optimize+','/codepage:65001',
        '/out:build\app\RooftopParkour.exe','/win32icon:RooftopParkour.ico',
        '/reference:System.Windows.Forms.dll','/reference:System.Drawing.dll',
        '/reference:build\app\Microsoft.Web.WebView2.WinForms.dll','/reference:build\app\Microsoft.Web.WebView2.Core.dll',
        'ParkourWindow.cs')
} finally {
    Pop-Location
}
if (!(Test-Path -LiteralPath $Inno)) {
    $Inno = Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6/ISCC.exe'
}
Invoke-Checked $Inno @("$PSScriptRoot/Setup.iss")
