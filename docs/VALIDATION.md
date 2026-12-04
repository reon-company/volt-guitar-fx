# VOLT Guitar FX — 버전별 검증 기록

## v0.3.0 — 순서를 바꾸는 3페달 체인

확인일: 2026-12-04. 아래 개발 검증을 마쳤으며, 이 버전의 macOS Universal 빌드 결과는 해당 소스 커밋의 Actions 실행 후 기록합니다. 이전 버전의 native 결과와 구분합니다.

- DSP **472개 검사 통과**: 44.1/48/96/192kHz에서 6가지 순서 × 8개 On/Off 조합, 독립 Level, 꺼진 페달의 설정·위치 무영향, 순서 변경, 극단 설정, reset, 32샘플 지연과 무할당.
- 튜너 **134개 검사 통과**. 튜너 구현과 모노 입력→스테레오 출력 경로를 유지합니다.
- 이전 v0.2.0의 기존 24개 기본값과 7개 프리셋 값을 보존했습니다. 별도 컴파일한 이전 헤더와 새 엔진에서 4개 샘플레이트 × 17개 시나리오의 **1,118,464개 float 샘플이 비트 단위로 일치**했습니다. 추가 Centaur·RAT OFF 및 기본 순서에서의 비교입니다.
- 각 채널에 순서별 독립 페달 상태를 유지하며, 선택된 연결 순서로 직접 교차 전환합니다. 순서 인덱스가 멀어도 중간 번호의 연결 순서를 거치지 않습니다.
- 상태는 schema 3 / 33개 파라미터입니다. schema 1의 22개와 schema 2의 24개 상태를 받아 새 9개 값을 기본값으로 추가합니다. 기존 자동화 ID·순서·version hint를 유지합니다.
- 기존 7개 프리셋과 기본 index 1을 유지하고 TS9 + Centaur, TS9 + Centaur + RAT를 추가했습니다. 총 9개입니다.

## v0.2.0 — 독립 앱, 튜너, 앰프·페달 모델

