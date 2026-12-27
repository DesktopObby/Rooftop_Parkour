# Rooftop Parkour R30 Android

최신 R30 웹 게임을 Android WebView에 포함한 오프라인 미리보기입니다. Android 8.0 이상에서 설치할 수 있으며, 가로 화면과 터치 조작을 사용합니다.

- Android SDK 35, Build Tools 35.0.0, JDK 17 이상이 설치된 Windows에서 `pwsh -File android/Build-Apk.ps1`로 APK를 빌드합니다.
- 앱 서명 키는 Windows 사용자 로컬에 저장됩니다. 배포된 APK와 같은 설치 항목을 업데이트하려면 배포 때 사용한 서명 키가 필요합니다.
- Windows에서는 Android Emulator와 가상 기기가 필요합니다. APK와 `Play-On-Windows.ps1`을 같은 디렉터리에 두고 실행하면 가상 기기에서 앱을 엽니다.
- `assets/index.html`에는 Three.js r128(MIT)과 게임이 포함되어 있습니다. 네트워크 또는 브라우저 확장 설치가 필요하지 않습니다.
