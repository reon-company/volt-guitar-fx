# VOLT Guitar FX — macOS 완성 ZIP 설치·사용

VOLT Guitar FX는 일렉기타용 **VST3·AU 플러그인과 단독 앱**입니다. 이 안내는 이미 빌드된 `VOLT-Guitar-FX-macOS.zip`을 사용하는 방법입니다. **CMake, Xcode, Apple Command Line Tools 없이 설치할 수 있습니다.**

Universal 빌드는 **Apple Silicon(arm64)과 Intel(x86_64)**을 함께 포함하고, 실행 대상은 **macOS 11 이상**으로 설정되어 있습니다. 개별 macOS·DAW에서 확인한 범위는 [검증 기록](https://github.com/reon-company/volt-guitar-fx/blob/main/docs/VALIDATION.md)에 표시합니다.

프로젝트 저장소: [reon-company/volt-guitar-fx](https://github.com/reon-company/volt-guitar-fx)

## 1. ZIP 준비

이미 `VOLT-Guitar-FX-macOS.zip`이 있다면 압축을 풀고 2절로 진행합니다.

GitHub에서 받으려면 [Actions](https://github.com/reon-company/volt-guitar-fx/actions/workflows/build-macos.yml)의 성공한 **Build macOS VST3 AU and Standalone** 실행을 열고 **Artifacts → VOLT-Guitar-FX-macOS-universal**을 내려받습니다. 아티팩트 다운로드에 GitHub 로그인이 필요할 수 있습니다.

아티팩트 ZIP을 풀면 `VOLT-Guitar-FX-macOS.zip`과 빌드에서 생성한 AU 검사 로그가 들어 있습니다. 안쪽 배포 ZIP도 풉니다. 설치에는 다음 항목이 모두 있는 `VOLT-Guitar-FX-macOS` 폴더를 사용합니다.

```text
VOLT-Guitar-FX-macOS/
  VOLT Guitar FX.vst3
  VOLT Guitar FX.component
  VOLT Guitar FX.app
  Install.command
  Validate.command
```

## 2. 현재 사용자 계정에 설치

1. DAW와 실행 중인 VOLT Guitar FX 앱을 종료합니다.
2. 압축을 푼 폴더를 그대로 둔 상태에서 `Install.command`를 실행합니다. 터미널에서는 `bash` 뒤에 한 칸을 띄우고 이 파일을 끌어 놓은 다음 Return을 누릅니다.
3. 터미널에 각 번들의 `Installed:` 경로가 출력되면 DAW를 다시 열어 플러그인을 검색합니다.

폴더를 다운로드 폴더에 두었다면 아래 명령으로 실행할 수 있습니다. 다른 위치에 풀었다면 파일 경로를 바꿉니다.

```bash
bash "$HOME/Downloads/VOLT-Guitar-FX-macOS/Install.command"
```

| 형식 | 설치 위치 | 사용처 |
|---|---|---|
| VST3 | `~/Library/Audio/Plug-Ins/VST3/VOLT Guitar FX.vst3` | VST3 지원 DAW |
| AU | `~/Library/Audio/Plug-Ins/Components/VOLT Guitar FX.component` | Logic Pro·GarageBand 등 AU 지원 호스트 |
| 단독 앱 | `~/Applications/VOLT Guitar FX.app` | DAW 없이 기타 연주 |

`~`는 현재 사용자의 홈 폴더입니다. 관리자 권한은 필요하지 않습니다. 설치 스크립트는 번들 서명을 확인하며, 같은 이름의 기존 설치가 있으면 `~/Library/Application Support/VOLT Guitar FX/Install Backups/`에 날짜별로 보관합니다.

배포 빌드는 **ad-hoc 서명**되어 있으며 **Apple Developer ID 서명과 Apple 공증은 포함하지 않습니다.** 다운로드한 앱이나 플러그인을 처음 실행할 때 macOS 확인 절차가 나타날 수 있습니다. 출처를 확인한 해당 항목의 실행이 차단된 경우 macOS의 **개인정보 보호 및 보안 → 그래도 열기** 절차를 사용합니다. macOS 버전에 따라 메뉴 이름이 다를 수 있습니다. 자세한 화면은 [Apple의 앱 실행 안내](https://support.apple.com/ko-kr/102445)에 있습니다.

## 3. DAW에서 기타 연결

1. 기타를 오디오 인터페이스의 악기 입력(Hi-Z)에 연결합니다.
2. DAW 오디오 설정에서 인터페이스를 입력·출력 장치로 선택합니다.
3. 해당 기타 입력을 사용하는 **오디오 트랙**에 **VOLT Audio → VOLT Guitar FX**를 삽입합니다. Logic Pro·GarageBand에서는 AU를 선택합니다.
4. 트랙의 입력 모니터링을 켜고, 인터페이스 입력 게인을 조절해 강하게 연주할 때도 클리핑되지 않게 합니다.
5. `Edge of Breakup` 또는 `Glass Bloom` 프리셋에서 시작해 Output을 조절합니다.

효과음만 듣고 싶다면 인터페이스의 직접 모니터링을 끕니다. 직접 모니터링과 DAW 모니터링을 함께 켜면 원음과 처리된 소리가 동시에 들립니다. VOLT Guitar FX는 MIDI 악기가 아니라 오디오 이펙트이므로 기타 오디오 입력이 필요합니다.

## 4. 단독 앱으로 연주

`~/Applications/VOLT Guitar FX.app`을 실행합니다. Finder의 **이동 → 폴더로 이동**에서 `~/Applications`를 입력하면 설치 폴더를 열 수 있습니다.

**Options → Audio/MIDI Settings**에서 인터페이스, 기타 입력 채널과 출력 채널을 선택합니다. **첫 실행 시 `Mute audio input`이 켜져 있으므로 입력을 선택한 뒤 해제합니다.** 오디오 입력 권한을 요청하면 허용합니다. 출력은 인터페이스에 연결한 헤드폰이나 모니터 스피커로 지정합니다.

버퍼는 48kHz·128 samples에서 시작하고, 소리가 끊기면 256 samples로 늘릴 수 있습니다. 입력·출력 미터가 움직이지 않으면 선택한 입력 채널, 입력 모니터링 또는 `Mute audio input`, macOS 오디오 입력 권한을 확인합니다.

## 5. 설치와 AU 검사

패키지의 `Validate.command`를 터미널에서 실행합니다. 다운로드 폴더에 풀었다면 다음과 같습니다.

```bash
bash "$HOME/Downloads/VOLT-Guitar-FX-macOS/Validate.command"
```

이 명령은 설치된 세 번들의 코드 서명과 아키텍처 정보를 확인하고 macOS의 AU 검사를 실행합니다. AU만 검사하려면 다음 명령을 사용합니다.

```bash
/usr/bin/auval -v aufx Vgfx Volt
```

`AU VALIDATION SUCCEEDED`는 해당 Mac에서 AU 검사가 통과했다는 뜻입니다. VST3는 사용할 DAW에서 검색과 오디오 재생을 확인합니다. AU가 검색되지 않으면 설치 경로를 확인하고 DAW를 재시작한 뒤 플러그인을 재검색합니다.

## 6. 업데이트와 제거

업데이트할 때는 DAW와 단독 앱을 종료하고 새 ZIP의 `Install.command`를 실행합니다. 이전 버전은 설치 백업 폴더에 보관됩니다.

제거하려면 DAW와 단독 앱을 종료한 뒤 위 설치 경로의 `VOLT Guitar FX.vst3`, `VOLT Guitar FX.component`, `VOLT Guitar FX.app`을 휴지통으로 이동합니다. 따로 저장한 `.volt` 프리셋과 DAW 프로젝트는 이 세 번들과 별도로 보관됩니다.
