# VOLT Guitar FX — macOS 빌드·설치

이 프로젝트는 실제 오디오를 처리하는 C++ 플러그인입니다. 기본 macOS 빌드는 Apple Silicon과 Intel을 함께 포함한 Universal 바이너리이며 VST3, AU, 단독 앱을 생성합니다. 저장소에는 소스를 보관하고, 성공한 GitHub Actions 빌드는 설치할 수 있는 ZIP을 제공합니다. 실제 확인 결과는 [프로젝트 검증 기록](https://github.com/reon-company/volt-guitar-fx/blob/main/docs/VALIDATION.md)에 표시합니다.

## 완성된 ZIP을 받은 경우 — 빌드 없이 설치

이미 빌드된 ZIP에는 **CMake, Xcode, Apple Command Line Tools가 필요하지 않습니다.** 아래 1절부터의 개발 도구 준비와 빌드 과정은 소스에서 직접 빌드할 때만 진행합니다.

1. [저장소 Actions](https://github.com/reon-company/volt-guitar-fx/actions/workflows/build-macos.yml)에서 성공한 **Build macOS VST3 AU and Standalone** 실행의 **VOLT-Guitar-FX-macOS-universal** 아티팩트를 내려받습니다.
2. 다운로드한 아티팩트 ZIP을 풀고, 안에 있는 `VOLT-Guitar-FX-macOS.zip`도 풉니다. 최종 폴더 안에 세 가지 번들과 `Install.command`, `Validate.command`가 있습니다.
3. DAW를 종료한 후 `Install.command`를 실행합니다. 터미널에 `bash`와 공백을 입력하고 해당 파일을 끌어 놓은 다음 Return을 눌러도 됩니다.
4. 설치 후 `Validate.command`를 같은 방식으로 실행하면 설치된 번들의 서명·아키텍처와 AU를 검사합니다. DAW를 다시 열고 플러그인을 검색합니다.

설치 위치와 오디오 연결은 아래 3절 또는 [완성 ZIP 설치·사용 안내](https://github.com/reon-company/volt-guitar-fx/blob/main/docs/INSTALL_MACOS.md)에 있습니다. ZIP 안의 단독 앱은 `~/Applications/VOLT Guitar FX.app`에 설치됩니다. Universal 빌드의 실행 대상은 macOS 11 이상이며, ad-hoc 서명된 빌드에는 Apple Developer ID 서명과 공증이 포함되지 않습니다.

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

스크립트는 Release 구성 → Universal 빌드 → DSP 테스트 → 번들별 로컬 ad-hoc 서명 및 서명 검증 → ZIP 패키징을 순서대로 수행합니다. 설치는 별도 단계이며, 빌드만으로 기존 DAW 플러그인을 바꾸지 않습니다.

생성 결과:

```text
dist/VOLT-Guitar-FX-macOS/
  VOLT Guitar FX.vst3
  VOLT Guitar FX.component
  VOLT Guitar FX.app
  Install.command
  Validate.command
dist/VOLT-Guitar-FX-macOS.zip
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

사용 중인 DAW를 종료한 후 실행합니다.

```bash
bash dist/VOLT-Guitar-FX-macOS/Install.command
```

| 형식 | 설치 위치 | 사용 |
|---|---|---|
| VST3 | `~/Library/Audio/Plug-Ins/VST3/VOLT Guitar FX.vst3` | VST3 지원 DAW |
| AU | `~/Library/Audio/Plug-Ins/Components/VOLT Guitar FX.component` | Logic Pro, GarageBand 등 AU 지원 호스트 |
| 단독 앱 | `~/Applications/VOLT Guitar FX.app` | DAW 없이 인터페이스 입출력 선택 후 사용 |

관리자 권한은 필요하지 않습니다. 같은 이름의 기존 번들이 있으면 `~/Library/Application Support/VOLT Guitar FX/Install Backups/` 아래에 날짜별로 보존합니다. 설치 후 DAW를 다시 실행해 플러그인을 재검색합니다. 표기 제조사는 **VOLT Audio**, 플러그인 이름은 **VOLT Guitar FX**입니다.

오디오 인터페이스의 악기 입력에 기타를 연결하고 DAW 오디오 트랙에 플러그인을 삽입합니다. 해당 트랙 입력을 선택하고 입력 모니터링을 켭니다. 단독 앱에서는 Options의 오디오 설정에서 장치와 입력·출력 채널을 고릅니다. macOS에서 오디오 입력 권한을 요청하면 허용합니다. 인터페이스의 직접 모니터링과 DAW 모니터링을 함께 켜면 dry와 wet이 겹칠 수 있습니다.

**단독 앱의 첫 실행은 오디오 입력이 음소거되어 있습니다.** 외장 인터페이스와 기타 입력을 선택한 다음 **Options → Audio/MIDI Settings → Mute audio input** 체크를 해제합니다. JUCE가 내장 마이크와 스피커 사이의 피드백을 막기 위해 적용하는 초기 설정입니다. 기타는 인터페이스 입력을 사용하고, 모니터 출력은 헤드폰이나 연결된 모니터 스피커로 지정합니다.

## 4. macOS 확인

설치 후 아래 명령으로 코드 서명, 번들 아키텍처, AU 검증을 실행합니다.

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

저장소의 `.github/workflows/build-macos.yml`이 자동 빌드를 정의합니다. 워크플로는 macOS runner에서 두 CPU 아키텍처를 빌드하고 DSP·플러그인 통합 테스트, 설치, AU 검증을 수행한 뒤 ZIP을 Artifacts로 보관합니다. 각 실행의 성공 여부는 [Actions 실행 기록](https://github.com/reon-company/volt-guitar-fx/actions/workflows/build-macos.yml)에서 확인할 수 있습니다.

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

