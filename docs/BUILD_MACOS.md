# VOLT Guitar FX — macOS 빌드·설치

VOLT Guitar FX v0.2.0은 앱 자체에서 모노 기타 입력, 스테레오 이펙트 출력과 튜너를 처리하는 C++/JUCE 네이티브 macOS 앱입니다. 기본 빌드는 Apple Silicon과 Intel을 함께 포함하는 Universal이며, 독립 실행 앱과 VST3·AU 플러그인을 생성합니다. 저장소에는 소스를 보관하고 성공한 GitHub Actions 빌드는 앱 전용 ZIP과 전체 패키지 ZIP을 제공합니다. v0.2.0 [빌드 #4](https://github.com/reon-company/volt-guitar-fx/actions/runs/47339248863)는 Universal 빌드·설치·AU 검증을 통과했습니다. 버전별 실제 확인 범위는 [검증 기록](https://github.com/reon-company/volt-guitar-fx/blob/main/docs/VALIDATION.md)에 표시합니다.

## 완성된 앱 ZIP을 받은 경우 — 바로 실행

이미 빌드된 ZIP에는 **CMake, Xcode, Apple Command Line Tools가 필요하지 않습니다.** 아래 1절부터의 개발 도구 준비와 빌드 과정은 소스에서 직접 빌드할 때만 진행합니다.

1. [저장소 Actions](https://github.com/reon-company/volt-guitar-fx/actions/workflows/build-macos.yml)의 해당 버전 성공 실행에서 **VOLT-Guitar-FX-App-macOS-universal** 아티팩트를 받습니다.
2. 아티팩트 ZIP 안의 `VOLT-Guitar-FX-App-macOS-Universal.zip`을 풉니다. 이 앱 전용 ZIP을 이미 받았다면 바로 압축을 풀면 됩니다.
3. **VOLT Guitar FX.app**을 **응용 프로그램** 또는 `~/Applications` 폴더로 끌어 놓고 두 번 클릭합니다.
4. **Audio Settings**에서 입력 장치와 기타 입력 한 채널, 출력 장치와 출력 두 채널을 선택합니다. 오디오 입력 권한을 허용한 뒤 **Start Monitoring**을 누릅니다.

앱 전용 ZIP은 플러그인 설치 스크립트나 DAW가 필요하지 않습니다. 앱은 처음 열 때 모니터링이 꺼져 있고 **Stop Monitoring**으로 출력을 멈춥니다. 튜너는 이펙트 전 입력의 음 이름·주파수·센트 오차를 A4=440Hz 기준으로 표시하며, 모니터링이 꺼져 있어도 동작합니다. 자세한 사용법은 [독립 앱 안내](https://github.com/reon-company/volt-guitar-fx/blob/main/docs/STANDALONE_MACOS.md)에 있습니다.

VST3·AU를 설치하려면 **VOLT-Guitar-FX-macOS-universal** 아티팩트의 `VOLT-Guitar-FX-macOS.zip`을 사용하고 아래 3절의 `Install.command` 절차를 진행합니다. Universal 빌드는 macOS 11 이상을 대상으로 하며, ad-hoc 서명에 Apple Developer ID 서명과 공증은 포함하지 않습니다.

## 1. 준비

- macOS 11 이상을 대상으로 빌드합니다. 빌드에 사용하는 현재 Xcode 또는 Command Line Tools가 해당 deployment target을 지원해야 합니다.
- Apple Xcode Command Line Tools 또는 Xcode가 필요합니다. 명령줄 도구가 없으면 터미널에서 `xcode-select --install`을 실행합니다.
- CMake 3.22 이상이 필요합니다. Homebrew가 설치되어 있다면 `brew install cmake`로 준비할 수 있습니다.
- 최초 구성 시 JUCE 소스 다운로드에 인터넷이 필요합니다. 플러그인 실행에는 인터넷이나 로그인, API 키가 필요하지 않습니다.

JUCE는 **8.0.17-security**의 커밋 `dabd5ad13cd869cba41046947fffc8e5ce5cd662`와 아카이브 SHA-256으로 고정했습니다. 로컬 JUCE를 사용하려면 `VOLT_JUCE_PATH`를 지정할 수 있습니다.

## 2. 한 번에 빌드하기

소스 저장소를 내려받은 다음 `CMakeLists.txt`가 있는 프로젝트 최상위 폴더에서 터미널을 엽니다.

```bash
bash scripts/build-macos.command
```

빌드와 사용자 폴더 설치까지 한 번에 실행하려면 프로젝트 최상위의 **Build-and-Install.command**를 실행하거나 아래 명령을 사용합니다. CMake와 Apple 명령줄 개발 도구는 먼저 준비되어 있어야 합니다. 이 명령은 별도의 패키지 관리자를 자동 설치하지 않습니다.

```bash
bash Build-and-Install.command
```

스크립트는 Release 구성 → Universal 빌드 → DSP·튜너 테스트 → 번들별 로컬 ad-hoc 서명 및 서명 검증 → ZIP 패키징을 순서대로 수행합니다. 설치는 별도 단계이며, 빌드만으로 기존 DAW 플러그인을 바꾸지 않습니다.

생성 결과:

```text
dist/VOLT-Guitar-FX-macOS/
  VOLT Guitar FX.vst3
  VOLT Guitar FX.component
  VOLT Guitar FX.app
  Install.command
  Validate.command
dist/VOLT-Guitar-FX-macOS.zip
dist/VOLT-Guitar-FX-App-macOS-Universal.zip
```

첫 빌드는 JUCE 다운로드 및 컴파일 때문에 시간이 걸립니다. 메모리가 부족한 Mac에서는 `VOLT_JOBS=2 bash scripts/build-macos.command`로 동시 작업 수를 줄일 수 있습니다.

Apple Silicon 전용으로 빠르게 빌드하려면 아래 명령을 사용합니다. 이 결과는 Universal이 아니며 Intel Mac에서 실행되지 않습니다.

```bash
VOLT_ARCHS=arm64 bash scripts/build-macos.command
```

기존 JUCE 소스를 사용하려면:

```bash
VOLT_JUCE_PATH="/absolute/path/to/JUCE" bash scripts/build-macos.command
```

## 3. 설치와 실행

**독립 앱만 사용할 때:** 앱 전용 ZIP의 `VOLT Guitar FX.app`을 응용 프로그램 또는 `~/Applications` 폴더로 옮겨 실행합니다. 개발 도구와 DAW는 필요하지 않습니다.

**VST3·AU까지 설치할 때:** 실행 중인 VOLT 앱과 DAW를 종료한 뒤 전체 패키지의 설치 스크립트를 실행합니다.

```bash
bash dist/VOLT-Guitar-FX-macOS/Install.command
```

| 형식 | 설치 위치 | 사용 |
|---|---|---|
| VST3 | `~/Library/Audio/Plug-Ins/VST3/VOLT Guitar FX.vst3` | VST3 지원 DAW |
| AU | `~/Library/Audio/Plug-Ins/Components/VOLT Guitar FX.component` | Logic Pro, GarageBand 등 AU 지원 호스트 |
| 단독 앱 | `~/Applications/VOLT Guitar FX.app` | DAW 없이 인터페이스 입출력 선택 후 사용 |

관리자 권한은 필요하지 않습니다. 같은 이름의 기존 번들이 있으면 `~/Library/Application Support/VOLT Guitar FX/Install Backups/` 아래에 날짜별로 보존합니다. 설치 후 DAW를 다시 실행해 플러그인을 재검색합니다. 표기 제조사는 **VOLT Audio**, 플러그인 이름은 **VOLT Guitar FX**입니다.

독립 앱에서는 **Audio Settings**에서 기타를 꽂은 입력 한 채널(Input 1 또는 Input 2)과 좌우 출력 두 채널을 선택합니다. **Start Monitoring**으로 연주를 듣고 **Stop Monitoring**으로 앱 출력을 멈춥니다. 모노 입력은 양쪽 출력에 전달되며, 딜레이와 리버브에서 스테레오 공간감을 만듭니다. macOS 오디오 입력 권한을 요청하면 허용합니다.

**앱을 열면 모니터링은 꺼져 있습니다.** 튜너는 출력 모니터링과 별개로 원래 기타 입력을 분석해 음 이름·주파수·센트 오차를 표시합니다. 입력 장치가 연결되어 있다면 모니터링을 켜지 않고도 튜닝할 수 있습니다. 기준음은 A4=440Hz입니다.

DAW를 사용할 때는 기타 입력을 사용하는 오디오 트랙에 플러그인을 삽입하고 해당 트랙의 입력 모니터링을 켭니다. 인터페이스 자체의 직접 모니터링을 함께 켜면 원음과 처리음이 동시에 들릴 수 있습니다.

## 4. macOS 확인

전체 패키지를 설치한 후 아래 명령으로 코드 서명, 번들 아키텍처, AU 검증을 실행합니다. 앱 전용 ZIP을 실행하는 데 AU 설치·검증은 필요하지 않습니다.

```bash
bash scripts/validate-macos.command
```

AU만 따로 확인하려면:

```bash
/usr/bin/auval -v aufx Vgfx Volt
```

`AU VALIDATION SUCCEEDED` 출력은 해당 Mac의 AU 검사 통과를 뜻합니다. VST3 호스트 동작, 실제 오디오 인터페이스의 왕복 지연, 다양한 DAW의 세션 저장·불러오기까지 모두 검증했다는 의미는 아닙니다. VST3는 사용할 DAW에서 플러그인 검색, 재생, 모노·스테레오 입력, 자동화, 저장·재열기를 확인합니다.

빌드 스크립트의 ad-hoc 서명은 로컬 개발용입니다. Apple Developer ID 서명과 Apple 공증은 포함되지 않았습니다. 다른 Mac에 배포하는 상용 설치 프로그램은 별도 서명·공증 단계를 구성해야 합니다. 시스템 전체 Gatekeeper나 보안 설정을 끄는 작업은 이 스크립트에 포함하지 않습니다.

## 5. GitHub Actions 자동 빌드

저장소의 `.github/workflows/build-macos.yml`이 자동 빌드를 정의합니다. 워크플로는 macOS runner에서 두 CPU 아키텍처를 빌드하고 DSP·튜너·플러그인 통합 테스트, 설치, AU 검증을 수행한 뒤 ZIP을 Artifacts로 보관합니다. 각 실행의 성공 여부는 [Actions 실행 기록](https://github.com/reon-company/volt-guitar-fx/actions/workflows/build-macos.yml)에서 확인할 수 있습니다.

| 아티팩트 | 배포 ZIP | 용도 |
|---|---|---|
| `VOLT-Guitar-FX-App-macOS-universal` | `VOLT-Guitar-FX-App-macOS-Universal.zip` | 독립 앱을 응용 프로그램 폴더에 옮겨 실행 |
| `VOLT-Guitar-FX-macOS-universal` | `VOLT-Guitar-FX-macOS.zip` | VST3·AU·앱 전체 설치 |

수동 실행 경로는 저장소 **Actions → Build macOS VST3 AU and Standalone → Run workflow**입니다. 자동 빌드는 해당 저장소의 `main` 또는 `master` push와 pull request에도 연결되어 있습니다. 배포용 비밀키나 인증서는 필요하지 않습니다. 결과물은 ad-hoc 서명된 개발용 빌드입니다.

## 6. JUCE 없이 DSP만 검사

Linux나 macOS 등 C++17 컴파일러가 있는 환경에서:

```bash
cmake -S . -B build/dsp -DVOLT_BUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/dsp --parallel 2
ctest --test-dir build/dsp --output-on-failure
```

이 경로는 JUCE를 다운로드하지 않습니다. C++ 신호 처리 코어를 검사하며 AU/VST3 래퍼 검증을 대신하지 않습니다.

## 7. 직접 CMake 구성

```bash
cmake -S . -B build/macos \
  -DCMAKE_BUILD_TYPE=Release \
  '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build/macos --config Release --parallel 4
ctest --test-dir build/macos --build-config Release --output-on-failure
```

## 8. 선택적 플러그인 통합 테스트

DSP 외에 JUCE processor의 상태 저장·복원, 잘못된 preset 거부, 호스트 프로그램, 모노·스테레오 라우팅, 실제 UI 컨트롤과 파라미터 연결을 함께 검사할 수 있습니다.

```bash
VOLT_INTEGRATION_TESTS=ON bash scripts/build-macos.command
```

GitHub Actions에서는 이 옵션을 켭니다. 통합 테스트 실행 파일에 스크린샷 저장 디렉터리의 절대 경로를 전달하면 실제 JUCE 조작 화면의 기본 크기와 최소 크기 PNG도 생성합니다.

```bash
build/macos/volt_plugin_tests "$PWD/build/ui-captures"
```

## 기술 참조

- [JUCE 8.0.17-security 공식 릴리스](https://github.com/juce-framework/JUCE/releases/tag/8.0.17-security)
- [JUCE CMake API — Universal 아키텍처·플러그인 생성 옵션](https://github.com/juce-framework/JUCE/blob/8.0.17-security/docs/CMake%20API.md)
- [JUCE Audio Plugin CMake 예제](https://github.com/juce-framework/JUCE/tree/8.0.17-security/examples/CMake/AudioPlugin)
- [JUCE 최소 개발·실행 요구사항](https://github.com/juce-framework/JUCE/blob/8.0.17-security/README.md#minimum-system-requirements)

