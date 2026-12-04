# VOLT Guitar FX 0.1.0 — 검증 기록

확인일: 2026-12-04. 목표 플랫폼은 macOS이며, 이번 작업에서 직접 실행한 환경은 Linux x86_64입니다.

## 결과 요약

| 항목 | 결과 | 범위 |
|---|---|---|
| C++ 전체 빌드 | 통과 | JUCE 8.0.17-security + GCC 14.2 + CMake 4.5.1, Release |
| 네이티브 VST3 생성 | 통과 | Linux x86_64 `.vst3` 번들 및 모듈 정보 생성 |
| 네이티브 단독 앱 생성 | 통과 | Linux x86_64 실행 파일 링크; 실제 오디오 장치 재생은 미실행 |
| DSP 회귀 검사 | 52개 검사 통과 | 44.1/48/96/192kHz, 모노·스테레오, 프리셋, 지연, tail, 비정상 입력 |
| 메모리/UB 검사 | 통과 | DSP 검사를 AddressSanitizer·UndefinedBehaviorSanitizer로 실행 |
| 실시간 메모리 할당 | 0회 관찰 | 테스트가 감시하는 `process()` 및 `setParameters()`의 C++ new/new[] 호출 |
| Processor·UI 통합 검사 | 통과 | 5개 섹션: 호스트 파라미터, 라우팅, state, preset, UI attachment |
| 실제 UI 렌더링 | 확인 | JUCE offscreen 렌더, 1180×760 및 944×608; 컨트롤 경계·시각 검수 |
| pluginval | 통과 | 공식 pluginval 1.0.4, strictness 5, Linux VST3, GUI 검사 제외 |
| macOS 스크립트 | 문법 검사 통과 | build/install/validate/Build-and-Install의 `bash -n` |
| macOS Universal 빌드 | 미실행 | arm64+x86_64 빌드 설정과 스크립트를 제공함 |
| macOS AU `auval` | 미실행 | Mac에서 빌드·설치 후 실행할 검증 스크립트를 제공함 |
| 실제 Mac DAW·인터페이스 | 미실행 | Logic Pro, GarageBand, VST3 DAW 및 실제 기타 입력의 현장 확인은 남아 있음 |
| Apple Developer ID·공증 | 미적용 | 빌드 스크립트는 로컬 ad-hoc 서명 사용 |

Linux에서 만든 바이너리를 macOS 바이너리로 제공하지 않습니다. 전달 ZIP에는 프로젝트 소스와 도구, 문서, 예제가 있으며 Mac에서 실행 파일을 생성해야 합니다.

## DSP에서 확인한 동작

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

## 호스트·사용자 상태 검증

22개 파라미터와 7개 프로그램을 확인하고, 선택한 factory program에서 값을 바꾸면 UI가 Custom으로 표시되면서 호스트의 마지막 factory index를 유지하는지 검사했습니다. 마지막 factory index와 현재 톤 라벨은 별도로 저장합니다.

Binary state와 `.volt` 사용자 프리셋 모두 저장·복원 후 전 파라미터를 비교했습니다. 소수점 구분이 쉼표인 C++ locale에서도 복원이 동작합니다. 잘못된 XML, 누락·중복 파라미터, NaN/Infinity, 범위 초과, 부적절한 모델 인덱스는 거부하고 기존 설정을 유지합니다.

네이티브 UI에서는 14개 연속 조절부, 6개 스위치, 2개 모델 선택의 양방향 연결을 확인했습니다. 즉 UI 조작은 실제 오디오 파라미터를 바꾸고, 호스트 쪽 값 변경도 UI에 반영됩니다.

## VST3 검사

공식 [Tracktion/pluginval v1.0.4](https://github.com/Tracktion/pluginval/releases/tag/v1.0.4)의 Linux 실행 파일을 사용했습니다. 기본 strictness 5에서 플러그인 검색·생성, 프로그램, 상태, 오디오 처리, 자동화 및 버스 구성을 검사했습니다. 기본 오디오 조합은 44.1/48/96kHz와 64/128/256/512/1024샘플입니다.

이 환경은 네이티브 GUI 소켓을 제공하지 않아 `--skip-gui-tests`를 사용했습니다. UI는 별도의 offscreen 통합 검사로 확인했습니다. pluginval 로그에 `auval` 섹션 이름이 출력되어도 **Linux VST3 검사에서 macOS AU 검증을 실행했다는 의미가 아닙니다.** 독립 Steinberg validator 실행 파일도 지정하지 않아 해당 추가 검사는 수행하지 않았습니다.

## 재현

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

자동 빌드 설정도 같은 테스트를 실행하도록 구성했으나, 이 전달 시점에 GitHub Actions를 실행하거나 원격 저장소에 게시한 것은 아닙니다.

## 소리의 범위

이 엔진은 알고리즘 기반 기타 이펙터입니다. 측정 IR, 학습된 앰프 모델, 특정 실물 장비와의 일치도 검증은 포함하지 않습니다. 제공된 WAV는 합성 plucked-string 신호이며 실제 연주·픽업·오디오 인터페이스 조건에서의 음질 평가를 대신하지 않습니다.

상세 원시 출력은 `test-logs/`에 보관했습니다. UI PNG는 최초 소스 ZIP에 포함되어 있으며 Git 저장소에서는 생성 파일을 제외했습니다. `volt_plugin_tests`에 절대 출력 폴더 경로를 인수로 전달하면 실제 UI 그림을 다시 생성할 수 있습니다.
