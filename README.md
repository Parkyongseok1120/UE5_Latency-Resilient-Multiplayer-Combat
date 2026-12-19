# UE5_Latency-Resilient-Multiplayer-Combat
서버 권위(Server Authority)를 기반으로 멀티플레이 전투 시스템을 구현하고, 네트워크 지연 환경에서 Prediction, Reconciliation, Lag Compensation 등을 적용해 입력 반응성과 타격 판정이 어떻게 달라지는지 직접 테스트하고 비교하는 프로젝트.

## 현재 상태 (2026-12-15)

| 영역 | 상태 |
|---|---|
| 서버 권위 전투 | 완료. 체력·방어구·탄약·명중·점수·리스폰을 서버가 확정한다 |
| 서버 리와인드 Lag Compensation | 완료. 시각 동기화, 위치 이력, 과거 캡슐 판정, 발사 요청 검증 |
| 실시간 실험 HUD | 완료. 지연 0~1,000ms, 표적·거리·반복 조절, 자동 실험과 통계 |
| 프런트엔드 | 메인 메뉴(호스트/참가/설정/종료), Esc 게임 메뉴, 마우스 감도 설정 |
| 캐릭터·셰이딩 | Aemeath 플레이어 캐릭터, `TrueSyncShading` 플러그인 기반 카툰 셰이딩 |
| 공격 Prediction / Reconciliation | 미적용. 로컬 예측은 카메라 셰이크와 단발/연사 전환에만 있다 |

