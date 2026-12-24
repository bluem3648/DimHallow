# 콘솔 명령 모음

게임 안에서 `~` 키로 콘솔을 열고 칩니다. 전부 개발 빌드 전용이며 배포(Shipping) 빌드에는 없습니다.
"호스트"라고 적힌 명령은 방장(또는 혼자 하는 게임)에서만 동작합니다.

## 맵 디버그 (`MapDebug.*`, 호스트)

로비 행선지 단말기의 **[DEBUG] 맵 테스트**를 골라 출발하거나, `MapDebug.Start`로 엽니다. 설정은 맵을 다시 불러와도 유지됩니다.

| 명령 | 설명 |
|---|---|
| `MapDebug.Help` | 맵 디버그 명령 목록 |
| `MapDebug.Start [시드]` | 생성 맵을 디버그 모드로 엶 (0·생략은 무작위) |
| `MapDebug.List [시드]` | 슬롯마다 들어간 모듈. 시드를 주면 그 시드의 배치를 미리보기 |
| `MapDebug.Modules [슬롯]` | 그 슬롯 크기에 맞는 모듈 (생략하면 전체) |
| `MapDebug.Set 슬롯 모듈 [...]` | 슬롯에 모듈을 넣고 다시 불러옴. `-`는 빈 자리. 예: `MapDebug.Set 7 Hunter 13 -` |
| `MapDebug.Unset 슬롯 [...]` | 직접 넣은 모듈을 빼고 시드대로 |
| `MapDebug.Reset` | 직접 넣은 모듈 전부 빼기 |
| `MapDebug.Seed 시드` | 시드를 바꿔 다시 불러옴 (0은 무작위) |
| `MapDebug.Monsters 0\|1` | 괴물 끄기/켜기 (다시 불러옴) |
| `MapDebug.Battery 0\|1` | 1: 모든 발전기에 배터리를 바로 넣고 계속 유지. 0: 배터리 없이 다시 불러옴 |
| `MapDebug.Go 슬롯` | 그 슬롯 위로 순간이동 |

## 플레이테스트 기록 (`Playtest.*`)

2명 이상이 모이면 각자 PC의 `Saved/Playtest/<시작 시각>/stats.csv`에 1초마다 한 줄씩 저절로 기록합니다 (프레임, 게임·렌더·GPU 시간, 핑, 괴물 수, 발전기·조명탄·처형 같은 사건). 에디터 안 플레이(PIE)에서는 기록하지 않습니다.

| 명령·키 | 설명 |
|---|---|
| `F10` 또는 `Playtest.Mark` | "방금 렉" 표시. 화면에 `LAG MARK 번호`가 뜸 |
| `Playtest.Trace [분]` | Unreal Insights 기록을 이 길이마다 새 파일(`trace_01.utrace`…)로 나눠 저장 (생략하면 5분, 0은 중지). 디스크가 10GB 미만이면 멈춤 |

실행 인자: `-PlaytestTrace[=분]` 켤 때부터 Insights 기록 (방장만 쓰면 충분), `-PlaytestRecord` 혼자여도 표 기록, `-NoPlaytestRecord` 자동 표 기록 끄기.
표의 `trace_file`과 `trace_seconds`가 그 순간이 담긴 Insights 파일 번호와 파일 안의 시각입니다.

## 이동

| 명령 | 설명 |
|---|---|
| `TestGoToModule [이름] [번호]` | 이번 판에 깔린 모듈 가장자리로 이동 (예: `Cabin`, `Shelter`, `Forest`). 이름 없이 치면 모듈 목록 |
| `TestGoToExit` | 출구로 이동 (리프트가 올라와 있으면 버튼 앞) |
| `TestRepairGenerator` | 가장 가까운 꺼진 발전기로 가서 수리 시작 (배터리가 없으면 이동만) |
| `TestThirdPerson [거리] [각도]` | 내 몸을 도는 3인칭 카메라 켜기/끄기 |
| `TestLookAtPlayer` | 가장 가까운 동료의 손(또는 몸)을 바라봄 |

## 발전기 · 출구 · 판 진행

| 명령 | 설명 |
|---|---|
| `TestSpawnBattery [개수]` | 앞에 배터리 놓기 |
| `TestInsertBattery` | 손에 든 배터리를 가장 가까운 발전기에 넣기 |
| `TestPowerGenerators` | 모든 발전기 켜기 |
| `TestFailGenerator` | 수리 중인 발전기 스킬 체크 실패 (불꽃·움찔 확인) |
| `TestInsertKeycard` | 출구 제어함에 탈출 카드 넣기 |
| `TestEscape` | 바로 탈출 |
| `TestQuota 금액` | 판매한 것처럼 할당량에 금액 더하기 (이번 판에 할당량의 5분의 1이 넘으면 발권기에서 키카드를 뽑을 수 있음) |
| `TestSubMission [이벤트] [횟수]` | 서브 미션 이벤트 보고 (`ItemSold`, `CorpseSold`, `MonsterKilled`, `GeneratorRepaired`) |
| `TestOvertimeMonster` | 시간 제한 괴물 하나를 지금 플레이어 근처에 |
| `TestDepart` | 호스트: 로비에서 고른 맵으로 바로 출발 |
| `TestGiveUp` | 호스트: 판 포기, 모두 로비로 |
| `TestLeaveKeep` | 호스트: 판을 없던 일로 하고 로비로 (돈·아이템은 판 전으로) |
| `TestShowResults [0\|1]` | 결산 화면을 가짜 숫자로 띄움 (1 승리, 0 패배) |

## 괴물