확인일: 2026-12-04. **[GitHub Actions 빌드 #4](https://github.com/reon-company/volt-guitar-fx/actions/runs/47339248863)가 성공했습니다.** Apple Silicon macOS 15.8.2에서 VST3·AU·독립 앱을 Universal로 빌드하고, 테스트·사용자 폴더 설치·서명 검사·Apple AU 검증을 모두 통과했습니다.

- 바이너리 소스 커밋: `b3a0f671e24f19d6cc60d06f214c4f309bd438c7`.
- 환경: macOS 15.8.2 arm64, Xcode 16.4, AppleClang 17.0.0.17000013.
- 세 번들 모두 버전 **0.2.0**, CPU 코드 **arm64 + x86_64**. macOS 배포 대상은 11.0입니다.
- [macOS CTest 원문](test-logs/macos-v0.2.0-ctest.txt), [AU 검증 원문](test-logs/macos-v0.2.0-auval.txt), [배포 파일 검증·해시](test-logs/macos-v0.2.0-artifacts.json).

### 결과

| 항목 | 결과와 실제 확인 범위 |
|---|---|
| macOS Universal 빌드 | VST3·AU·Standalone 생성 및 두 CPU slice 확인 |
| DSP 회귀 검사 | **108개 통과**; 새 3×3 페달·앰프 조합, bypass, boost, 배음·입력 강약 반응, 극단 자동화 포함 |
| 튜너 검사 | **134개 통과**; 44.1/48/96kHz, 기타 음역, detune, 배음 신호, 무음·잡음, worker·timeout·reset |
| Processor·UI 통합 검사 | **7개 섹션 / 2,154 assertions 통과**; 모노 라우팅, 자동화, 상태·프리셋, schema migration, UI attachment |
| CTest 전체 | 3개 suite 모두 성공, 실패 0 |
| 실시간 할당 | DSP process/setParameters 및 tuner pushMono에서 감시한 C++ new/new[] 0회 |
| 코드 서명 | 세 번들과 앱 전용 패키지의 ad-hoc 서명 검증 통과 |
| 설치 | 빌드용 Mac 계정의 VST3·Components·Applications 폴더에 설치 완료 |
| Apple AU 검증 | `auval -v aufx Vgfx Volt`: **AU VALIDATION SUCCEEDED** |
| 화면 렌더링 | macOS에서 1180×760, 944×608 PNG 생성; 새 3개 페달 노브·모델 선택과 전체 배치 육안 확인 |
| ZIP 무결성 | GitHub artifact SHA-256 일치, 내부 ZIP CRC 검사, 번들 버전·실행 권한·마이크 권한 항목 확인 |
| 두 패키지의 앱 | 독립 앱 ZIP과 전체 ZIP의 앱 실행 파일 SHA-256이 동일 |
| Linux 개발 검사 | DSP·튜너 CTest 통과, StandaloneApp·Editor·Processor·통합 검사 소스 구문 검사 통과 |

### 전달 파일

| 파일 | 크기 | SHA-256 |
|---|---:|---|
| `VOLT_Guitar_FX_App_macOS_Universal_v0.2.0.zip` | 7,542,794 bytes | `55cd96ba19f3c190cb0df06d5d12b6760b2e7999f3f58f09559856c9c53cf412` |
| `VOLT_Guitar_FX_macOS_Universal_v0.2.0.zip` | 20,429,191 bytes | `b8d410c6b1aa45d5bb1d85d67fd6ea5abac7b2c60226498265ae25dd00ffc399` |

전달 파일은 Actions가 만든 ZIP의 내용을 바꾸지 않고 버전이 보이도록 파일명만 변경했습니다. 앱 전용 ZIP에는 `.app`과 한국어 사용 안내가 있으며, 전체 ZIP에는 앱·VST3·AU와 사용자 폴더 설치 스크립트가 있습니다.

### 새 동작의 검증 범위

독립 앱은 한 입력 채널을 양쪽 출력에 전달합니다. Processor 통합 검사에서 standalone 기본 mono→stereo bus와 한 입력의 좌우 실제 출력 동작을 확인했습니다. 튜너는 이펙트 전에 입력을 받아 모니터링을 꺼도 분석하는 별도 callback 경로에 연결했습니다. 입력/출력 장치 선택, 모니터링 start/stop, callback 종료 수명은 코드 검토로 확인했습니다. 실제 외장 오디오 인터페이스로 연주하거나 독립 앱 창에서 장치를 조작한 실기기 검사는 수행하지 않았습니다.

튜너의 주파수 정확도 검사는 합성 시험 신호에서 수행했습니다. 44.1/48/96kHz의 표준 기타 6현, low B, drop D, 높은 E, detune 및 배음 신호에서 검사 기준을 통과했습니다. 실제 기타·오디오 인터페이스의 모든 입력 조건에서 같은 정확도를 보장하는 측정은 아닙니다.

새 앰프·페달은 자체 알고리즘으로 구현한 음색입니다. 9개 조합의 36쌍 출력 차이, Centaur 저게인 부스트, 앰프 앞 Level에 따른 포화 증가, RAT의 더 강한 고조파, 앰프별 압축 정도 차이를 합성 신호로 확인했습니다. 실제 JCM800, Dual Rectifier, Classic Reverb, TS9, Centaur, RAT와의 측정 일치도 검사는 수행하지 않았습니다.

호스트 상태는 schema 2와 24개 파라미터로 저장합니다. 고정된 schema 1 fixture의 기존 22개 항목을 검증한 뒤 TS9 Style과 Level 0 dB를 추가하는 binary state·`.volt` migration 검사를 통과했습니다. 기존 ID·순서·AU version hint를 보존하고 추가 두 항목에는 새 version hint를 사용합니다. 알고리즘 변경으로 이전 버전과 음색은 달라질 수 있습니다.

Apple Silicon에서 테스트와 AU를 실행했습니다. Intel 코드는 크로스 컴파일 후 slice를 확인했으며 별도 Intel Mac이나 macOS 11 실기기에서 실행한 결과는 아닙니다. 사용자 개인 Mac에 원격 설치한 상태도 아닙니다. Apple Developer ID 서명·공증은 적용하지 않았습니다.

## v0.1.0 — 이전 빌드 기록

확인일: 2026-12-04. Linux x86_64에서 개발 검증을 수행했고, GitHub Actions의 macOS 15.8.2 Apple Silicon 환경에서 Universal 빌드, 설치, Apple AU 검증을 모두 통과했습니다.

### 결과 요약

| 항목 | 결과 | 범위 |
|---|---|---|
| Linux C++ 전체 빌드 | 통과 | JUCE 8.0.17-security + GCC 14.2 + CMake 4.5.1, Release |
| 네이티브 VST3 생성 | 통과 | Linux x86_64 `.vst3` 번들 및 모듈 정보 생성 |
| 네이티브 단독 앱 생성 | 통과 | Linux x86_64 실행 파일 링크; 실제 오디오 장치 재생은 미실행 |
| DSP 회귀 검사 | 52개 검사 통과 | 44.1/48/96/192kHz, 모노·스테레오, 프리셋, 지연, tail, 비정상 입력 |
| 메모리/UB 검사 | 통과 | DSP 검사를 AddressSanitizer·UndefinedBehaviorSanitizer로 실행 |
| 실시간 메모리 할당 | 0회 관찰 | 테스트가 감시하는 `process()` 및 `setParameters()`의 C++ new/new[] 호출 |
| Processor·UI 통합 검사 | 통과 | 5개 섹션: 호스트 파라미터, 라우팅, state, preset, UI attachment |
| 실제 UI 렌더링 | 확인 | JUCE offscreen 렌더, 1180×760 및 944×608; 컨트롤 경계·시각 검수 |
| pluginval | 통과 | 공식 pluginval 1.0.4, strictness 5, Linux VST3, GUI 검사 제외 |
| macOS 스크립트 | 문법 검사 통과 | build/install/validate/Build-and-Install의 `bash -n` |
| macOS Universal 빌드 | 통과 | AppleClang 17 / Xcode 16.4, arm64+x86_64, VST3·AU·Standalone |
| macOS CTest | 통과 | DSP 52개 검사, Processor·UI 5개 섹션 / 1,386 assertions, 실패 0 |
| macOS 서명·아키텍처 검사 | 통과 | 세 번들의 ad-hoc 서명 검증과 두 CPU slice 확인 |
| macOS 사용자 폴더 설치 | 통과 | Actions runner 계정의 VST3·Components·Applications에 실제 설치 |
| macOS AU `auval` | 통과 | `auval -v aufx Vgfx Volt`, AU VALIDATION SUCCEEDED |
| 실제 Mac DAW·인터페이스 | 미실행 | Logic Pro, GarageBand, VST3 DAW 및 실제 기타 입력의 현장 확인은 남아 있음 |
| Apple Developer ID·공증 | 미적용 | 빌드 스크립트는 로컬 ad-hoc 서명 사용 |

소스는 GitHub 저장소에 보관합니다. 완성된 macOS 배포 ZIP은 macOS runner가 생성하며, VST3·AU·Standalone과 사용자 계정 설치 스크립트를 포함합니다. 사용자 개인 Mac의 DAW나 오디오 인터페이스에서 실행했다는 의미는 아닙니다.

### macOS 빌드 근거

- 성공한 실행: [GitHub Actions #3](https://github.com/reon-company/volt-guitar-fx/actions/runs/47331204358)
- 바이너리 빌드 커밋: `099e7718b8f89649f7c0ebcfa6697894ddbfe4b8`
- 환경: macOS 15.8.2 / Apple Silicon, Xcode 16.4, AppleClang 17.0.0.17000013.
- 출력: VST3, AU, Standalone 세 번들 모두 `arm64`와 `x86_64` 포함. macOS deployment target은 11.0.
- 설치: runner의 사용자 VST3·Components·Applications 폴더에 `Install.command`로 실제 설치했습니다. 설치 후 현재 사용자의 AU 등록 프로세스를 갱신하고 검색 완료 후 검증합니다.
- 검증 원문: [Apple AU 검사](test-logs/macos-auval.txt), [macOS CTest](test-logs/macos-ctest.txt).
- 배포 ZIP 크기: 20,402,201 bytes. SHA-256: `ac0d94aa956299e43cd47b45b8ce24e55219a4d11a3fdbf9bb09bea286ff37d8`.

Apple Silicon에서 AU를 실제 실행했고 Intel용 코드는 크로스 컴파일한 뒤 Universal slice 존재를 검증했습니다. 별도 Intel Mac 실기기 실행이나 macOS 11에서의 실행을 확인한 것은 아닙니다. 또한 이 테스트는 다운로드 파일에 대한 Apple 공증/Gatekeeper 승인, Logic Pro 등의 실제 DAW 세션 및 외장 오디오 인터페이스 연주 검사를 포함하지 않습니다.

### DSP에서 확인한 동작

- 44.1/48/96/192kHz에서 모노·스테레오 bypass가 보고된 32샘플 지연 후 입력과 정확히 일치합니다.
- 512샘플 블록과 37샘플 블록으로 나누어 처리해도 같은 입력·설정에서 출력이 sample-exact하게 같습니다.
- reset은 딜레이·리버브를 포함한 이전 오디오 상태를 제거합니다.
- 7개 프리셋이 지원 샘플레이트에서 유한한 비영 출력값을 만듭니다.
- 노이즈 게이트는 테스트 임계값 이하 신호를 억제하며 감쇠 미터가 반영됩니다.
- 캐비닛의 고역 감쇠, 딜레이 반복음, 리버브 잔향 및 스테레오 차이가 실제 출력에 나타납니다.
- NaN·Infinity 입력과 파라미터 범위 초과 이후에도 엔진이 유한한 출력으로 복구됩니다.
- 스무딩된 bypass 전환이 모든 지원 샘플레이트에서 정확한 unity 상태에 도달합니다.

48kHz 스테레오 5초 신호 처리 시간은 해당 Linux 테스트 환경에서 약 0.25초였습니다. Mac 실시간 성능이나 오디오 인터페이스 왕복 지연을 측정한 값은 아닙니다.

Sanitizer 실행에서는 `ASAN_OPTIONS=detect_leaks=0`을 사용했습니다. 환경의 LeakSanitizer/ptrace 제약 때문에 별도 leak 검사는 제외했고, 메모리 경계 및 undefined behavior 검사 통과를 기록합니다.

### 호스트·사용자 상태 검증

22개 파라미터와 7개 프로그램을 확인하고, 선택한 factory program에서 값을 바꾸면 UI가 Custom으로 표시되면서 호스트의 마지막 factory index를 유지하는지 검사했습니다. 마지막 factory index와 현재 톤 라벨은 별도로 저장합니다.

Binary state와 `.volt` 사용자 프리셋 모두 저장·복원 후 전 파라미터를 비교했습니다. 소수점 구분이 쉼표인 C++ locale에서도 복원이 동작합니다. 잘못된 XML, 누락·중복 파라미터, NaN/Infinity, 범위 초과, 부적절한 모델 인덱스는 거부하고 기존 설정을 유지합니다.

네이티브 UI에서는 14개 연속 조절부, 6개 스위치, 2개 모델 선택의 양방향 연결을 확인했습니다. 즉 UI 조작은 실제 오디오 파라미터를 바꾸고, 호스트 쪽 값 변경도 UI에 반영됩니다.

### VST3 검사

공식 [Tracktion/pluginval v1.0.4](https://github.com/Tracktion/pluginval/releases/tag/v1.0.4)의 Linux 실행 파일을 사용했습니다. 기본 strictness 5에서 플러그인 검색·생성, 프로그램, 상태, 오디오 처리, 자동화 및 버스 구성을 검사했습니다. 기본 오디오 조합은 44.1/48/96kHz와 64/128/256/512/1024샘플입니다.

이 환경은 네이티브 GUI 소켓을 제공하지 않아 `--skip-gui-tests`를 사용했습니다. UI는 별도의 offscreen 통합 검사로 확인했습니다. pluginval 로그에 `auval` 섹션 이름이 출력되어도 **Linux VST3 검사에서 macOS AU 검증을 실행했다는 의미가 아닙니다.** 독립 Steinberg validator 실행 파일도 지정하지 않아 해당 추가 검사는 수행하지 않았습니다.

### 재현

의존성 없는 DSP 검사:

```bash
cmake -S . -B build/dsp -DVOLT_BUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/dsp --parallel 2
ctest --test-dir build/dsp --output-on-failure
```

Mac에서 소스·통합 검사·VST3·AU·앱을 함께 빌드:

```bash
VOLT_INTEGRATION_TESTS=ON bash scripts/build-macos.command
bash scripts/install-macos.command
bash scripts/validate-macos.command
```

GitHub Actions에서 실제로 같은 빌드와 테스트를 실행합니다. 워크플로와 실행 기록은 [저장소 Actions](https://github.com/reon-company/volt-guitar-fx/actions/workflows/build-macos.yml)에서 확인할 수 있습니다.

### 소리의 범위

이 엔진은 알고리즘 기반 기타 이펙터입니다. 측정 IR, 학습된 앰프 모델, 특정 실물 장비와의 일치도 검증은 포함하지 않습니다. 제공된 WAV는 합성 plucked-string 신호이며 실제 연주·픽업·오디오 인터페이스 조건에서의 음질 평가를 대신하지 않습니다.

상세 원시 출력은 `test-logs/`에 보관했습니다. UI PNG는 최초 소스 ZIP에 포함되어 있으며 Git 저장소에서는 생성 파일을 제외했습니다. `volt_plugin_tests`에 절대 출력 폴더 경로를 인수로 전달하면 실제 UI 그림을 다시 생성할 수 있습니다.
