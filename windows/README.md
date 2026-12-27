# Rooftop Parkour R30 Windows

설치 파일은 `releases/Rooftop-Parkour-R30-Windows-x64-v1.2.0-Setup.exe`에 있습니다. Windows 10 버전 1809 이상 또는 Windows 11 x64가 필요합니다. 관리 권한 없이 현재 Windows 사용자 계정에 설치하고, 바탕화면과 시작 메뉴에 **Rooftop Parkour R30** 바로가기를 추가합니다.

앱은 WebView2 Runtime에서 로컬 게임을 실행합니다. Runtime이 없으면 설치 중 Microsoft 설치 프로그램을 실행하므로 그때는 인터넷 연결이 필요합니다. 게임 자체는 오프라인으로 실행됩니다. 설치 파일에는 Windows 코드 서명이 없습니다.

게임 화면을 클릭하면 Windows 커서가 화면 가운데에 작은 점으로 보이는 상태로 고정됩니다. 마우스 이동은 카메라를 돌립니다. **Alt**로 커서를 풀고, 게임 화면을 클릭해 다시 고정합니다. 다른 앱으로 전환하거나 창을 이동·리사이즈하면 자동으로 풀립니다.

설정에서 감도, 그래픽 품질, 모션 블러 강도를 조절할 수 있습니다. 베일드와 게임 UI에는 OFL로 배포되는 나눔명조 ExtraBold의 서브셋인 Rooftop Bailed를 사용합니다.

## 빌드

PowerShell 7과 Inno Setup 6에서 `pwsh -File windows/Build-Setup.ps1`을 실행합니다. Windows .NET Framework 컴파일러와 WebView2 SDK를 사용합니다. 별도 경로에 Inno Setup을 설치했다면 `-Inno`로 `ISCC.exe` 경로를 지정할 수 있습니다.

게임 본문은 `android/assets/index.html`을 공유하고, Windows 빌드에서 마우스 입력 연결만 추가합니다. 빌드 결과는 `windows/build`에 저장됩니다.
