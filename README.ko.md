<!-- Korean guide to downloading and setting up WSM. Source: README.md at 28a7ef3 (WSM 0.2.9). -->
<p align="center"><img src="assets/branding/wsm-icon.png" width="128" alt="WSM 아이콘"></p>
<h1 align="center">WSM</h1>
<p align="center"><strong>Windows Subsystem for macOS</strong><br>WSL의 macOS 앱 버전</p>
<p align="center"><img src="assets/branding/release-badge.svg" alt="WSM 릴리스 버전"> <img src="assets/branding/platform-badge.svg" alt="Windows x64, Windows on ARM64"> <img src="assets/branding/runtime-badge.svg" alt="macOS Tahoe"></p>
<p align="center"><a href="README.md">English</a> · 한국어 (설치 안내)</p>

> [영어 README](README.md)에서 다운로드와 설치에 필요한 부분만 옮긴 안내서입니다. WSM 0.2.9를 기준으로 썼으며, 내용이 서로 다르면 영어 README를 따르세요.

WSM은 Windows 바탕 화면에서 Mac 앱을 바로 쓰게 해 주는 프로그램입니다. WSL처럼 앱에만 신경 쓰면 되고, macOS를 설치하고 시작하고 백그라운드 서비스를 관리하는 일은 WSM이 맡습니다. 지원되는 Mac 앱을 WSM이나 시작 메뉴, 바로 가기에서 열면 Windows 앱과 나란히 각자의 창으로 뜹니다.

초기 설정을 마치면 WSM 앱 라이브러리에서 앱을 추가하거나, 지원되는 Mac 설치 파일을 파일 탐색기에서 바로 열면 됩니다. 앱 창은 Windows 작업 표시줄에 나타나고, 시작 메뉴와 바탕 화면에 바로 가기를 둘 수 있습니다. Windows와 macOS는 클립보드를 공유하며, Mac 앱에서 Windows 드라이브도 열 수 있습니다.

이 문서에서 **런타임**은 WSM이 뒤에서 실행하는 macOS를 말합니다. 런타임은 쓰지 않을 때 절전했다가 필요하면 다시 깨어날 수 있습니다.

> **일상용으로 쓸 수 있습니다.** macOS Tahoe(26)를 쓰는 WSM은 대체로 안정적이어서, 지원되는 Mac 앱은 물론 Xcode와 iOS Simulator도 매일 쓸 만합니다. 다만 앱과 하드웨어에 따라 호환성은 다를 수 있습니다. **macOS 27은 아직 실험 단계**로, 계속 다듬고 있습니다. 일부 작업과 메뉴, 스크롤은 Tahoe보다 느릴 수 있습니다.

