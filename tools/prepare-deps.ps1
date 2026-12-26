$ErrorActionPreference = 'Stop'
$deps = Join-Path (Split-Path -Parent $PSScriptRoot) '.deps'
New-Item -ItemType Directory -Path $deps -Force | Out-Null

function Get-ReleaseArchive($Name, $Url, $Sha256) {
    $archive = Join-Path $deps $Name
    if (!(Test-Path -LiteralPath $archive) -or (Get-FileHash -LiteralPath $archive).Hash -ne $Sha256) {
        curl.exe --fail --silent --show-error --location --retry 2 --output $archive $Url
        if ($LASTEXITCODE -ne 0 -or (Get-FileHash -LiteralPath $archive).Hash -ne $Sha256) {
            throw "$Name 다운로드 또는 SHA-256 검증에 실패했습니다."
        }
    }
    return $archive
}

$sdlMsvc = Get-ReleaseArchive 'SDL3-devel-3.4.22-VC.zip' `
    'https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-VC.zip' `
    '8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b'
$sdlMingw = Get-ReleaseArchive 'SDL3-devel-3.4.22-mingw.tar.gz' `
    'https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-mingw.tar.gz' `
    'ae41d22d9ce52214e9d691415caaa1205d9e3eedd0a903a87b0202dba73975c0'
foreach ($sdl in @($sdlMsvc, $sdlMingw)) {
    tar.exe -xf $sdl -C $deps
    if ($LASTEXITCODE -ne 0) { throw 'SDL3 압축 해제에 실패했습니다.' }
}

$electron = Get-ReleaseArchive 'electron-v37.10.3-win32-x64.zip' `
    'https://github.com/electron/electron/releases/download/v37.10.3/electron-v37.10.3-win32-x64.zip' `
    'af69b8a4326432a8bf655eb23f808dcff02bcb2555cac9667e72e943f53542e4'
$angle = Join-Path $deps 'angle'
New-Item -ItemType Directory -Path $angle -Force | Out-Null
tar.exe -xf $electron -C $angle libEGL.dll libGLESv2.dll d3dcompiler_47.dll
if ($LASTEXITCODE -ne 0) { throw 'ANGLE DLL 압축 해제에 실패했습니다.' }

$glRegistry = 'https://raw.githubusercontent.com/KhronosGroup/OpenGL-Registry/6af574a14089ccfee87efe230ebcdd8742859813/api'
$eglRegistry = 'https://raw.githubusercontent.com/KhronosGroup/EGL-Registry/aa39a34729e6d20b0b982e279c351976a5c91075/api'
$headers = @{
    'GLES3/gl3.h' = "$glRegistry/GLES3/gl3.h"
    'GLES3/gl3platform.h' = "$glRegistry/GLES3/gl3platform.h"
    'KHR/khrplatform.h' = "$eglRegistry/KHR/khrplatform.h"
}
foreach ($header in $headers.Keys) {
    $destination = Join-Path $deps "include/$header"
    New-Item -ItemType Directory -Path (Split-Path -Parent $destination) -Force | Out-Null
    curl.exe --fail --silent --show-error --location --retry 2 --output $destination $headers[$header]
    if ($LASTEXITCODE -ne 0) { throw "$header 다운로드에 실패했습니다." }
}
'Windows 빌드용 SDL3, ANGLE, GLES 헤더를 준비했습니다.'