엔진은 **UE 5.8**이다. 정량 결과는 [측정 결과](#측정-결과)에 있다.

## 실행

### 메뉴로 실행

`GameDefaultMap`은 `/Game/Level/L_FrontEnd`다. 메인 메뉴에서 **호스트**를 누르면 `HostMap`(`/ShooterMaps/Maps/L_Expanse`, Lyra 예제 맵)을 리슨 서버로 열고, **참가**에서 `host` 또는 `host:port`를 입력해 접속한다. 호스트 맵과 기본 접속 주소는 `Config/DefaultGame.ini`의 `[/Script/Latency_MultiCombat.CombatSessionSettings]`에서 바꾼다.

### 에디터 PIE

에디터 시작 맵과 Dedicated Server 기본 맵은 `/Game/Level/FPSBaseline`이다. 플레이 설정에서 Net Mode를 `Play As Client`, Number of Players를 2 이상으로 두면 Dedicated Server 기준으로 플레이한다. `Saved/Config`의 개인 설정이 프로젝트 기본값보다 우선하므로, 두 창 제목이 모두 `NetMode: Standalone`이면 Multiplayer Options에서 Net Mode를 다시 지정한다.

### 독립 서버 + 클라이언트 2개

```powershell
.\Tools\Start-FPSBaseline.ps1 -LatencyMs 100 -ShowWindows
```

`UnrealEditor.exe -server`로 Dedicated Server 프로세스 1개와 클라이언트 창 2개를 띄운다. 두 클라이언트를 닫으면 서버도 종료된다. `-EngineRoot`(기본 `C:\Program Files\Epic Games\UE_5.8`)와 `-Port`(기본 18777)를 바꿀 수 있다. 배포용 Server 바이너리 패키징은 범위에 포함하지 않는다.

`-LatencyMs`는 양쪽 프로세스의 **송신 패킷당 추가 지연**이다. `-LatencyMs 100`이면 서버→클라이언트와 클라이언트→서버에 각각 100ms가 붙어 왕복 지연이 약 200ms 늘어난다. 패킷 손실과 지연 편차는 0으로 고정한다. 기준은 [Epic Games 네트워크 에뮬레이션 문서](https://dev.epicgames.com/documentation/ko-kr/unreal-engine/using-network-emulation-in-unreal-engine)와 `FPacketSimulationSettings`다.

## 조작

| 키 | 동작 |
|---|---|
| WASD / 마우스 / Space | 이동 / 시점 / 점프 |
| 좌클릭 / 우클릭 | 발사 / ADS |
| R / B | 재장전 / 단발·연사 전환 |
| Esc | 게임 메뉴 (설정, 메인 메뉴로, 종료) |
| Tab | 실시간 실험 지표 패널 열기·닫기 |
| 1 | 실험 조작용 커서 열기·닫기 |
| F6 / F7 / F8 | 리와인드 켜기·끄기 / 지연 순환 / 현재 조건 통계 초기화 |

기본 무기는 피해 25, 초당 8발, 탄창 30발·예비 330발, 재장전 2초다. 같은 팀 피해는 꺼져 있고, 사망 후 3초 뒤 리스폰한다.

## 게임플레이와 서버 판정

1. **발사한 클라이언트**: `WeaponFireComponent::ServerFire(FCombatShotCommand)`로 발사 번호, 생명 ID, 서버 시계로 환산한 발사 시각, 조준 방향만 보낸다. 피해량·발사 위치·명중 대상은 보내지 않는다. 카메라 셰이크만 즉시 재생한다.
2. **서버**: 발사 속도·탄약·재장전·사망·경기 종료 상태와 발사 시각 범위(`TooOld`, `Future`, `OutOfOrderTime` 등)를 검사한다. 리와인드가 켜져 있으면 발사 시각의 사수 시점과 표적 캡슐 이력으로 hitscan을 수행하고, 엄폐물은 현재 서버 월드로 막는다. 꺼져 있으면 현재 월드 trace를 쓴다. 탄 퍼짐은 서버가 처리한 발사 순서를 시드로 정한다.
3. **모든 클라이언트**: 판정 결과와 HP·탄약·점수 복제를 받아 피격 테두리, HP 50 이하 글리치, 사망 래그돌, 리스폰을 표현한다.

HP·방어구·사망은 PlayerState의 `HealthComponent`, K/D·팀은 PlayerState, 팀 점수는 GameState가 관리한다. 탄약은 무기 액터의 `WeaponAmmoComponent`가 관리하고 소유 클라이언트에만 복제한다.

### Lag Compensation

| 구성 요소 | 역할 |
|---|---|
| `CombatTimeSyncComponent` | 1초마다 RTT/2로 서버 시계 오프셋을 추정한다. 0.5초를 넘는 프레임 히치 중의 표본은 버린다 |
| `RewindHistoryComponent` | 서버에서 60Hz로 위치·시점·속도·캡슐·생명 ID·팀·생존 여부를 링 버퍼에 기록하고 보간해 꺼낸다 |
| `WeaponHitValidationComponent` | 발사선과 과거 캡슐의 교차를 해석적으로 계산한다. 캐릭터를 실제로 옮기지 않는다 |

설정은 `/Game/Data/DA_CombatNetwork`에서 조정한다(최대 되감기 0.75초, 기록 간격 1/60초, 미래 허용 0.05초 등). 현재 범위는 직립 캡슐이며, 본 단위 히트박스와 과거 동적 엄폐물 복원은 포함하지 않는다.

## 실시간 실험 HUD

오른쪽 HUD는 평소 간단한 상태만 보이고, `Tab`을 누르면 상세 패널이 나온다. RTT·FPS·프레임 시간·사격 응답·발사 경과·표적 되감기 시간의 현재/평균/최소/최대와 그래프를 보여 준다. 조건은 서버가 승인해 세션 전체에 적용하고, 통계는 각 창의 로컬 플레이어 기준으로 새로 집계한다.

| 조건 | 범위 |
|---|---|
| 추가 지연 | 편도 0~1,000ms, 50ms 단위 (편도 500ms면 왕복 약 1,000ms 추가) |
| 실험 종류 | 기준 실험 / 리와인드 비교(켜기·끄기 한 쌍) |
| 표적·거리 | 정지 / 이동, 5~30m |
| 발사·반복 | 구간당 1~60발, 모드당 1~5회 |
| 의도적 빗맞힘 | 기본 꺼짐. 켜면 리와인드 비교에서 매 4번째 발사만 표적 위 3m를 조준 |

## 측정 결과

2026-12-15에 아래 [재현 방법](#재현-방법)으로 다시 측정했다. 같은 PC에서 Dedicated Server 1개와 클라이언트 2개를 NullRHI로 실행했고, 클라이언트는 60fps로 제한했다(UE 5.8, Development Editor 빌드). 괄호 안은 중간발표 때 값(UE 5.7, 기준 실험 2026-10-10, 리와인드 실험 2026-10-22)이다.

### 기준 실험: 서버 승인을 기다리는 사격 응답

18m 정지 표적, 리와인드 없음. 5조건 × 3회 × 24발 = 360발. 사격 응답은 코드가 기록한 발사 요청부터 응답 이벤트까지이며, 물리 입력부터 화면 픽셀까지의 시간이 아니다.

| 편도 추가 지연 | 추가 RTT | 명중 / 발사 | 사격 응답 평균 (ms) | 사격 응답 P95 (ms) | HP 반영 평균 / P95 (ms) |
|---:|---:|---:|---:|---:|---:|
| 0 | 0 | 60 / 72 | 18.3 (16.6) | 33.1 (16.6) | 18.4 / 33.3 |
| 50 | 100 | 60 / 72 | 140.5 (133.7) | 149.8 (149.9) | 140.6 / 150.5 |
| 100 | 200 | 60 / 72 | 238.7 (231.2) | 249.9 (249.9) | 239.5 / 250.4 |
| 150 | 300 | 60 / 72 | 335.7 (330.9) | 349.8 (350.0) | 335.3 / 350.4 |
| 200 | 400 | 60 / 72 | 440.5 (433.0) | 449.8 (449.9) | 440.1 / 450.1 |

- 왕복 지연이 그대로 사격 응답에 더해진다는 결론은 같다. 평균은 조건마다 5~8ms 늘었고 P95는 0ms 조건을 빼면 같다. 60fps에서 한 프레임이 16.7ms라, 응답이 다음 프레임으로 넘어간 표본이 조금 늘어난 정도의 차이다.
- 명중 수가 모든 조건에서 60/72로 같아진 것은 탄 퍼짐 시드를 서버 발사 순서로 고정했기 때문이다(10/23 리와인드 구현 때 도입). 중간발표 기준 실험(10/10)은 무작위 퍼짐이라 조건마다 43~54발로 달랐다. 명중률은 지연의 효과가 아니므로 결론에 쓰지 않는다.

### 리와인드 비교: 이동 표적의 예상 명중 복원

18m 앞 표적이 좌우 진폭 240cm, 주기 2.4초 사인 경로로 움직인다. 5조건 × 켜기·끄기 × 24발 = 240발. 조건마다 18발은 표시된 캡슐을 겨냥한 "예상 명중", 6발(매 4번째)은 위로 빗맞히는 발사다. 복원율 = 실제 명중 / 예상 명중.

| 편도 추가 지연 | 끄기 복원 | 켜기 복원 | 끄기 응답 P95 (ms) | 켜기 응답 P95 (ms) | 켜기 관측 RTT 평균 (ms) |
|---:|---:|---:|---:|---:|---:|
| 0 | 18/18 (18) | 17/18 (17) | 16.5 | 32.9 | 1.4 |
| 50 | 6/18 (6) | 18/18 (18) | 149.8 | 149.9 | 118.1 |
| 100 | 3/18 (3) | 15/18 (17) | 249.8 | 249.8 | 218.8 |
| 150 | 3/18 (2) | 18/18 (18) | 349.8 | 349.9 | 322.2 |
| 200 | 2/18 (2) | 17/18 (18) | 449.8 | 449.9 | 420.8 |
| **합계** | **32/90 = 35.6%** (31/90 = 34.4%) | **85/90 = 94.4%** (88/90 = 97.8%) | | | |

- 리와인드를 켜면 예상 명중 복원율이 **35.6%에서 94.4%로 58.9%p** 오른다(중간발표 +63.3%p).
- 의도적 빗맞힘의 오명중은 두 모드 모두 0/30, 서버가 거절한 요청은 0/240이다.
- 켜기에서 빠진 5발 중 **0ms·100ms의 13번 발사는 중간발표 때와 같은 발사**다. 탄 퍼짐 시드가 같고, 표적이 방향을 바꾸는 끝 지점(Y ≈ 205~230cm) 근처라 경계에서 재현되는 누락으로 보인다. 나머지 3발(100ms의 3·10번, 200ms의 14번)은 표적이 빠르게(550~625cm/s) 움직일 때 나왔고 이번에 새로 생겼다. 조건당 1회라 2~3발 차이는 표본 변동 범위로 보며, 개별 원인은 아직 확정하지 않았다.
- 손실·지터가 있는 실제 인터넷 환경, 비대칭 지연, 다인원 조건은 측정 범위에 포함하지 않는다.

원시 자료는 Git에서 제외되는 `Saved/` 아래에 남는다.

- 기준 실험: `Saved/FPSBaseline/Measurements/20261215-231151-617/` (`RawSamples.csv`, `Runs.csv`, `Summary.csv`)
- 리와인드 비교: `Saved/FPSBaseline/RewindMeasurements/20261215-232710-858/` (같은 구성)
- 실행별 서버·클라이언트 로그: `Saved/FPSBaseline/<시각>-<지연>ms-<종류>/`

## 재현 방법

```powershell
# 기준 실험: 5조건 × 3회 × 24발 = 360발 (약 15분)
.\Tools\Measure-FPSBaseline.ps1

# 리와인드 비교: 5조건 × 켜기·끄기 × 24발 = 240발 (약 9분)
.\Tools\Measure-Rewind.ps1

# 단일 조건 기능 테스트: 양쪽 클라이언트가 HP 감소·사망·점수·리스폰을 모두 관찰해야 PASS
.\Tools\Start-FPSBaseline.ps1 -LatencyMs 100 -SmokeTest

# 화면 캡처와 GPU 시간 기록, 리와인드 끄기 비교
.\Tools\Start-FPSBaseline.ps1 -RewindBenchmark -LatencyMs 100 -CaptureFrames
.\Tools\Start-FPSBaseline.ps1 -RewindBenchmark -LatencyMs 100 -DisableLagCompensation
```

테스트용 자동 조작은 Development 빌드에서 `-FPSBaselineSmoke`, `-FPSBaselineBenchmark`, `-FPSRewindBenchmark`를 지정했을 때만 실행한다. 헤드리스 계측은 렌더링과 물리 입력 지연을 측정하지 않는다.

## 자동화 테스트

`LatencyCombat` 아래 52개 테스트가 있고, 2026-12-15 UE 5.8 Development Editor에서 모두 성공했다. 49개는 NullRHI 헤드리스 실행으로, 화면을 캡처하는 3개(`FrontEnd.RenderedMenuFlow`, `FrontEnd.RenderedOptions`, `Presentation.RenderedLocomotion`)는 `-game` 렌더링 실행으로 검증했다.

| 분류 | 개수 | 내용 |
|---|---:|---|
| Rewind | 9 | 이력 경계·보간, 캡슐 교차, 신뢰할 수 없는 요청, 이동 표적 켜기·끄기, 리스폰·접속 종료, 히치 후 시각 동기화 |
| Animation / Presentation | 10 | Aemeath 이동·라이플·래그돌, 조준과 보조 손 IK, 복제된 시선 각도 |
| Experiment | 7 | 조건 경계, HUD·키 조작, 시나리오 반복·취소·복구, 의도적 빗맞힘 |
| FrontEnd / Input | 9 | 메뉴 흐름, 세션 주소, 설정 화면, 마우스 감도 |
| Baseline | 5 | 체력 권한, 발사·재장전, 동시 리스폰, 엄폐·아군 피해, 초기 팀 스폰 |
| UI / Structure / 기타 | 12 | ViewModel 바인딩, 데이터 에셋, 무기 소유, 피드백, 계측 상관관계 |

```powershell
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' "$PWD\Latency_MultiCombat.uproject" -unattended -nullrhi -nosplash -NoSound '-ExecCmds=Automation RunTests LatencyCombat' '-TestExit=Automation Test Queue Empty'

# 렌더링 테스트는 -game으로 하나씩 실행한다. 캡처는 Saved/CombatPresentation/ 아래에 남는다.
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' "$PWD\Latency_MultiCombat.uproject" -game -windowed -ResX=1600 -ResY=900 '-ExecCmds=Automation RunTests LatencyCombat.FrontEnd.RenderedMenuFlow;Quit' '-TestExit=Automation Test Queue Empty'
```

## 소스 구조

| 위치 | 내용 |
|---|---|
| `Source/Latency_MultiCombat` | 런타임 모듈. Character는 이동과 Pawn 생명주기, 무기는 별도 `CombatWeapon` 액터이고 발사·판정·탄약·표현을 각 컴포넌트가 맡는다. 입력은 Enhanced Input과 입력 데이터 에셋으로 관리한다 |
| `Source/Latency_MultiCombat/.../UI` | CommonUI + MVVM. `CombatUIManagerSubsystem`이 화면 스택을, ViewModel이 경기·플레이어·실험·계측·메뉴 상태를 맡는다 |
| `Source/Latency_MultiCombatEditor` | Aemeath 캐릭터 설정, UI 위젯 생성, 프런트엔드 맵 설정 커맨드렛 |
| `Plugins/TrueSyncShading` | 카툰 셰이딩 플러그인. 룩 프로필·볼륨, 캐릭터 라이트 파라미터, 디버그 뷰. 머티리얼 연결은 `Plugins/TrueSyncShading/Docs/CharacterMaterialGuide.md` 참고 |
| `Plugins/Lyra` | Lyra 예제 맵(`ShooterMaps`)과 의존 콘텐츠 |
| `Tools/` | 실행·측정 PowerShell 스크립트와 에셋 생성용 에디터 Python 스크립트 |

## 다음 단계

- 공격 Prediction / Reconciliation: 탄약·발사 표시를 로컬에서 먼저 반영하고 서버 결과로 되돌리기
- 13번 발사 경계 누락의 원인 분석(발사선과 캡슐 경계 거리 기록)
- 손실·지터 조건과 다인원 환경 재측정
- 카툰 셰이딩 적용 후 전투 중 캐릭터 식별성 검증