| 명령 | 설명 |
|---|---|
| `TestSpawnMonster 종류 [거리cm] [다른괴물제거 0\|1]` | 앞에 괴물 소환 (`ShotFear`, `LightFear`, `LightSeeker`, `SoundSeeker`, `Kidnapper`) |
| `TestSpawnShotFear` / `TestSpawnLightFear` / `TestSpawnLightSeeker` / `TestSpawnSoundSeeker` | 종류별 소환 (기본 15m) |
| `TestSpawnKidnapper` (= `TestSpawnSanta`) | 납치범 소환 (기본 40m) |
| `TestClearMonsters` | 괴물 전부 제거 |
| `TestClingMask [0\|1]` | 얼굴에 페이스 클링어 붙이기 (1은 가장 가까운 동료에게) |
| `TestPullMask [0\|1\|2]` | 동료의 클링어 떼기 시작(1)/멈춤(0). 2는 호스트 얼굴의 것을 동료가 떼게 함 |
| `TestGrabbed [초]` | 가장 가까운 괴물이 처형 자세로 잡았다 놓음 |
| `TestDragCorpse` | 호스트: 가장 가까운 괴물 시체 잡기/놓기 |
| `TestCorpseLift` | 호스트: 가장 가까운 시체 리프트로 걸어가 누르기 |
| `TestCorpseLiftModules 0\|1` | 호스트: 로비 "판 설정"의 숲 곳곳 시체 판매기 2곳 끄기/켜기 (방 세이브에 저장, 다음 판부터). 실행 인자 `-CorpseLiftModules=1`로도 강제 가능 |
| `TestGroundCut X Y [반폭]` | 이 PC에서만 그 위치 지형에 네모 구멍 하나 더 파기 (지형 구멍 칸 확인용, 최대 10칸) |
| `TestWellGhost` | 호스트: 가장 가까운 우물 귀신 깨우기 (없으면 밧줄 끝까지 감기) |
| `TestWellCrate [길이]` | 호스트: 우물 밧줄 길이 설정 (0이면 끝까지 감아 상자가 떨어짐) |
| `TestSantaShotFlee [횟수] [지연]` | 호스트: 납치범을 쏴서 도망 거리 로그 (튜닝용) |
| `TestEncounter [더미수]` | 테스트 레벨에서 인카운터 하네스 시작 (-1 끄기) |
| `TestEncounterTopDown [폭m]` | 위에서 내려다보는 시점 (0 끄기) |

## 플레이어 상태 · 공포

| 명령 | 설명 |
|---|---|
| `TestDown` | 기절 |
| `TestFear [값]` | 모두의 공포 수치 로그, 값(0~100)을 주면 내 공포 설정 |
| `TestSymptom 번호` | 공포 증상 바로 발동 (0 목소리 흉내, 1 환각, 2 비명, 3 엉뚱한 길, 4 이상한 동작, 5 동료가 괴물로) |
| `TestMimicFake` | 녹음기에 가짜 1.5초 문장 추가 |
| `TestMimic` | 내 캐릭터가 내 문장을 따라 말함 |
| `TestVoiceDecibels 데시벨` | 서버가 내 마이크를 그 크기로 들은 것처럼 (0이 가장 큼) |

## 아이템 · 돈

| 명령 | 설명 |
|---|---|
| `TestGiveItem 이름` | 손에 아이템 쥐어 주기 (예: `Shotgun`) |
| `TestDrop` | 손에 든 아이템을 발밑에 내려놓기 (G와 같음) |
| `TestGrab 1` / `TestGrab 0` | 우클릭 누르기 / 떼기 (겨눈 카트 밀기, 아이템 잡기) |
| `TestBuy 이름 [개수]` | 상점에서 산 것처럼 팀 구매 목록에 추가 (다음 판부터 등장) |
| `TestGiveMoney 금액` | 방 금고에 돈 더하기 (음수는 빼기) |
| `TestUpgradeHeld` | 손에 든 아이템 1단계 무료 강화 |
| `TestLogItems` | 내 아이템·강화 단계, 방 돈, 연패 수 로그 |
| `TestLoadoutRoundTrip` | 맵 이동처럼 아이템 기록 → 비우기 → 돌려받기 |
| `TestSelectSlot 번호` | 인벤토리 칸 선택 (0부터) |
| `TestUseItem` | 손에 든 아이템 한 번 사용 |
| `TestHoldUse 초` | 사용 버튼을 그 시간 동안 누르고 있기 |
| `TestReload` | 재장전 (R) |
| `TestGripShift X Y Z` | 3인칭 손의 아이템 위치 미세 조정 |
| `TestPunchPose 초` | 주먹 자세 고정 (음수는 재생) |

## 입력 · UI

| 명령 | 설명 |
|---|---|
| `TestInteract` | 보고 있는 것과 상호작용 (E) |
| `TestClick` | 실제 입력 경로로 사용 버튼 누르기 |
| `TestOpenSettings` | 설정 창 열기 (타이틀에서도 됨) |
| `TestEscapeMenu` | Esc 메뉴 열기/닫기 (에디터에선 Esc가 플레이를 끝내므로) |
| `TestHostRoom 슬롯 0\|1` | 타이틀: 세이브 슬롯(0~2)으로 방 열기, 1이면 이어하기 |

## 콘솔 변수

| 변수 | 설명 |
|---|---|
| `Dimhallow.ShotgunReloadPreview 값` | 샷건 재장전 자세를 그 진행도(0~1)로 고정. 음수는 실제 재장전 |
| `Dimhallow.SpectateDebug 0\|1` | 괴물에게 들려 가는 동안 관전 카메라 회전점 표시 |

## 호스트 부하 측정

명령이 아니라 실행 인자입니다. 사용법은 [CLAUDE.md](../CLAUDE.md)의 "호스트 부하 측정" 참고 (`-HostBench`, `-MapSeed=N`).
