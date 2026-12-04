# VOLT Guitar FX

**macOS용 일렉기타 멀티 이펙터 — VST3 · AU · Standalone**

기타 입력을 받아 드라이브·앰프·캐비닛·공간계를 처리하는 C++17/JUCE 프로젝트입니다. 네이티브 플러그인 화면, DSP, DAW 자동화 및 상태 저장, 사용자 프리셋, macOS 빌드·설치 스크립트를 포함합니다.

**macOS Universal 빌드·설치·Apple AU 검증 완료:** [성공한 빌드 #3](https://github.com/reon-company/volt-guitar-fx/actions/runs/47331204358). VST3·AU·Standalone 모두 Apple Silicon과 Intel 코드를 포함합니다. 실제 실행 환경과 테스트 범위는 [검증 기록](docs/VALIDATION.md)에 있습니다.

저장소에는 소스 프로젝트를 보관합니다. **GitHub Actions에서 성공한 macOS 빌드는 Apple Silicon·Intel Universal ZIP을 제공합니다.** ZIP에는 `.vst3`, `.component`, `.app`와 설치·검증 스크립트가 들어 있으며, 이미 빌드된 ZIP을 사용하는 데에는 CMake나 Xcode가 필요하지 않습니다. 확인한 빌드·테스트 범위는 [검증 기록](docs/VALIDATION.md)에 표시합니다.

## 빠른 시작 — 완성된 ZIP 설치

1. [GitHub Actions](https://github.com/reon-company/volt-guitar-fx/actions/workflows/build-macos.yml)에서 성공한 **Build macOS VST3 AU and Standalone** 실행을 엽니다.
2. **Artifacts → VOLT-Guitar-FX-macOS-universal**을 내려받고 압축을 풉니다. 그 안의 `VOLT-Guitar-FX-macOS.zip`도 풀면 VST3·AU·단독 앱과 `Install.command`, `Validate.command`가 들어 있는 폴더가 생깁니다.
3. DAW를 종료하고 해당 폴더의 `Install.command`를 실행합니다. 터미널에서는 `bash` 뒤에 한 칸을 띄운 후 `Install.command`를 끌어 놓고 Return을 누르면 됩니다.
4. DAW를 다시 열어 플러그인을 검색합니다. 제조사는 **VOLT Audio**, 이름은 **VOLT Guitar FX**입니다. Logic Pro·GarageBand에서는 AU를 사용합니다.

설치 대상은 현재 사용자의 플러그인 폴더와 `~/Applications`이며 관리자 권한은 필요하지 않습니다. 실행 대상은 macOS 11 이상으로 설정되어 있고, 빌드는 ad-hoc 서명되어 있습니다. Apple Developer ID 서명과 공증은 포함하지 않습니다.

처음 연결하는 방법, 설치 경로, AU 검사와 단독 앱의 입력 음소거 해제는 [완성 ZIP 설치·사용 안내](docs/INSTALL_MACOS.md)에 있습니다. 다운로드한 ZIP이 이미 있다면 3번부터 진행합니다.

## 소스에서 직접 빌드하기

Mac에 Apple Command Line Tools와 CMake 3.22 이상이 준비되어 있다면, 이 폴더에서 다음 명령을 실행합니다.

```bash
bash Build-and-Install.command
```

Finder에서 `Build-and-Install.command`를 실행해도 됩니다. 처음 빌드할 때 고정된 JUCE 소스를 내려받습니다. 이후 오디오 처리에는 인터넷, 계정, API 키가 필요하지 않습니다.

개발 도구가 없다면 먼저 준비합니다.

```bash
xcode-select --install
# Homebrew를 이미 사용하고 있는 경우:
brew install cmake
```

전체 과정과 환경별 옵션은 [macOS 빌드·설치 안내](docs/BUILD_MACOS.md)에 있습니다.

## 기능

| 구간 | 조절 항목 | 동작 |
|---|---|---|
| Input | -24~+24 dB | 이펙트에 들어가는 신호 레벨 |
| Gate | -80~-15 dB, On/Off | 작은 입력 신호를 부드럽게 억제 |
| Overdrive | Drive, Tone, On/Off | 포화 왜곡과 고역 조절 |
| Amplifier | Glass Clean / British Crunch / Modern Lead, Gain | 서로 다른 포화 특성의 3가지 알고리즘 |
| Tone stack | Bass / Mid / Treble 각각 ±12 dB | 저역·중역·고역 EQ |
| Cabinet | Open 1×12 / Vintage 2×12 / Modern 4×12, On/Off | 스피커 성향을 만드는 3종 필터 |
| Delay | 40~1,000 ms, Feedback 0~85%, Mix 0~60% | 채널별 시간차와 교차 피드백을 가진 스테레오 에코 |
| Reverb | Size 0~100%, Mix 0~60% | 스테레오 Schroeder 방식 잔향 |
| Output | -36~+6 dB | 최종 레벨 조절과 높은 출력의 소프트클리핑 |
| Bypass | 전체 On/Off | 지연을 정렬한 원음으로 부드럽게 전환 |

22개 파라미터를 DAW 자동화에 노출합니다. 지원하는 입출력 레이아웃은 모노→모노, 모노→스테레오, 스테레오→스테레오입니다. MIDI 악기가 아니라 **오디오 이펙트**이므로 오디오 트랙의 insert에 넣습니다.

입력·출력 피크 미터와 게이트 감쇠량을 표시합니다. 노브는 드래그하거나 숫자를 직접 입력할 수 있으며, 더블클릭하면 해당 파라미터의 기본값으로 돌아갑니다. 화면은 크기를 조절할 수 있고, 키보드 포커스 및 툴팁을 지원합니다.

## 7개 기본 프리셋

| 프리셋 | 시작점 |
|---|---|
| Glass Bloom | 개방적인 클린과 가벼운 잔향 |
| Edge of Breakup | 가벼운 크런치; 처음 실행할 때 선택됨 |
| Brit Rhythm | 중역이 살아 있는 리듬 오버드라이브 |
| Modern Lead | 지속음과 스테레오 딜레이를 조합한 리드 |
| Ambient Glass | 클린·긴 에코·넓은 잔향 |
| Tight Metal | 비교적 강한 게이트와 하이게인 리듬 |
| Warm Blues | 중역을 강조하고 고역을 둥글게 만든 톤 |

상단 **SAVE**로 현재 톤을 `.volt` 파일에 저장하고 **LOAD**로 불러옵니다. DAW 프로젝트에 저장되는 플러그인 상태에도 파라미터를 모두 포함합니다. 모델이 특정 상용 앰프나 캐비닛을 측정·복제한 것은 아닙니다. 캐비닛은 **알고리즘 필터**이며 외부 IR 로더는 포함하지 않습니다.

## 기타 연결

1. 기타를 오디오 인터페이스의 악기 입력에 연결합니다.
2. DAW에서 해당 입력을 사용하는 오디오 트랙을 만들고 **VOLT Guitar FX**를 삽입합니다.
3. 입력 모니터링을 켭니다. Logic Pro·GarageBand에서는 AU 버전을 선택합니다.
4. 인터페이스의 입력 게인을 조절해 강하게 연주할 때도 입력이 클리핑되지 않게 합니다.
5. `Edge of Breakup` 또는 `Glass Bloom`에서 시작하고 Output을 조절합니다.

단독 앱은 `~/Applications/VOLT Guitar FX.app`에 설치됩니다. **Options → Audio/MIDI Settings**에서 외장 인터페이스와 채널을 선택합니다. 첫 실행 시 **Mute audio input**이 켜져 있으므로 입력 장치를 고른 후 해제합니다. macOS 오디오 입력 권한도 허용해야 합니다.

직접 모니터링과 플러그인 모니터링을 동시에 켜면 원음과 효과음이 섞입니다. 효과음만 들으려면 인터페이스의 직접 모니터링을 끄고 DAW/단독 앱을 통해 모니터링합니다.

실시간 연주 시작 설정으로 48kHz·128 samples를 사용할 수 있습니다. 오디오 장치와 CPU 여유에 따라 64 또는 256 samples로 바꿉니다. **플러그인 내부 지연은 32 samples, 48kHz에서 약 0.67ms**이며 오디오 인터페이스·드라이버·DAW 버퍼의 왕복 지연은 여기에 추가됩니다.

## 신호 흐름과 구현

입력 게인 → 게이트 → 2배 오버샘플링 오버드라이브·앰프 → 3밴드 EQ → 캐비닛 → 딜레이 → 리버브 → 출력 게인·보호 → 바이패스 교차 전환 순서입니다.

- 왜곡 구간의 65-tap FIR 업/다운샘플링으로 aliasing을 줄입니다. 높은 게인에서 aliasing이 완전히 사라진다는 의미는 아닙니다.
- 파라미터는 시간 기준으로 스무딩합니다. 모델 변경에도 교차 전환을 적용합니다.
- 딜레이 시간을 바꾸면 테이프 딜레이처럼 순간적인 pitch glide가 생길 수 있습니다. 템포 동기화는 포함하지 않습니다.
- 버퍼는 `prepare()`에서 마련하고, DSP의 `process()`에서는 동적 메모리 할당·파일 I/O·잠금을 사용하지 않습니다.
- 오디오 입력이나 파라미터의 NaN/Infinity는 상태를 오염시키지 않도록 처리합니다.
- 전체 바이패스의 dry 경로에 같은 32샘플 지연을 적용합니다. 전환 완료 후 원음과 sample-exact하게 일치합니다. 호스트에는 지연을 보고합니다.

## 소리 예제

`tests/render_demo.cpp`는 동일한 합성 plucked-string 입력으로 dry/클린/크런치/리드/앰비언트 WAV 5개를 생성합니다. 각각 12초, 48kHz, 스테레오 PCM16입니다. **실제 기타 연주 녹음이 아닙니다.** 각 프리셋의 출력 레벨을 유지하며, 청감상 음량을 동일하게 맞춘 비교는 아닙니다. 생성된 WAV는 Git 저장소에 포함하지 않습니다.

생성하려면 Mac 빌드 후 다음 명령을 실행합니다.

```bash
build/macos/volt_render_demo demo-audio
```

## 프로젝트 구조

```text
Source/
  Parameters.h          파라미터 ID·범위·기본값
  FactoryPresets.h      7개 공통 프리셋
  DspEngine.h           독립 C++ 오디오 엔진
  PluginProcessor.*    JUCE/호스트 연결·자동화·상태 저장
  PluginEditor.*       네이티브 사용자 화면
tests/                  DSP·플러그인 검증 및 오디오 렌더러
scripts/                macOS 빌드·설치·검증
docs/                   빌드 안내·검증 기록·화면
demo-audio/             합성 테스트 신호·생성되는 톤 예제 설명
.github/workflows/      macOS Universal 자동 빌드 정의
```

Windows/Linux용 코드 경로도 구성되어 있지만 이번 전달물의 목표 플랫폼은 macOS입니다. macOS 기본 빌드는 Apple Silicon과 Intel을 함께 포함하는 Universal이며, 실행 대상은 macOS 11 이상으로 설정되어 있습니다. 실제 Mac·DAW 호환 결과는 확인한 범위만 [검증 기록](docs/VALIDATION.md)에 표시합니다.

## 배포 관련

빌드 스크립트는 로컬 개발용 ad-hoc 서명을 적용합니다. Apple Developer ID 서명이나 공증된 상용 설치 프로그램은 포함하지 않습니다. JUCE 8은 AGPLv3와 JUCE 라이선스 선택 구조이며, 배포 방식에 따라 적절한 JUCE 라이선스가 필요합니다. 자세한 타사 구성은 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)에 있습니다.

## 참고

- [JUCE 공식 플러그인 CMake 예제](https://github.com/juce-framework/JUCE/tree/8.0.17-security/examples/CMake/AudioPlugin)
- [JUCE AudioProcessorValueTreeState](https://docs.juce.com/master/classjuce_1_1AudioProcessorValueTreeState.html)
- [Apple: Logic Pro의 Audio Units 호환](https://support.apple.com/en-gb/102082)
- [Apple: macOS 배포 전 공증](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution)
