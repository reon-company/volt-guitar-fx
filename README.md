# VOLT Guitar FX

**macOS 독립 실행 기타 이펙터·튜너 — Apple Silicon · Intel / VST3 · AU도 제공**

VOLT Guitar FX v0.3.0은 앱 자체에서 기타 입력·이펙트·튜너·오디오 출력을 처리하는 네이티브 macOS 앱입니다. **VOLT Guitar FX.app만 실행하면 연주할 수 있으며 Audition, Logic Pro 등의 별도 프로그램이 필요하지 않습니다.** 모노 기타 입력을 스테레오로 출력하고, DAW에서 사용할 VST3·AU 형식도 함께 구성합니다. Marshall JCM800, Mesa Dual Rectifier, Two-Rock Classic Reverb 성향의 앰프와 TS9·Centaur·RAT 성향의 드라이브를 조합합니다. **TS9·Centaur·RAT를 동시에 켜고 연결 순서를 바꾸는 직렬 페달 체인**을 사용할 수 있습니다.

**[v0.3.0 macOS Universal 빌드 #5](https://github.com/reon-company/volt-guitar-fx/actions/runs/47344855275)가 성공했습니다.** VST3·AU·독립 앱의 arm64+x86_64 번들을 생성하고, Apple Silicon에서 3개 테스트 suite·ad-hoc 서명 검사·빌드 계정 설치·Apple AU 검증을 통과했습니다. 검사 수치, 전달 파일 해시와 실제 확인 범위는 [검증 기록](docs/VALIDATION.md)에 표시합니다.

저장소에는 C++17/JUCE 소스를 보관합니다. GitHub Actions의 완성된 macOS 빌드에서는 **앱 전용 ZIP**과 **VST3·AU를 포함한 전체 ZIP**을 구분합니다. 이미 빌드된 앱을 사용하는 데에는 CMake나 Xcode가 필요하지 않습니다.

## 빠른 시작 — Mac 앱 실행

1. `VOLT-Guitar-FX-App-macOS-Universal.zip`의 압축을 풉니다. GitHub에서는 [Actions](https://github.com/reon-company/volt-guitar-fx/actions/workflows/build-macos.yml)의 해당 버전 성공 실행에서 **Artifacts → VOLT-Guitar-FX-App-macOS-universal**을 받습니다. 아티팩트 ZIP 안의 앱 전용 ZIP도 풉니다.
2. **VOLT Guitar FX.app**을 Mac의 **응용 프로그램** 폴더로 끌어 놓고 두 번 클릭합니다. 현재 사용자만 사용할 경우 `~/Applications`에 둘 수 있습니다.
3. **Audio Settings**에서 기타를 연결한 입력 장치와 **Input 1 또는 Input 2 중 한 채널**, 출력 장치와 **출력 두 채널**을 선택합니다.
4. macOS 오디오 입력 권한을 허용하고 **Start Monitoring**을 누릅니다. 프리셋과 노브로 톤을 조절합니다.

앱 전용 ZIP은 `.app`을 옮겨 실행하며 플러그인 설치 스크립트를 실행하지 않습니다. 처음 열면 모니터링은 꺼져 있고, **Stop Monitoring**을 누르면 출력 모니터링을 멈춥니다. 튜너는 모니터링이 꺼진 동안에도 선택한 기타 입력의 음 이름·주파수·센트 오차를 표시합니다. 기준음은 **A4 = 440Hz**입니다.

앱 사용은 [독립 앱 안내](docs/STANDALONE_MACOS.md), 전체 패키지 설치는 [설치·사용 안내](docs/INSTALL_MACOS.md)를 참고하세요. Universal 빌드는 macOS 11 이상을 대상으로 하며, 개발용 ad-hoc 서명에 Apple Developer ID 서명과 공증은 포함하지 않습니다.

## DAW에서 사용할 경우 — VST3·AU 설치

1. 성공한 해당 버전의 Actions 실행에서 **VOLT-Guitar-FX-macOS-universal** 아티팩트를 받고, 내부 `VOLT-Guitar-FX-macOS.zip`을 풉니다.
2. DAW를 종료하고 `Install.command`를 실행합니다. 현재 사용자 플러그인 폴더와 `~/Applications`에 설치하며 관리자 권한은 필요하지 않습니다.
3. DAW를 다시 열어 **VOLT Audio → VOLT Guitar FX**를 오디오 트랙에 삽입합니다. Logic Pro·GarageBand에서는 AU를 사용합니다.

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
| Drive 1 | TS9 Style / Centaur Style / RAT Style, Drive, Tone, Level ±18 dB, On/Off | 첫 번째 페달의 모델과 왜곡·부스트 |
| Centaur | Drive, Tone, Level ±18 dB, 별도 On/Off | 독립 Centaur 페달 |
| RAT | Drive, Tone, Level ±18 dB, 별도 On/Off | 독립 RAT 페달 |
| Pedal order | 6가지 순서 | 세 페달의 직렬 연결 순서; 설정은 각 페달에 유지 |
| Amplifier | Two-Rock Style / Marshall Style / Mesa/Boogie Style, Gain | Classic Reverb·JCM800·Dual Rectifier 성향을 목표로 한 3가지 알고리즘 |
| Tone stack | Bass / Mid / Treble 각각 ±12 dB | 저역·중역·고역 EQ |
| Cabinet | Open 1×12 / Vintage 2×12 / Modern 4×12, On/Off | 스피커 성향을 만드는 3종 필터 |
| Delay | 40~1,000 ms, Feedback 0~85%, Mix 0~60% | 채널별 시간차와 교차 피드백을 가진 스테레오 에코 |
| Reverb | Size 0~100%, Mix 0~60% | 스테레오 Schroeder 방식 잔향 |
| Output | -36~+6 dB | 최종 레벨 조절과 높은 출력의 소프트클리핑 |
| Bypass | 전체 On/Off | 지연을 정렬한 원음으로 부드럽게 전환 |
| Tuner — 독립 앱 | 음 이름·옥타브, Hz, cents | 이펙트 전 모노 입력을 분석; A4=440Hz, 모니터링을 꺼도 동작 |

독립 앱의 입출력은 **모노 입력 한 채널 → 스테레오 출력 두 채널**입니다. VST3·AU에서는 33개 파라미터를 DAW 자동화에 노출하며, 모노→모노, 모노→스테레오, 스테레오→스테레오를 지원합니다. 플러그인은 **오디오 이펙트**이므로 DAW의 오디오 트랙 insert에 넣습니다.

입력·출력 피크 미터와 게이트 감쇠량을 표시합니다. 노브는 드래그하거나 숫자를 직접 입력할 수 있으며, 더블클릭하면 해당 파라미터의 기본값으로 돌아갑니다. 화면은 크기를 조절할 수 있고, 키보드 포커스 및 툴팁을 지원합니다.

## 앰프와 드라이브

| 화면의 모델 | 목표로 한 장비 | 자체 알고리즘의 방향 |
|---|---|---|
| Two-Rock Style | Two-Rock Classic Reverb | 피킹 강약을 살리는 클린과 완만한 브레이크업 |
| Marshall Style | Marshall JCM800 | 중역을 살린 크런치와 록 리듬 |
| Mesa/Boogie Style | Mesa Dual Rectifier | 강한 포화와 타이트한 하이게인 |
| TS9 Style | Ibanez TS9 Tube Screamer | 저역을 정리하고 중역을 강조하는 소프트클리핑 |
| Centaur Style | Klon Centaur | Drive에 따라 원음과 왜곡 신호를 섞는 부스트·오버드라이브 |
| RAT Style | Pro Co RAT 계열 | 더 강한 하드클리핑과 고역 필터링 |

**Drive 1 · Centaur · RAT**의 세 페달을 각각 켜거나 끄고, **Pedal order**에서 연결 순서를 선택합니다. Drive 1은 기존 TS9·Centaur·RAT 모델 선택을 유지합니다. Drive 1을 TS9 Style로 선택하면 TS9·Centaur·RAT 세 종류를 동시에 사용할 수 있습니다. 세 페달을 모두 끄거나 원하는 한두 개만 사용하는 것도 가능합니다. **ALL ON / ALL OFF**는 세 페달을 한 번에 켜거나 끄며 노브 값과 순서를 유지합니다.

연결 순서는 Drive 1 → Centaur → RAT, Drive 1 → RAT → Centaur, Centaur → Drive 1 → RAT, Centaur → RAT → Drive 1, RAT → Drive 1 → Centaur, RAT → Centaur → Drive 1의 **6가지**입니다. 페달 체인의 출력은 앰프로 들어갑니다. 순서를 바꿔도 각 페달의 노브 값과 On/Off 설정은 유지됩니다.

각 페달에는 독립적인 On/Off와 **Drive·Tone·Level**이 있습니다. Drive는 왜곡량, Tone은 밝기, Level은 다음 단계로 보내는 출력입니다. **각 페달의 Level은 선택한 연결 순서에서 다음 페달 또는 앰프로 보내는 신호를 바꿉니다.** 따라서 Level을 올리면 뒤 단계의 포화량도 달라집니다. 최종 청취 음량은 Output으로 조절합니다. 페달을 끄면 해당 페달의 Drive·Tone·Level은 신호에 영향을 주지 않습니다. 모든 모델에서 Tone을 올리면 밝아지는 공통 조작 방식을 사용하므로 실제 RAT의 Filter 노브 방향과는 다릅니다.

### 세 페달을 바로 사용하기

1. 상단 프리셋에서 **TS9 + Centaur + RAT**를 선택합니다. 세 페달이 모두 켜집니다.
2. **Pedal order**에서 원하는 연결 순서를 선택합니다. 화면 카드도 연결 순서에 맞춰 이동합니다.
3. 각 카드의 On/Off와 Drive·Tone·Level을 독립적으로 조절합니다.
4. 원하는 앰프를 고르고 Output으로 전체 음량을 맞춥니다.

TS9와 Centaur만 함께 쓰고 싶다면 **TS9 + Centaur** 프리셋을 선택하면 됩니다.

표의 음색은 이 프로젝트의 설계 목표입니다. 실제 장비를 측정한 프로파일이나 전체 회로 복제, 제조사 공식 모델은 아닙니다. 제조사·제품명은 참고 장비를 구분하기 위해 표시합니다. 캐비닛은 **알고리즘 필터**이며 외부 IR 로더는 포함하지 않습니다.

## 9개 기본 프리셋

| 프리셋 | 시작점 |
|---|---|
| Two-Rock Clean | 개방적인 클린과 가벼운 잔향 |
| Centaur Edge | Centaur와 클린 앰프의 가벼운 브레이크업; 처음 실행할 때 선택됨 |
| Marshall Crunch | 중역이 살아 있는 록 리듬 |
| Mesa Lead | 하이게인과 스테레오 딜레이를 조합한 리드 |
| Ambient Two-Rock | 클린·긴 에코·넓은 잔향 |
| RAT Tight Metal | RAT 드라이브와 강한 게이트를 사용하는 하이게인 리듬 |
| TS9 Blues | TS9의 중역과 앰프의 브레이크업을 조합한 톤 |
| TS9 + Centaur | TS9와 Centaur를 동시에 켠 직렬 드라이브 |
| TS9 + Centaur + RAT | 세 페달을 모두 켠 직렬 드라이브 |

상단 **SAVE**로 현재 톤을 `.volt` 파일에 저장하고 **LOAD**로 불러옵니다. DAW 프로젝트 상태에도 세 페달의 설정과 연결 순서를 모두 포함합니다. **v0.2.0의 24개 파라미터와 기존 7개 프리셋 설정·순서를 유지**하며, 이전 상태를 불러올 때 새 Centaur와 RAT는 꺼진 상태로 추가되며 순서는 기본값으로 설정됩니다. v0.1.0의 22개 파라미터 상태도 지원하며 첫 페달의 모델·Level은 TS9 Style·0 dB로 채웁니다. v0.1.0과는 앰프·첫 페달 알고리즘이 달라 음색 차이가 있을 수 있습니다.

## 기타 연결

1. 기타를 오디오 인터페이스의 악기 입력에 연결합니다.
2. **VOLT Guitar FX.app → Audio Settings**에서 해당 기타 입력 한 채널과 좌우 출력 두 채널을 선택합니다.
3. **Start Monitoring**으로 소리를 듣습니다. 튜닝만 할 때는 모니터링을 켜지 않아도 됩니다.
4. 인터페이스의 입력 게인을 조절해 강하게 연주할 때도 입력이 클리핑되지 않게 합니다.
5. `Centaur Edge` 또는 `Two-Rock Clean`에서 시작하고 Output을 조절합니다.

앱의 튜너는 이펙트가 적용되기 전 입력을 분석합니다. 한 번에 한 줄씩 연주하면 가장 가까운 음 이름과 센트 오차가 표시됩니다. 입력 장치 연결과 macOS 오디오 입력 권한이 필요합니다.

직접 모니터링과 플러그인 모니터링을 동시에 켜면 원음과 효과음이 섞입니다. 효과음만 들으려면 인터페이스의 직접 모니터링을 끄고 DAW/단독 앱을 통해 모니터링합니다.

실시간 연주 시작 설정으로 48kHz·128 samples를 사용할 수 있습니다. 오디오 장치와 CPU 여유에 따라 64 또는 256 samples로 바꿉니다. **플러그인 내부 지연은 32 samples, 48kHz에서 약 0.67ms**이며 오디오 인터페이스·드라이버·DAW 버퍼의 왕복 지연은 여기에 추가됩니다.

## 신호 흐름과 구현

입력 게인 → 게이트 → **선택한 순서의 세 페달 → 앰프** → 3밴드 EQ → 캐비닛 → 딜레이 → 리버브 → 출력 게인·보호 → 바이패스 교차 전환 순서입니다. 세 페달과 앰프는 동일한 2배 오버샘플링 구간에서 처리하며 내부 지연은 32샘플을 유지합니다.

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
  FactoryPresets.h      9개 공통 프리셋
  DspEngine.h           독립 C++ 오디오 엔진
  StandaloneApp.cpp     오디오 장치·모니터링·튜너를 갖춘 Mac 앱
  Tuner.h               원음 입력 분석용 튜너
  PluginProcessor.*    JUCE/호스트 연결·자동화·상태 저장
  PluginEditor.*       네이티브 사용자 화면
tests/                  DSP·플러그인 검증 및 오디오 렌더러
scripts/                macOS 빌드·설치·검증
docs/                   빌드 안내·검증 기록·화면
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
- [Marshall JCM800 2203](https://www.marshall.com/us/en/product/jcm800-2203-vintage-reissue-head?pid=1007097)
- [Mesa Dual Rectifier](https://www.gibson.com/products/mesa-boogie-dual-rectifier-head-black-taurus)
- [Two-Rock Classic Reverb Signature](https://www.two-rock.com/amps/classic-reverb-signature/)
- [Ibanez TS9 Tube Screamer](https://www.ibanez.com/usa/products/detail/ts9_99.html)
- [Pro Co RAT2 제조사 설명서](https://c3.zzounds.com/media/RAT2_Sheet-ce9684eff457b7bf6520f17e649c740b.pdf)