[최신 버전 다운로드](https://github.com/mxhm11cr/WSM/releases/latest) · [시작하기](#시작하기) · [자주 막히는 문제](#자주-막히는-문제) · [문제 신고](#문제-신고) · [Discord](https://discord.gg/xYSAg4SfAJ)

> **공식 배포처는 [이 저장소의 릴리스 페이지](https://github.com/mxhm11cr/WSM/releases)뿐입니다.** 다른 웹사이트나 미러에 올라온 WSM 설치 파일과 재포장된 빌드는 받지 마세요.

## 시작하기

### 요구 사양

- Windows 10(21H2 이상) 또는 Windows 11이 설치된 Intel/AMD x64 PC. x64 에뮬레이션을 지원하는 ARM64용 Windows 11에서도 같은 설치 파일을 씁니다.
- x64 PC에서 하드웨어 가속을 쓰려면 BIOS/UEFI에서 가상화를 켜고, Windows 하이퍼바이저 플랫폼(WHPX)도 실행 중이어야 합니다.
- RAM 6GB 이상. 여러 작업을 함께 하려면 더 넉넉한 편이 좋습니다.
- Vulkan을 지원하는 GPU. 저장 장치는 SSD를 권장하며, macOS를 설치할 공간도 넉넉히 비워 두는 편이 좋습니다.
- 초기 설정 때 쓸 인터넷 연결.

### Xcode와 iOS Simulator에 필요한 사양

| 작업 | Windows PC의 최소 RAM | macOS에 할당할 RAM | CPU 할당 |
| --- | --- | --- | --- |
| iOS Simulator 없이 Xcode만 사용 | 8GB | 약 4GB | 작업량과 남는 코어 수에 맞게 할당 |
| iOS Simulator | 16GB | 8GB 이상 | 쾌적하게 쓰려면 가상 CPU(vCPU) 6개 이상 권장 |

할당량은 WSM의 **설정**에서 바꿉니다. Windows와 다른 앱이 쓸 메모리와 CPU는 충분히 남겨 두세요. 프로젝트가 크거나 시뮬레이터 기기를 여러 대 띄우면 리소스가 더 필요할 수 있습니다.

### ARM64 Windows

`WSM-Setup-<버전>.exe`는 Snapdragon PC를 비롯한 ARM64 Windows에도 설치됩니다. WSM은 Windows의 x64 에뮬레이션으로 돌아가고, 그 안의 x86-64용 macOS는 QEMU의 TCG가 CPU를 소프트웨어로 에뮬레이션해 실행합니다. 그래서 초기 설정과 첫 부팅, CPU를 많이 쓰는 앱의 작업은 WHPX를 쓰는 x64 PC보다 몇 배 오래 걸릴 수 있습니다. 그래픽 드라이버 지원 여부에 영향을 받는 점은 x64 PC와 같습니다. 실행되는 macOS도 x86-64용이라 앱 아키텍처에 따른 제한이 똑같이 적용됩니다.

AMD와 ARM 지원을 위한 변경 사항은 개발자가 Intel PC에서 테스트했습니다. 실제 AMD·ARM64 기기에서는 아직 테스트를 늘려 가는 중입니다. 특정 플랫폼에서만 생기는 문제를 신고할 때는 WSM 진단 보고서를 첨부해 주세요.

### 설치

1. [최신 릴리스 페이지](https://github.com/mxhm11cr/WSM/releases/latest)에서 `WSM-Setup-<버전>.exe`를 받습니다. 같은 페이지의 다른 파일은 받지 않아도 됩니다.
2. 설치 파일을 실행하고 WSM을 설치할 위치를 고릅니다.
3. WSM을 열고 초기 설정 마법사를 따라 macOS 런타임을 준비합니다.
4. 지원되는 앱을 추가하거나 라이브러리에서 기본 제공 앱을 고른 뒤, WSM이나 바로 가기에서 실행합니다.

WSM 설치 파일에는 macOS 디스크 이미지가 들어 있지 않습니다. macOS는 초기 설정 중에 Apple에서 다운로드합니다. 런타임을 완전히 종료한 뒤 처음 앱을 열 때는 런타임이 이미 실행 중일 때보다 오래 걸립니다.

macOS Tahoe(26) 초기 설정은 **SSD와 하드웨어 가속을 쓰는 x64 PC에서 전부 합쳐 40~60분쯤** 걸립니다. macOS를 다운로드하고 설치하는 시간을 포함한 예상치입니다. 인터넷 속도, 저장 장치, PC 사양, 함께 돌아가는 작업에 따라 달라지며, 느린 드라이브나 ARM64 소프트웨어 에뮬레이션에서는 훨씬 오래 걸릴 수 있습니다. 초기 설정 마법사는 드라이브 종류를 확인하고, 느린 드라이브를 쓰려고 하면 미리 경고합니다.

개발 중 테스트에서 갓 설치한 런타임은 약 20GB를 차지했습니다. 다운로드하고 설치하는 동안에는 임시 공간이 더 필요하고, 앱을 설치하면 사용량도 늘어납니다.

업데이트할 때는 Mac 앱에서 작업하던 문서를 저장하고 시스템 트레이에서 WSM을 종료한 뒤, 새 설치 파일로 기존 WSM 폴더에 덮어 설치하세요. 기존 런타임 디스크는 지우지 마세요. 일반적인 WSM 업데이트라면 macOS를 다시 다운로드하거나 설치하지 않아도 됩니다.

### 제거

Mac 앱에서 작업하던 문서를 저장한 뒤, Windows의 **설정 > 앱 > 설치된 앱**에서 WSM을 제거합니다. 제거 프로그램이 하는 일은 다음과 같습니다.

- macOS 런타임과 WSM을 종료합니다.
- WSM 프로그램 파일, 시작 메뉴와 바탕 화면의 WSM 바로 가기, 모든 Mac 앱의 바로 가기를 삭제합니다. 작업 표시줄에서 WSM과 Mac 앱의 고정을 해제하고, `.dmg`·`.pkg`·`.app` 파일 연결과 시작 프로그램 등록도 해제합니다.
- WSM이 자기 폴더 밖에 보관하는 파일을 삭제합니다. `%LOCALAPPDATA%\WSM`의 런타임 SSH 키 사본과 `%TEMP%`의 화면 스트리밍 프레임, 업데이트 다운로드 파일, 진단 보고서입니다. 로그와 WSM 창의 브라우저 캐시도 삭제합니다.
- macOS 런타임까지 삭제할지 묻습니다. 런타임에는 macOS와 설치한 Mac 앱, 그 앱의 문서, 다운로드한 설치 프로그램이 들어 있습니다. 나중에 같은 폴더에 WSM을 다시 설치해 이어서 쓰려면 **아니요**(No)를 선택하세요. 확인 창 없이 진행하는 무인(silent) 제거에서는 항상 런타임을 남깁니다.

WSM은 Windows 서비스나 예약된 작업, 드라이버를 설치하지 않습니다. 레지스트리도 현재 사용자 영역(`HKCU`)에만 기록합니다. Windows 하이퍼바이저 플랫폼은 켜진 채로 남습니다. 이 기능을 쓰는 다른 프로그램이 없다면 **Windows 기능 켜기/끄기**에서 끄세요.

런타임을 남겼다면 WSM 폴더(기본값 `%LOCALAPPDATA%\Programs\WSM`)에 그대로 있습니다. `runtime` 폴더에는 macOS와 그 설정이, `cache` 폴더에는 다운로드한 파일과 도구가 들어 있습니다. **Choose storage location…**(저장 위치 선택)으로 런타임을 옮겼다면, 디스크와 설치 프로그램은 `runtime\config\storage-path.txt`에 적힌 폴더에 있습니다. 런타임까지 완전히 없애려면 이 폴더들을 삭제하세요.

## 자주 막히는 문제

### macOS 암호

WSM은 macOS 사용자 `wsm`을 만들어 임의의 암호를 지정하고 자동으로 로그인합니다. Mac 앱이 관리자 암호를 물으면 WSM의 **설정 > 런타임 암호**에서 **보기**를 선택해 확인하세요. 암호도 여기서 바꿀 수 있습니다.

### Windows Defender 경고

WSM 설치 파일과 프로그램에는 아직 코드 서명이 없습니다. 그래서 SmartScreen과 일부 백신이 알 수 없는 프로그램으로 표시합니다. WSM은 이 저장소의 릴리스 페이지에서만 받으세요.

### Apple이나 GitHub에 연결할 수 없을 때

초기 설정에서는 macOS를 Apple(`swscan.apple.com`)에서, 부트로더인 OpenCore를 GitHub에서 다운로드합니다. 네트워크가 이 두 곳을 막고 있다면 VPN으로 연결하세요. 또는 초기 설정 마법사에서 **Use an installer I already have…**(이미 있는 설치 프로그램 사용)를 선택하고, 전에 WSM이 다운로드한 `macOS-…-offline-installer.img`를 고르세요. 다른 PC에서 다운로드한 파일도 됩니다.

### 초기 설정이 42% 또는 58~63%에서 멈출 때

릴리스마다 바뀔 수 있는 내용이라 요약만 싣습니다. 자세한 설명과 신고할 때 첨부할 파일은 영어 문서에 있습니다.

- **42%:** macOS 복구 화면에 언어 선택이 나오면 WSM이 자동으로 영어로 응답합니다. 영어가 선택된 그대로 두세요. ([영어 설명](README.md#my-gpu-is-refused-or-setup-stops-at-42-))
- **58~63%:** 설치 도중 macOS가 복구 화면으로 다시 시작될 때가 있습니다. 2분쯤 지나면 WSM이 이 상태를 감지하고 같은 디스크에서 설치를 다시 시작합니다. macOS를 다시 다운로드하지는 않습니다. ([영어 설명](README.md#setup-stays-at-5863-))

## 문제 신고

새 이슈를 만들기 전에 [기존 이슈](https://github.com/mxhm11cr/WSM/issues)를 검색해 보고, 같은 문제가 있으면 거기에 내용을 덧붙이세요. WSM 진단 보고서를 첨부하고, 초기 설정 문제라면 해당 로그와 화면 캡처도 함께 올려 주세요. 자세한 방법은 [SUPPORT.md](SUPPORT.md)(영어)에 있습니다.

올리기 전에 파일 내용을 확인하세요. 암호, 토큰, SSH 개인 키, Apple 계정 정보, 런타임 디스크 전체, 관련 없는 개인 파일은 올리면 안 됩니다. 보안 취약점은 공개 이슈에 쓰지 말고 [SECURITY.md](SECURITY.md)(영어)에 나온 방법으로 비공개 신고하세요.

## 영어 문서

[기능](README.md#features) · [스크린샷](README.md#screenshots) · [성능](README.md#performance) · [작동 원리](README.md#how-it-works) · [전체 FAQ](README.md#faq) · [릴리스 노트](https://github.com/mxhm11cr/WSM/releases) · [기여 안내](CONTRIBUTING.md) · [라이선스](README.md#license-and-attribution)
