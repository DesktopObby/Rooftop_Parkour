# Rooftop Parkour

Windows에서 먼저 검증하는 3D 파쿠르 게임입니다. 이번 버전에서는 옥상 한 구역에서 이동, 점프, 착지, 3인칭 카메라를 플레이할 수 있습니다. 옥상 밖으로 떨어지면 시작점으로 돌아갑니다.

| 조작 | 입력 |
| --- | --- |
| 카메라 방향 기준 이동 | WASD |
| 점프 | 스페이스 |
| 카메라 회전 | 마우스 우클릭을 누른 채 드래그 |
| 카메라 거리 | 마우스 휠 |
| 시작점으로 복귀 | R |
| 마우스 캡처 해제 또는 종료 | Esc |

## Windows 빌드

Windows x64용 C++20 컴파일러와 CMake 3.25 이상이 필요합니다. LLVM-MinGW를 사용하는 경우 Ninja도 필요합니다. 저장소 루트에서 SDL3 개발 패키지, ANGLE DLL, Khronos GLES 헤더를 준비합니다.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\prepare-deps.ps1
```

SDL3와 ANGLE DLL은 빌드할 때 실행 파일 옆에 복사합니다. 의존성 스크립트는 고정된 SDL3와 Electron 릴리스의 SHA-256을 확인하고, Electron 압축 파일에서 ANGLE 실행에 필요한 DLL을 꺼냅니다.

### LLVM-MinGW와 Ninja

CMake, Ninja, LLVM-MinGW의 `bin`이 `PATH`에 있는 PowerShell에서 실행합니다.

```powershell
cmake -S . -B build/llvm -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++
cmake --build build/llvm
.\build\windows\rooftop_parkour.exe
```

### MSVC

Visual Studio 2022 Build Tools에 C++ 데스크톱 개발 워크로드가 설치되어 있고 CMake를 실행할 수 있는 경우 다음 명령을 사용할 수 있습니다.

```powershell
cmake -S . -B build/msvc -G "Visual Studio 17 2022" -A x64
cmake --build build/msvc --config Release
.\build\msvc\Release\rooftop_parkour.exe
```

## 실행 검증

Windows 데스크톱에서 실행하면 SDL 창을 열고 실제 ANGLE GLES 프레임을 그립니다. 아래 명령은 SDL 입력 이벤트를 통해 WASD, 점프와 착지, 우클릭 카메라, 추락 후 재시작을 검증하고 화면을 BMP로 저장합니다. 성공 시 로그에 GLES 버전, 렌더러 이름, 검증 결과가 표시됩니다.

```powershell
.\build\windows\rooftop_parkour.exe --smoke-test .\build\windows\verification.bmp
```
