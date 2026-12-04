# VOLT Guitar FX — macOS 설치·사용

VOLT Guitar FX v0.2.0은 기타 입력과 이펙트·튜너·출력을 직접 처리하는 **독립 macOS 앱**입니다. 앱을 실행하는 데 Audition·Logic Pro 등의 프로그램이나 CMake·Xcode·Apple Command Line Tools가 필요하지 않습니다. DAW에서 사용할 VST3·AU 형식도 별도 전체 패키지에 포함합니다.

Universal 빌드는 **Apple Silicon(arm64)과 Intel(x86_64)**을 함께 포함하고 **macOS 11 이상**을 대상으로 합니다. **v0.2.0 [빌드 #4](https://github.com/reon-company/volt-guitar-fx/actions/runs/47339248863)**에서 Universal 빌드·설치·AU 검증을 통과했습니다. 버전별 실제 빌드·실행 확인 범위는 [검증 기록](https://github.com/reon-company/volt-guitar-fx/blob/main/docs/VALIDATION.md)에 표시합니다.

프로젝트 저장소: [reon-company/volt-guitar-fx](https://github.com/reon-company/volt-guitar-fx)

## 1. 독립 앱 ZIP 받기

이미 `VOLT-Guitar-FX-App-macOS-Universal.zip`이 있다면 압축을 풀고 2절로 진행합니다.

GitHub에서 받으려면 [Actions](https://github.com/reon-company/volt-guitar-fx/actions/workflows/build-macos.yml)의 해당 버전 성공 실행을 열고 **Artifacts → VOLT-Guitar-FX-App-macOS-universal**을 내려받습니다. 아티팩트 ZIP 안의 `VOLT-Guitar-FX-App-macOS-Universal.zip`도 풉니다. GitHub 아티팩트 다운로드에는 로그인이 필요할 수 있습니다.

## 2. Mac 앱으로 실행

1. 압축을 푼 폴더의 **VOLT Guitar FX.app**을 Mac의 **응용 프로그램** 폴더로 끌어 놓습니다.
2. **VOLT Guitar FX**를 두 번 클릭합니다. 현재 사용자만 사용할 때는 `~/Applications` 폴더에 둘 수도 있습니다.
3. 기타를 오디오 인터페이스의 악기 입력(Hi-Z)에 연결합니다.
4. 앱의 **Audio Settings**에서 입력 장치와 **Input 1 또는 Input 2 중 기타를 연결한 한 채널**을 선택합니다.
5. 출력 장치와 좌우 **출력 채널 두 개**를 선택합니다. 일반적으로 Output 1과 Output 2입니다.
6. macOS 오디오 입력 권한을 요청하면 허용한 뒤 **Start Monitoring**을 누릅니다.

앱 전용 ZIP에서는 `Install.command`를 실행하지 않습니다. 앱 자체가 **모노 입력 한 채널 → 스테레오 출력 두 채널**로 처리합니다. 공간계 효과를 끄면 기타 신호가 좌우 중앙에 놓이고, 스테레오 딜레이와 리버브를 켜면 양쪽의 반복음과 잔향이 달라집니다.

**앱을 열면 모니터링은 꺼져 있습니다.** 장치와 채널을 고른 뒤 **Start Monitoring**으로 듣기를 시작하고 **Stop Monitoring**으로 출력을 멈춥니다. 출력은 인터페이스에 연결한 헤드폰이나 모니터 스피커로 지정합니다. 인터페이스의 직접 모니터링을 함께 켜면 원음과 앱의 처리음이 동시에 들릴 수 있습니다.

배포 빌드는 **ad-hoc 서명**되어 있으며 **Apple Developer ID 서명과 Apple 공증은 포함하지 않습니다.** 처음 열 때 실행이 차단되면 앱 이름과 출처를 확인하고 **시스템 설정 → 개인정보 보호 및 보안 → 그래도 열기** 절차를 사용할 수 있습니다. 자세한 화면은 [Apple의 앱 실행 안내](https://support.apple.com/ko-kr/102445)에 있습니다.

## 3. 튜너와 이펙트

상단 튜너는 **이펙트가 적용되기 전의 기타 입력**을 분석해 음 이름·옥타브, 주파수와 센트 오차를 표시합니다. 기준음은 **A4=440Hz**입니다. 한 번에 한 줄씩 연주하고 잠시 유지합니다.

| 표시 | 의미 |
|---|---|
| 음 이름·옥타브 | 감지한 음에 가장 가까운 반음 |
| Hz | 감지한 주파수 |
| 음수 cents | 표시된 음보다 낮음 |
| 양수 cents | 표시된 음보다 높음 |
| 0 cents 부근 | 해당 음정에 가까움 |

**모니터링을 꺼도 튜너는 계속 동작합니다.** 오디오 인터페이스와 입력 채널은 연결된 상태로 두어야 합니다. 앱 출력을 끄는 동작과 인터페이스 자체의 직접 모니터링은 별개입니다.

`Two-Rock Clean` 또는 `Centaur Edge` 프리셋에서 시작해 드라이브·앰프·EQ·캐비닛·딜레이·리버브와 Output을 조절합니다. **SAVE**로 현재 톤을 `.volt` 파일에 저장하고 **LOAD**로 다시 불러올 수 있습니다. 자세한 안내는 [독립 앱 사용 설명](https://github.com/reon-company/volt-guitar-fx/blob/main/docs/STANDALONE_MACOS.md)에 있습니다.

## 4. 소리가 나지 않거나 끊길 때

- 입력 장치와 Input 1/Input 2 선택이 실제 기타 연결 위치와 일치하는지 확인합니다.
- **Start Monitoring**을 눌렀는지 확인합니다. 튜닝만 할 때는 모니터링을 켜지 않아도 됩니다.
- Mac의 개인정보 보호 설정에서 VOLT Guitar FX의 마이크·오디오 입력 권한을 확인합니다.
- 출력 장치, 출력 두 채널과 헤드폰·스피커 연결을 확인합니다.
- Audio Settings에서 버퍼를 128 samples로 시작하고 오디오가 끊기면 256 samples로 늘릴 수 있습니다.

## 5. DAW용 VST3·AU도 설치할 경우

전체 패키지는 **VOLT-Guitar-FX-macOS-universal** 아티팩트의 `VOLT-Guitar-FX-macOS.zip`입니다. 아티팩트 ZIP과 내부 배포 ZIP을 풀면 다음 항목이 들어 있습니다.

```text
VOLT-Guitar-FX-macOS/
  VOLT Guitar FX.vst3
  VOLT Guitar FX.component
  VOLT Guitar FX.app
  Install.command
  Validate.command
```

1. DAW와 실행 중인 VOLT Guitar FX 앱을 종료합니다.
2. 전체 패키지의 `Install.command`를 실행합니다. 터미널에서는 `bash` 뒤에 한 칸을 띄우고 이 파일을 끌어 놓은 다음 Return을 누릅니다.
3. 설치 경로가 출력되면 DAW를 다시 열어 플러그인을 검색합니다.

다운로드 폴더에 풀었다면 다음 명령을 사용할 수 있습니다. 다른 위치에 풀었다면 경로를 바꿉니다.

```bash
bash "$HOME/Downloads/VOLT-Guitar-FX-macOS/Install.command"
```

| 형식 | 설치 위치 | 사용처 |
|---|---|---|
| VST3 | `~/Library/Audio/Plug-Ins/VST3/VOLT Guitar FX.vst3` | VST3 지원 DAW |
| AU | `~/Library/Audio/Plug-Ins/Components/VOLT Guitar FX.component` | Logic Pro·GarageBand 등 |
| 독립 앱 | `~/Applications/VOLT Guitar FX.app` | DAW 없이 기타 연주 |

`~`는 현재 사용자의 홈 폴더입니다. 전체 패키지 설치에는 관리자 권한이 필요하지 않습니다. 설치 스크립트는 서명을 확인하고, 같은 이름의 기존 번들을 `~/Library/Application Support/VOLT Guitar FX/Install Backups/`에 날짜별로 보관합니다.

DAW에서는 기타 입력을 사용하는 **오디오 트랙**에 **VOLT Audio → VOLT Guitar FX**를 삽입하고 트랙의 입력 모니터링을 켭니다. Logic Pro·GarageBand에서는 AU를 선택합니다. 플러그인은 MIDI 악기가 아니라 오디오 이펙트입니다.

## 6. 플러그인 설치와 AU 검사

전체 패키지를 설치한 경우 `Validate.command`로 설치된 세 번들의 서명·아키텍처와 AU를 검사할 수 있습니다. 독립 앱만 사용한다면 AU 설치·검사는 필요하지 않습니다.

```bash
bash "$HOME/Downloads/VOLT-Guitar-FX-macOS/Validate.command"
```

AU만 검사하려면 다음 명령을 사용합니다.

```bash
/usr/bin/auval -v aufx Vgfx Volt
```

`AU VALIDATION SUCCEEDED`는 해당 Mac에서 AU 검사가 통과했다는 뜻입니다. VST3는 사용할 DAW에서 검색과 오디오 재생을 확인합니다. AU가 검색되지 않으면 설치 경로를 확인하고 DAW를 재시작한 뒤 플러그인을 재검색합니다.

## 7. 업데이트와 제거

**독립 앱:** 앱을 종료한 뒤 새 ZIP의 `VOLT Guitar FX.app`으로 응용 프로그램 폴더의 기존 앱을 교체합니다. 이전 버전을 보관하려면 교체 전에 별도 폴더로 옮깁니다. 제거할 때는 앱을 종료한 뒤 해당 `.app`을 휴지통으로 이동합니다.

**전체 패키지:** DAW와 앱을 종료하고 새 패키지의 `Install.command`를 실행합니다. 이전 번들은 설치 백업 폴더에 보관됩니다. 제거하려면 위 설치 경로의 `.vst3`, `.component`, `.app`을 휴지통으로 이동합니다.

따로 저장한 `.volt` 프리셋과 DAW 프로젝트는 앱·플러그인 번들과 별도로 보관됩니다.
