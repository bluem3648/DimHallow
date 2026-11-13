# 맵 생성 설계 문서 (MAP_GENERATION)

> 공포 협동 탈출 게임(언리얼 엔진 5, PC/스팀, 4인 호스트 멀티플레이)의 맵 생성 파트 설계 문서.
> 상태: **초안 (논의 진행 중)**. 각 항목에 `[확정]` / `[제안]` / `[미결정]` 표시를 붙여 구분한다.
> 범위: **데모/프로토타입 단계**. 위험 대응, 최적화, 예외 처리는 문제가 생겼을 때 추가하며, 지금 과하게 설계하지 않는다.

---

## 1. 목표와 전제

- 어두운 숲을 1차 배경으로 하되, 이후 다른 배경 테마를 추가할 수 있게 설계한다.
- 맵은 크게 만든다.
- 수작업으로 만든 소규모 지역 모듈(예: 쓰레기장, 발전소, 오두막)을 먼저 배치하고, 나머지 공간을 숲으로 채운다.
- 지도(아이템)가 플레이어 위치, 탈출구, 중간 조건 위치를 항상 전체 공개하므로, 생성된 배치 데이터는 지도 UI의 원본 데이터로도 쓸 수 있어야 한다.
- 졸업 프로젝트이며, 목표는 핵심 루프가 도는 플레이 가능한 데모다. 팀은 프로그래머 2명 이상 + 아트/기획 분담이다.

---

## 2. 결정 사항

| 항목 | 상태 | 내용 |
|---|---|---|
| 생성 방식 | [확정] | 수작업 모듈 + 절차적 배치 하이브리드 |
| 시드 | [확정] | 시드값은 **랜덤으로 생성**된다 |
| 시드 공유 방식 | [확정] | 서버(방장)가 게임 맵 BeginPlay에서 무작위 시드를 정하고 `ActiveSeed`로 복제한다. 클라이언트는 받은 시드로 같은 배치를 직접 스트리밍한다 |
| 모듈 배치 | [확정] | 맵 전체에 걸친 **고정 앵커 슬롯**에 어떤 모듈을 넣을지를 시드로 결정 (위치는 고정, 내용은 랜덤) |
| 빈 슬롯 | [확정] | 처음에는 일정 비율의 슬롯을 비우기로 했으나, 빈 슬롯 대신 **숲 모듈·공터 모듈**을 일반 모듈처럼 가중치로 뽑기로 바꿨다(`EmptySlotRatio` 0). 비율 파라미터는 그대로 남아 있어 다시 켤 수 있다 |
| 숲 채우기 | [확정] | 언리얼 PCG(Procedural Content Generation) 프레임워크 사용 |
| 모듈 사이 연결 | [확정] | 별도의 길을 만들지 않고 **나무 밀도 조절**로 처리한다 |
| 맵 가장자리 | [확정] | 1km 플레이 영역 안쪽의 **바깥 80m 띠를 들판**(마른 갈대밭과 맨땅. 갈대 높이 1.0~1.5m. 중심에서 420~500m)으로 둔다. 숲과 슬롯은 그 안쪽에만 둔다. 들판 바깥 끝에는 **진한 국소 안개 + 보이지 않는 벽**을 둔다 (6장 참고) |
| 지형 | [확정] | 지형(Landscape)은 **고정**으로 수작업 제작한다. 앵커 슬롯 자리는 평탄하게 만들고, 나머지는 기복(경사)을 줄 수 있다. 런타임 지형 생성이나 모듈 평탄화 패드는 쓰지 않는다 |
| 지형 기복의 정도 | [확정] | 1차 데모는 **완만한 언덕** (최대 높이차 10~20m). 큰 높이차는 필요해지면 지형만 수정한다 |
| 맵 크기 | [확정] | 약 **1km × 1km**. Landscape 1009×1009 정점, 정점 간격 1m |
| 슬롯 크기 등급 | [확정] | **S 20m / M 40m / L 60m** (정사각형 기준). 모듈은 이 크기 안에 들어가게 만들고, 숲과의 전환 구간은 5~10m 둔다 |
| 슬롯 개수와 구성 | [확정] | 1km 맵 기준 **12개 내외** (L 2, M 5, S 5) |
| 발전기 개수 | [확정] | **3개** (필수 모듈). 탈출구 1개(L)와 함께 필수 배정 대상 |
| 도달 가능성 검증 | [확정] | **선택 사항**. 사용하지 않을 수도 있다 (4장 참고) |
| 모듈 제작 단위 | [확정] | **Level Instance**. 모듈 하나를 레벨 에셋 하나로 만들고, 런타임에 시드로 골라 스폰한다 |
| 메인 맵 레벨 | [확정] | `/Game/MapGen/Level/Lv_MapGen_Main`. 지형은 하이트맵으로 만든 Landscape `Terrain/Landscape_Main` (5장 "지형과 슬롯" 참고) |
| 슬롯 구현 | [확정] | C++ 액터 `AMapGenAnchorSlot` (`Source/gogameso/MapGen/`). 시드 배치 로직도 C++로 만든다 |

---

## 3. 생성 파이프라인

1. **랜덤 시드**를 생성한다.
2. 맵 전체에 고정된 **앵커 슬롯**이 N개 있다. 슬롯마다 위치와 크기 등급(S/M/L)이 정해져 있다.
3. **필수 모듈**(탈출구, 중간 조건 등)을 필수 가능 슬롯에 먼저 배정한다.
4. 남은 슬롯 중 설정된 **빈 슬롯 비율**만큼을 비운다. 필수 모듈이 들어간 슬롯은 추첨 대상에서 제외한다. (현재 비율 0. 대신 숲·공터 모듈이 일반 모듈 풀에 들어 있어 "아무것도 없는 자리" 역할을 한다)
5. 남은 슬롯에는 크기 등급에 맞는 모듈을 풀에서 시드로 뽑아 배정한다. 같은 모듈의 중복 횟수는 제한한다.
6. PCG가 빈 슬롯과 나머지 공간을 숲으로 채운다. 모듈 주변에는 나무를 비우고 숲으로 이어지는 전환 구간(blend zone)을 둔다.
7. (선택) 필요하다면 도달 가능성을 검증한다. (4장 참고)

### 빈 슬롯 비율 규칙

- 비율은 파라미터로 노출한다. 1차 데모에서는 코드/데이터 에셋에서 조절하고, 로비 UI에서 조절하는 것은 필요해질 때 추가한다.
- 필수 모듈이 먼저 배정되므로, 비율을 높여도 탈출구와 중간 조건이 사라지지 않는다.
- 비율이 극단적으로 높을 때를 대비해 **최소 모듈 수**를 보장하는 하한을 둔다.

### 시드 배치 `AMapGenDirector` [확정]
- C++: `Source/gogameso/MapGen/MapGenDirector.h/.cpp`(배치 담당 액터), `MapGenModuleSet.h`(모듈 목록 데이터 에셋)
- 메인 맵의 `Gameplay/MapGenDirector`가 `/Game/MapGen/Data/DA_MapGen_Modules`를 읽는다.
- 모듈 항목(`FMapGenModuleEntry`): `Id`, `Level`(Level Instance 원본), `Size`(S/M/L), `Role`(Normal / Exit / Generator / Start), `MaxCount`(일반 모듈의 한 맵 최대 개수), `Weight`(가중치)

| Id | 등급 | 역할 | MaxCount | 레벨 |
|---|---|---|---|---|
| Cabin | S | Normal | 3 | `Modules/Cabin/Lv_Cabin_S01` |
| Junkyard | M | Normal | 2 | `Modules/Junkyard/Lv_Junkyard_M01` |
| Exit | L | Exit | - | `Modules/Exit/Lv_Exit_L01` (바닥 해치형 리프트, 아래 "출구 모듈" 참고) |
| Generator | M | Generator | - | `Modules/Generator/Lv_Generator_M01` (임시 그레이박스: 발전기, 헛간, 드럼통) |
| Barn | L | Normal | 1 | `Modules/Barn/Lv_Barn_L01` |
| Well | S | Normal | 2 | `Modules/Well/Lv_Well_S01` |
| Logging | M | Normal | 2 | `Modules/Logging/Lv_Logging_M01` |
| Church | L | Normal | 1 | `Modules/Church/Lv_Church_L01` |
| Forest_S / M / L | S / M / L | Normal | 3 / 2 / 1 | `Modules/Forest/Lv_Forest_{S01,M01,L01}` (가중치 1.5 / 1.0 / 1.0) |
| Start | M | Start | - | `Modules/Start/Lv_Start_M01` (시작 지점 리프트, 아래 "시작 모듈" 참고) |
| Clearing_S / M / L | S / M / L | Normal | 2 / 2 / 1 | `Modules/Clearing/Lv_Clearing_{S01,M01,L01}` (가중치 1.0 / 0.7 / 0.7) |

- 배치 순서 (같은 시드 → 항상 같은 결과)
  1. 슬롯을 `SlotIndex` 순으로 정렬하고 `FRandomStream(Seed)` 하나로 모든 무작위 선택을 한다.
  2. 필수 모듈: 탈출구 `ExitCount`(1)개 → 시작 모듈 `StartCount`(1)개 → 발전기 `GeneratorCount`(3)개 순서로 `bCanHostRequired` 슬롯 중 등급이 맞는 곳에 무작위로 넣는다. 자리가 모자라면 경고 로그를 남긴다.
     - 시작 모듈은 탈출구에서 `StartMinExitDistance`(400m) 이상 떨어진 슬롯 중에서 고른다. 그런 슬롯이 없으면 가장 먼 슬롯을 쓴다. 메인 맵 배치에서는 M 필수 슬롯 4곳 중 3곳이 항상 조건을 만족한다.
  3. 빈 슬롯: 남은 슬롯 중 `EmptySlotRatio`만큼 비운다(기본값 0.25, `Lv_MapGen_Main` 디렉터는 0). 단 필수 포함 총 모듈 수가 `MinModuleCount`(6) 아래로 내려가지 않게 한다.
  4. 일반 모듈: 나머지 슬롯을 순서대로 같은 등급의 Normal 모듈로 채운다(가중치, `MaxCount` 적용). 맞는 모듈이 없으면 빈 슬롯으로 남는다.
- 실행
  - 게임: `bGenerateOnBeginPlay`가 켜져 있으면 서버가 BeginPlay에서 배치한다. `Seed`가 0이면 무작위 시드를 고른다. 모듈은 `ULevelStreamingDynamic`으로 스트리밍한다.
  - 멀티플레이: 서버의 `ActiveSeed`가 복제되면 클라이언트가 같은 시드로 같은 배치를 만든다. 시드를 누가 정할지는 여전히 미결정이고, 지금은 서버가 정하는 최소 구현이다.
  - 에디터: 디테일 패널의 **GeneratePreview**(Seed가 0이면 무작위)와 **ClearPreview** 버튼. 미리보기 액터는 `MapGenPreview` 폴더에 임시(저장 안 됨)로 생긴다.
- 결과: `GetAssignments()`가 슬롯 번호, 모듈 Id, 역할, 등급, 위치를 돌려준다. 지도 UI는 이 데이터를 쓴다.
- 확인한 결과 (시뮬레이트 실행)

| 시드 | 배치 |
|---|---|
| 1001 (2회) | 탈출구@0, 발전기@2·4·5, 쓰레기장@3·6, 오두막@8·9·10 (두 번 모두 같음) |
| 2002 | 탈출구@0, 발전기@2·3·4, 쓰레기장@5·6, 오두막@7·9·10 |
| 3003 | 탈출구@1, 발전기@3·4·5, 쓰레기장@6, 오두막@7·8·9 |

- 현재 한계: (헛간 추가 전에는 L 등급 일반 모듈이 없어 탈출구가 안 들어간 L 슬롯이 항상 비었다. 이제 헛간이 그 자리를 채운다.) S 슬롯은 오두막 `MaxCount` 3 때문에 최대 3곳만 찬다. 모듈 종류가 늘면 자연히 풀린다.

---

## 4. 도달 가능성 검증 (선택 사항)

길을 따로 만들지 않기 때문에 숲에 막혀 모듈이 고립될 가능성은 있지만, **이 검증은 필수가 아니며 아예 쓰지 않을 수도 있다.**

- 구현을 진행하는 쪽(사람이든 AI든)이 이 부분에 집착하거나, 요청 없이 먼저 구현하지 않는다.
- 데모를 플레이하다가 실제로 막히는 경우가 보이면 그때 방식을 정한다.
- 검토 가능한 방식 (아직 아무것도 정해지지 않음):

| 방법 | 장점 | 단점 |
|---|---|---|
| A. 생성 후 내비메시/경로 검사, 실패 시 시드 재추첨 | 실제 이동 가능 여부를 정확히 확인 | 생성 시간 증가 |
| B. 슬롯 배치와 나무 밀도 상한으로 구조적으로 막힘을 줄임 | 런타임 검사가 필요 없고 가벼움 | 숲 내부의 국소적 막힘은 못 잡음 |
| C. 슬롯 사이에 PCG 제외 회랑(열린 공간) 지정 | 막힘이 구조적으로 불가능 | 길 없는 숲의 느낌 일부 포기 |
| D. 아무것도 하지 않음 | 가장 단순 | 막히는 판이 생길 수 있음 |

---

## 5. 앵커 슬롯과 모듈 (현재 범위)

### 앵커 슬롯

- 앵커 슬롯은 **맵 전체에 걸쳐** 고정된 위치에 배치한다.
- 슬롯은 C++ 액터 `AMapGenAnchorSlot`이다. [확정]
  - `SizeGrade`(S/M/L): 들어갈 수 있는 모듈 등급. 반 변 길이는 `GetHalfExtentCm()`으로 S 1000 / M 2000 / L 3000cm
  - `SlotIndex`: 시드 배정 순서를 고정하는 정렬 키. 레벨 안에서 겹치면 안 된다
  - `bCanHostRequired`: 필수 모듈(탈출구, 발전기)을 놓을 수 있는 슬롯
  - 에디터에서만 보이는 등급별 색 박스(S 초록, M 노랑, L 빨강)와 `M-03 *` 형식 라벨(★ 대신 `*`)을 표시한다. 게임에서는 보이지 않고 충돌도 없다.
- 메인 맵 고정 배치 (단위 m, 원점 중심, 들판 띠 안쪽에 전환 구간 10m 포함). 에디터에서 옮겨 다듬어도 되며, 옮기면 이 표도 고친다.

| Index | 등급 | 위치 (x, y) | 필수 후보 |
|---|---|---|---|
| 0 | L | (-280, 260) | ★ 탈출구 |
| 1 | L | (300, -270) | ★ 탈출구 |
| 2 | M | (0, 0) | ★ 발전기 |
| 3 | M | (-300, -200) | ★ 발전기 |
| 4 | M | (270, 220) | ★ 발전기 |
| 5 | M | (50, -340) | ★ 발전기 |
| 6 | M | (-50, 330) | |
| 7 | S | (-360, 30) | |
| 8 | S | (360, -20) | |
| 9 | S | (140, 120) | |
| 10 | S | (-140, -90) | |
| 11 | S | (160, -140) | |

### 지형과 슬롯

- 지형은 수작업으로 만든 고정 Landscape를 쓴다. 앵커 슬롯 위치가 고정이므로, **각 슬롯 자리는 해당 크기 등급의 모듈이 들어갈 만큼 평탄하게 만들어 둔다.**
- 슬롯이 아닌 곳은 경사를 줘도 되며, 그 경우에도 모듈 배치 로직은 바뀌지 않는다.
- 빈 슬롯 자리도 평탄하게 유지하되, 그 위는 PCG가 숲으로 채운다.
- 현재 지형 `Terrain/Landscape_Main` [확정]
  - 1009×1009 정점(63×63 쿼드 섹션, 16×16 컴포넌트), 위치 (-50400, -50400, 0), 스케일 100. 머티리얼은 `MI_Ground_Main`
  - 높이는 0~17m이고 0 아래로는 내려가지 않는다. 모든 슬롯 자리와 PlayerStart 앞(0, -440m)은 높이 0으로 평탄하고, 슬롯 둘레 6m부터 45m에 걸쳐 언덕으로 올라간다. 가장 가파른 곳은 약 30°
  - 언덕은 420~460m에서 0으로 줄어들고 460m부터 바깥은 평탄하다. 들판 띠(420m~)의 안쪽 절반은 아직 언덕이 남아 있어서, 들판 PCG는 레이캐스트로 갈대를 땅 높이에 맞춘다
  - 예전 평면 `Ground_Placeholder`는 Z=-10cm로 내려 Landscape 바깥(504~550m)만 덮는다
  - 하이트맵 원본: `SourceArt/MapGen/Terrain/build_heightmap.py` → `HM_MapGen_Main.png`(16비트). 슬롯을 옮기거나 언덕 높이를 바꾸면 스크립트의 `SLOTS`/`MAX_H`를 고치고 다시 실행한 뒤, Landscape 모드 → 관리 → 임포트로 같은 Landscape에 다시 임포트한다
- PCG 숲 채우기에서는 지형 경사를 기준으로 포인트를 걸러 가파른 곳은 나무를 비우거나 밀도를 낮추고, 나무가 지면 기울기에 맞춰 서도록 정렬한다. [제안]

### 모듈

- 각 모듈은 **아이템이 놓일 수 있는 영역** `AMapGenItemArea`를 가진다. [확정] 아래 "아이템 영역" 참고
- 아래 항목들은 **더 고민이 필요해서 아직 정하지 않았다.** 임의로 정하지 말 것.
  - 출입구 방향 정보
  - 괴물 스폰 슬롯
  - 조건(탈출 기믹) 슬롯
- 모듈 데이터 구조 전체는 위 항목들이 정리된 뒤에 설계한다.

### 아이템 영역 `AMapGenItemArea` [확정]

- 모듈 레벨 안에 놓는 박스. 상자가 아니라 **아이템 자체**가 그 자리에 놓인다.
- 에디터에서만 주황색 박스, 아이콘, `Item` 라벨이 보인다. 게임에서는 보이지 않고 충돌도 없다. 모듈 레벨마다 `ItemAreas` 폴더에 `ItemArea_##`로 둔다.
- 맵이 준비되면(`OnMapReady` 직전) 서버가 배치된 모든 모듈의 영역마다 `AMapGenDirector::ItemTable`(공용 확률표, 아이템 클래스 + 가중치)에서 하나를 뽑는다. 표에는 아이템 외에 **아무것도 놓지 않는 가중치** `EmptyWeight`가 따로 있어서, 영역이 비는 비율은 이것 하나로 조절한다(영역별 확률은 없다). 아이템은 리플리케이트되므로 클라이언트에도 보인다.
- 놓는 규칙은 아이템 버리기와 같다: 박스 윗면에서 아래로 바닥을 찾고(Visibility), 평평한 바닥(법선 Z ≥ 0.9)만 쓰며, 다른 아이템 위나 벽·소품과 겹치는 자리는 건너뛴다. `MaxTries`번 실패하면 경고 로그를 남기고 그 영역은 비운다. `bRandomYaw`로 방향을 무작위로 한다.
- 영역마다 시드와 `레벨 패키지 이름/액터 이름`으로 난수를 따로 만들어서, 한 모듈에 영역을 추가해도 다른 영역의 결과는 바뀌지 않는다. 같은 시드면 같은 결과다.
- 박스 위쪽에 선반이 있으면 박스 높이를 선반 아래로 낮춘다(트레이스가 박스 윗면에서 시작한다).
- 현재 배치

| 모듈 | 영역 수 | 위치 |
|---|---|---|
| `Lv_Cabin_S01` | 4 | 모두 실내. 책상 위(01), 북쪽 벽 의자 위(02, `Chair_01`), 창가 나무 통 위(03, `BarrelWood_01`), 북쪽 벽 서랍장 위(04, `Dresser_01`). 마당 작업대는 장식으로 남김 |
| `Lv_Well_S01` | 3 | 우물 양옆 상자 위, 북서쪽 나무 통 위(03) |
| `Lv_Junkyard_M01` | 4 | 모두 컨테이너 안. 안쪽 끝 쌓은 상자 위(01, `Crate_03`+`Crate_04`), 그 옆 상자 위(02, `Crate_01`), 작은 상자 위(03, `Crate_02`), 나무 통 위(04, `BarrelWood_01`). 동쪽 작업대는 장식으로 남김 |
| `Lv_Logging_M01` | 4 | 모두 연장 헛간(`Shed_01`) 안. 작업대 앞 의자 위(01, `Chair_01`), 왼쪽 상자 위(02, `Crate_A_01`), 오른쪽 나무 통 2개 위(03, 04). 헛간의 붙박이 작업대는 상판 틈 사이로 아래 선반이 잡혀서 쓰지 않음. 바깥 작업대·상자 B는 장식으로 남김 |
| `Lv_Generator_M01` | 0 | 없음(2026-11-13에 제거). 차양 아래 상자 `Crate_A_01`과 뒤 작업대는 장식으로 남김 |
| `Lv_Exit_L01` | 2 | 방호벽 안쪽 상자 위(01), 그 옆 나무 통 위(02) |
| `Lv_Barn_L01` | 5 | 모두 헛간 안. 칸막이 속 상자 위 2(01, 02), 칸막이 속 나무 통 위(03), 정면 입구 옆 벽에 붙인 작업대 위(04, `Workbench_01`), 칸막이 속 상자 위(05). 2026-11-13에 바깥(우리, 트랙터 옆)에 있던 03~05를 안으로 옮김. 나무 통 `BarrelWood_01`과 상자 `Crate_A_01`도 같이 옮겼고, 트랙터 옆 쌓은 상자(`Crate_03`, `Crate_04`)는 장식으로 남김 |
| `Lv_Church_L01` | 4 | 모두 예배당 안. 제단 위(01, 윗면 z 139, 촛대 사이), 신자석 `Pew_07`·`Pew_04` 앉는 판 위(02, 03, z 56, 영역을 신자석 방향으로 길게 110×9), 동쪽 구석 상자 위(04, `Crate_A_01`). 묘지 나무 통·작은 상자는 장식으로 남김 |
| `Lv_Clearing_S01` / `M01` / `L01` | 1 | 모닥불 옆 상자 위 (2.3m 떨어진 곳) |
| `Lv_Forest_*` | 0 | 없음 |

- 맨바닥에는 영역을 두지 않는다. 상자·나무 통·책상·의자·서랍장·작업대·제단·신자석처럼 가구 윗면에 둔다.
- 건물(오두막, 헛간, 예배당, 컨테이너, 연장 헛간)이 있는 모듈은 영역을 모두 건물 안에 둔다(2026-11-13). 건물이 없는 우물·탈출구·빈터만 바깥 소품 위에 둔다. 밖에 영역이 필요하면 공용 소품(작업대, 나무 통, 상자 등)을 놓고 그 위에 둔다. 박스는 소품 윗면보다 15cm 아래에서 45cm 위까지(BoxExtent Z 30)
- 상자(`SM_Prop_Crate_*`) 뚜껑은 판자 사이에 틈이 있어서 에디터의 복합 충돌 트레이스는 상자 안 바닥(7.6cm)에 닿지만, 게임의 배치 검사는 단순 충돌(UCX)을 쓰므로 뚜껑 높이에 놓인다

- 배치 스크립트로 다시 만들 때는 각 모듈의 `ItemArea_*`를 지우고 새로 놓는다.
- 기본 아이템 영역: `bStartingItems`를 켠 영역(에디터에서 파란 `Start Item` 라벨)은 무작위 추첨에서 빠지고, 디렉터의 `StartingItems`(팀당 한 세트)가 영역 이름 순서대로 하나씩 놓인다. 아이템이 영역보다 많으면 처음 영역부터 여러 개가 놓인다. 현재 `StartingItems`: 샷건, 손전등, 오르골(지도 아이템은 아직 없음)
- 주의: 박스 바닥은 아이템을 올릴 면보다 아래에 있어야 한다. 바닥이 면과 같은 높이면 아래로 쏘는 검사가 면에 닿았다 말았다 해서 자리를 못 찾는 경우가 생긴다(시작 모듈에서 겪음).
- 임시 확률표 (`Lv_MapGen_Main`의 디렉터에 설정). 필드에서 줍는 아이템만 넣었다. 기본 지급(샷건·손전등·오르골·지도)과 상점 전용(무전기)은 뺐다.

| 항목 | 가중치 | 전체 비율 |
|---|---|---|
| 빈 칸 (`EmptyWeight`) | 140 | 58% |
| `BP_Item_Ammo` | 35 | 15% |
| `BP_Item_Flare` | 25 | 10% |
| `BP_Item_Medkit` | 15 | 6% |
| `BP_Item_Valuable_Skull` | 13 | 5% |
| `BP_Item_Valuable_Totem` | 12 | 5% |

- 모듈 12개 안팎이면 한 판에 영역이 17~27개쯤 들어오고 아이템은 대략 3~11개 놓인다(2026-11-12 세 판 확인). 표가 비어 있으면 경고 로그만 남기고 아무것도 놓지 않는다.

### 시작 모듈 `Lv_Start_M01` (올라온 리프트) [확정]

- 플레이어가 지하에서 리프트를 타고 막 올라온 자리. 매 판 다른 M 슬롯에 놓여서 시작 위치가 바뀐다(위 배치 순서 참고).
- 출구 모듈 메시를 그대로 쓰되 출구와 헷갈리지 않게 바꿨다
  - 해치가 열려 있다: 동쪽 짝은 수직을 지나 젖혀져 서 있고, 서쪽 짝은 바깥으로 뒤집혀 누워 있다
  - 리프트 플랫폼이 기단 윗면(z=15)까지 올라와 있고, 트인 쪽(체인)이 +Y(보급 상자 쪽)를 향한다
  - 노랑 경고 칠 대신 바랜 녹슨 칠 `MI_Start_PaintFaded`(액터별 머티리얼 덮어쓰기). 기울어진 제어함과 경광등, 출구보다 적고 흩어진 방호벽(2개는 넘어짐)
- 시작 지점 `AMapGenStartPoint` 4개(`StartPoints` 폴더)가 플랫폼 위에 +Y를 보고 서 있다. 에디터에서만 파란 캡슐과 화살표, `Start N` 라벨이 보인다. 액터 위치가 발바닥, 화살표가 바라보는 방향이고 `Order` 순서로 배정한다(인원이 더 많으면 처음부터 다시).
- 보급 상자 `SM_Prop_SupplyChest` 2개가 플랫폼 앞에 있고, 뚜껑 위에 기본 아이템 영역(`bStartingItems`) 3곳이 있다: 상자 1에 긴 영역 1곳(샷건, 방향 고정), 상자 2에 2곳
- 바닥 데칼: 기단 둘레 자갈 `Apron`, +X 진흙 길 `Track`, 상자 앞 밟힌 풀 `Supply`. 리프트 메시와 소품은 `bReceivesDecals = false`
- 생성 스크립트(에디터 MCP용)는 저장소 밖에 있다. 다시 만들 때는 이 문서의 위치·회전값을 기준으로 한다.

#### 플레이어 시작 처리
- 플레이어는 맵에 들어오는 즉시 메인 맵 남쪽의 PlayerStart 4개에서 생긴다(이때는 아직 모듈이 스트리밍되기 전이다).
- 서버의 디렉터가 맵 준비(`OnMapReady`) 때 모든 플레이어 폰을 시작 지점으로 옮긴다(`TeleportTo` + 컨트롤 회전). 아직 로딩 화면이 떠 있는 동안이라 화면에 보이지 않는다. 준비 뒤에 생긴 플레이어 폰도 다음 틱에 같은 방식으로 옮긴다.
- 시작 모듈이 없는 맵(시작 지점이 하나도 없음)에서는 PlayerStart 자리에 그대로 남는다.
- 로그: `MapGenDirector: moved N players to the start module`. PIE 2인(서버+클라이언트)에서 2명 모두 옮겨지는 것을 확인했다.

#### 나중에 넣을 리프트 연출 (미구현)
- 지금은 순간이동만 한다. 올라오는 연출을 넣을 때는
  1. 플랫폼을 갱도 아래(출구와 같은 −243)에서 시작하게 하고, 시작 지점을 플랫폼에 붙여(attach) 같이 움직이게 한다
  2. 플레이어를 옮긴 뒤 플랫폼과 해치를 서버에서 움직이고 복제한다(해치는 경첩이 원점이라 pitch만 돌리면 된다)
  3. 출구와 같은 문제로 Landscape가 z=0에서 갱도를 막으므로 슬롯 자리에 구멍을 내는 처리가 먼저 필요하다
- 연출 동안 입력을 막을지, 리프트 소리로 괴물을 부를지는 출구 리프트 동작과 함께 정한다.

### 출구 모듈 `Lv_Exit_L01` (바닥 해치형 리프트) [확정]

- 숲 한가운데 콘크리트 기단(9×9m)에 묻힌 리프트. 평소에는 철제 해치 두 짝이 4.2×4.2m 구멍을 덮고 있고, 조건을 만족하면 해치가 열리고 바닥에서 리프트가 올라오는 방식으로 쓸 예정이다.
- 지금은 **맵 제작 단계라 겉모습만** 만들었다. 해치는 닫힌 상태로 놓여 있고, 리프트 플랫폼은 구멍 아래(-243cm)에 숨겨 두었다. 여는 동작과 규칙은 아래 미결정 항목.
- 원본: `SourceArt/MapGen/Exit/build_exit.py` → `Exit_L01.blend`, FBX 6개. 메시는 `/Game/MapGen/Modules/Exit/Meshes`

| 메시 | 내용 |
|---|---|
| `SM_Exit_Pad` | 기단, 깊이 9m 수직 갱도(위 1.5m 콘크리트, 그 아래 검정), 해치 받침 철틀, 닳은 노랑·검정 경고 띠, 모서리 볼라드 4개, 제어함으로 가는 케이블. 충돌은 기단과 갱도 벽 |
| `SM_Exit_HatchDoor` | 해치 한 짝. 원점이 경첩 선(로컬 Y축)이고 문짝은 -X 쪽으로 뻗는다. 두 짝 중 하나는 yaw 180. 열 때는 경첩을 축으로 pitch를 돌리면 된다 |
| `SM_Exit_LiftPlatform` | 난간 3면 + 체인 1면 리프트 플랫폼과 유압 실린더, -X 난간 가운데 버튼 기둥. 원점 = 바닥판 윗면 |
| `SM_Exit_LiftButton` | 버튼 기둥 상자의 빨간 버튼. 원점 = 버튼 밑면, -X로 눌린다 |
| `SM_Exit_ControlBox` | 기둥 위 제어함. 앞면(+X)에 표시등 3개(발전기 수)와 레버. 지금은 모두 꺼진 색(`MI_Exit_LampOff`) |
| `SM_Exit_BeaconPole` | 경광등 기둥(꺼짐) |
| `SM_Exit_Barrier` | 2m 콘크리트 방호벽. 반지름 약 9m에 12개를 끊어진 고리로 둘렀고 하나는 넘어져 있다 |

- 새 머티리얼: `MI_Exit_PaintYellow`, `MI_Exit_LampOff`, `MI_Exit_Concrete`(방호벽, UV 기반). 기단·계단 윗면은 `MI_Floor_Concrete`(`M_Concrete` 슬롯), 옆면·갱도 위쪽 벽·깨진 조각은 `MI_Exit_Concrete`(`M_ConcreteSide` 슬롯, 맨 끝에 추가해서 `Start_Pad`의 슬롯 2번 재정의가 그대로 맞는다). `MI_Floor_Concrete`는 위에서 내려 비추는 투영이라 세로 면에 쓰면 텍스처가 세로 줄무늬로 늘어난다(2026-11-12 수정). Blender 빌더 `box()`의 `side_mat`으로 윗면과 옆면 재질을 나눈다
- 바닥 데칼: 기단 둘레 자갈 `GroundDecal_Apron`, +X 쪽에서 들어오는 진흙 길 `GroundDecal_Track`, 제어함 앞 `GroundDecal_Box`. 출구 메시들은 `bReceivesDecals = false`로 데칼이 묻지 않게 했다.
- 고물상 소품 재사용: 드럼통 2, 팔레트 1, 타이어 1
- 2026-11-12 변경: Landscape가 z=0에서 갱도를 막고 출구 위치는 매번 무작위라 지형 구멍을 미리 뚫을 수 없어서, 기단을 지면 위 165cm 단으로 올리고 ±Y 양쪽에 폭 3m 계단(8칸)을 붙였다. 갱도 바닥은 z=10, 리프트는 바닥판 윗면 z=30에 내려가 있다가 단 높이까지 135cm 올라온다. 리프트는 yaw 90으로 놓여 입구가 +Y(계단 쪽)를 본다. 해치 문은 z=165.
- 동작(`AExitGateActor`): 발전기가 모두 켜지면 해치 두 짝이 경첩을 축으로 8초에 걸쳐 위로 젖혀 열리고(1초 대기), 80% 열리면 리프트가 5초 동안 올라온다. 문이 열리기 시작하면 틀 네 모서리 경고등(`M_Lamp` 자리)이 깜빡이며 켜지고 갱도에서 빛이 올라온다. 리프트 기둥의 버튼(`SM_Exit_LiftButton`)을 누르면, 살아 있는 사람(기절 제외)이 전원 타 있을 때만 출발한다. 리프트가 6초 동안 내려가며 탄 사람의 화면이 3초에 걸쳐 까매지고, 그때 리프트에 남은 사람이 탈출 처리된다(결산 후 로비). 제어함은 E로 탈출하지 않고 상태(표시등·안내)만 보여 준다.
- 리프트가 없는 맵(테스트 맵)에 놓인 출구는 예전처럼 E로 바로 탈출한다.

### 모듈 제작 규칙

- 모듈 하나는 레벨 에셋 하나다. 경로는 `Content/MapGen/Modules/<모듈명>/Lv_<모듈명>_<등급><번호>` (예: `Lv_Cabin_S01`).
- 레벨 원점(0,0,0)이 슬롯 중심이자 지면 높이다. 모듈 전체가 슬롯 크기 등급 안에 들어가야 한다.
- 모듈 레벨에는 지면, 조명, 하늘, 안개를 넣지 않는다. 지면은 Landscape가, 조명은 메인 레벨이 담당한다.
  - 예외: 모듈 바닥(흙길, 진흙, 자갈, 톱밥)은 바닥판을 놓지 않고 **데칼**(`MI_GroundDecal_*`, 아래 "모듈 바닥 데칼")로 넣는다. 데칼은 그 아래 Landscape에 투영되므로 지형 높이와 상관없이 바닥에 붙는다.
- 미리보기는 `Lv_Modules`에 Level Instance로 배치해서 확인한다.
- 모델 원본(.blend)과 FBX는 `SourceArt/MapGen/<모듈명>/`에 둔다. Blender 공용 도우미(메시 빌더, 텍스처 생성, FBX 내보내기)는 `SourceArt/MapGen/Tools/mapgen_blender.py`에 있다. Blender에서는 1 단위 = 1m이고 UE의 +Y가 Blender의 -Y가 되도록 만든다. UE 충돌은 `UCX_<메시명>_##` 박스로 넣는다.

### 바닥 머티리얼 `M_MapGen_Ground`
- 경로: `/Game/MapGen/Materials/M_MapGen_Ground`. 숲 바닥과 들판 바닥을 한 머티리얼에서 섞는다.
- 텍스처: 2m 타일, 2048px(약 1mm/px). 원본은 `SourceArt/MapGen/Ground/Textures/`에 있다.
  - 숲 바닥 `T_Ground_Forest_*`: 짙은 부엽토 위에 솔잎(붉은 갈색, 회색), 작은 이끼 덩이, 잔가지, 솔방울, 작은 돌
  - 들판 바닥 `T_Ground_Field_*`: 갈라진 마른 흙에 한 방향으로 누운 마른 풀잎, 그루터기 풀 다발, 자갈
  - 맵 종류: `_BC`(sRGB), `_N`(DirectX 노멀), `_R`(거칠기), `_H`(높이 0..1, 데칼 경계용)
- 생성 스크립트 `SourceArt/MapGen/Ground/build_ground.py`
  - Blender 없이 numpy만으로 돌린다: `python build_ground.py [Forest Field ...]`
  - 흙 바탕 위에 솔잎, 풀잎, 돌, 나무 조각을 하나씩 찍어 쌓는다. 겹침과 그림자는 높이맵에서 나온다.
  - 텍스처 크기의 1/3보다 큰 무늬는 넣지 않고(`MIN_CYCLES`), 타일 전체 밝기를 고르게 편다(`flatten`). 타일마다 큰 얼룩이 하나씩 있으면 멀리서 격자로 보이기 때문이다. 큰 변화는 머티리얼의 `Variation*`이 맡는다.
- UE로 다시 가져오기: 기존 텍스처를 덮어쓰는 임포트가 없으므로 다음 순서로 바꾼다.
  1. 임시 폴더에 임포트한다.
  2. 머티리얼과 인스턴스가 새 텍스처를 가리키게 바꾼다.
  3. 옛 텍스처를 지우고 새 텍스처를 원래 경로로 옮긴다.
  - 임포트 설정: `_N`은 sRGB 끄고 Normalmap, `_R`과 `_H`는 sRGB 끄고 Grayscale.
- 월드 좌표(XY)로 텍스처를 입히므로 바닥판이 여러 개여도 이음매가 없다. Landscape를 만들어도 그대로 쓴다.
- 박스 마스크로 박스 바깥은 들판, 안쪽은 숲 바닥이 된다(들판 달빛 마스크와 같은 원리). 경계는 노이즈로 들쭉날쭉하게 섞인다.
- 파라미터: `TileSize`(200cm), `BoxCenter`, `BoxHalfExtent`, `Softness`(500cm), `EdgeNoise`(1500cm, 경계 흔들림), `VariationScale`·`VariationStrength`(큰 얼룩으로 반복 무늬 완화), `Tint`
- 인스턴스: `MI_Ground_Main`(중심 0, 반 크기 420m. 들판 PCG 띠 안쪽 경계와 일치), `MI_Ground_NightPreview`(야간 미리보기 숲 구역)
- 적용: 메인 맵 `Ground_Placeholder`, 야간 미리보기의 모든 바닥판
- 숲 바닥 변형 층 (`Forest Layers` 그룹). 숲 바닥 위에 세 가지 바닥을 큰 얼룩 모양으로 섞는다.
  - `T_Ground_ForestLitter_*`: 두껍게 쌓인 솔잎, 낙엽, 나무껍질, 솔방울
  - `T_Ground_ForestMoss_*`: 이끼 카펫
  - `T_Ground_ForestRocky_*`: 땅에 박힌 어두운 돌, 윗면에 이끼
  - 얼룩 모양은 `T_MapGen_GrimeNoise`를 두 배율로 읽어 만든다. 경계는 각 층의 높이맵으로 정하므로 이끼 덩이와 돌이 경계 바깥으로 삐져나온다.
  - 파라미터: `LitterAmount`(0.35), `MossAmount`(0.3), `RockyAmount`(0.15)는 덮는 비율, `LayerScale`(0.12, 낮을수록 얼룩이 큼), `LayerContrast`(6, 경계 선명도), `LayerHeightBlend`(1.5)
  - 텍스처 샘플러가 많아져 모든 샘플러를 `Shared: Wrap`으로 바꿨다.
  - 네 번째 층 `Ground024`: 외부 스캔 텍스처 `/Game/MapGen/Source/Ground/Ground024/Ground024_2K_*`(Color, Normal, Roughness)를 쓴다. 숲 변형 층 맨 위에 덮인다.
    - 높이맵이 없어서 색 밝기를 높이 대신 써서 경계를 정한다(밝은 흙덩이가 경계 밖으로 나옴).
    - 얼룩은 같은 노이즈를 세 번째 위치(×0.83 + 0.71)에서 읽어서 다른 층과 겹치지 않게 했다.
    - 파라미터: `Ground024Amount`(머티리얼 기본 0.25, 덮는 비율. `MI_Ground_Main`은 1.0으로 해서 메인 맵 숲 바닥 전체가 Ground024다. 들판 띠는 그대로), `Ground024Scale`(0.5, 4m마다 한 번 반복. `Lv_Modules` 가운데 `Floor_Ground024`와 비슷한 크기), `Ground024Brightness`(0.5)

### 모듈 바닥 데칼 `M_MapGen_GroundDecal`

- 경로: `/Game/MapGen/Materials/M_MapGen_GroundDecal` (Deferred Decal, Translucent). 모듈 안의 작은 구역 바닥을 Landscape 위에 덧입힌다.
- 텍스처는 바닥 머티리얼처럼 월드 좌표(XY)로 입힌다. 그래서 데칼을 여러 개 겹쳐도 무늬가 이어진다.
- 경계 처리
  - 데칼 상자를 둥근 사각형으로 채운다.
  - 경계는 큰 노이즈(`T_MapGen_GrimeNoise`)와 텍스처 높이(`_H`)로 흐트러진다. 그래서 돌이나 나무 조각처럼 솟은 것이 흙보다 바깥까지 남는다.
- 파라미터
  - `BaseColor`, `Normal`, `Roughness`, `Height`, `TileSize`(200cm), `Tint`
  - `EdgeWidth`(0.35, 반 크기 대비 경계 폭), `EdgeNoise`(0.8), `HeightContrast`(1.2), `EdgeNoiseTiling`(0.15), `Opacity`
  - `MaxSlope`(50°): 이보다 가파른 면에서는 데칼이 사라진다. 면 방향은 화면 미분으로 구한다. 데칼 상자 안의 벽이나 소품 옆면에 무늬가 늘어져 찍히지 않게 하려는 것이다.
- `Tint`는 숲 바닥(평균 반사율 약 0.055)에 맞춘 값이다. 흙, 자갈, 톱밥은 원래 숲 부엽토보다 2~3배 밝아서, 그대로 두면 하얗게 떠 보인다.

| 인스턴스 | 바닥 | 텍스처 | 조정값 |
|---|---|---|---|
| `MI_GroundDecal_Dirt` | 다져진 흙길, 박힌 잔돌 | `T_Ground_Dirt_*` | `Tint` 0.6 |
| `MI_GroundDecal_Mud` | 진흙, 발자국, 웅덩이(물 고인 곳은 거칠기 낮음) | `T_Ground_Mud_*` | `EdgeWidth` 0.45, `Tint` 0.9 |
| `MI_GroundDecal_Gravel` | 부순 자갈, 기름 얼룩, 녹 조각 | `T_Ground_Gravel_*` | `HeightContrast` 1.6, `Tint` 0.5 |
| `MI_GroundDecal_Sawdust` | 톱밥 더미, 나무 조각(1~5cm), 껍질 | `T_Ground_Sawdust_*` | `Tint` 0.55 |

- 배치 방법
  - 모듈 레벨에 `DecalActor`를 놓고 Pitch -90으로 아래를 향하게 한다.
  - `DecalSize`
    - X: 투영 깊이의 절반. 지금은 80cm이다. 너무 깊으면 낮은 소품의 윗면까지 찍힌다.
      그래서 모듈 레벨의 소품 메시 컴포넌트는 모두 `Receives Decals`를 껐다(바닥판은 켜 둠). 새 소품을 놓을 때도 끌 것.
    - Y: 월드 Y 방향 반 크기
    - Z: 월드 X 방향 반 크기
  - 경계가 반 크기의 35% 안쪽부터 흐려지므로, 보이길 원하는 넓이보다 조금 크게 잡는다.
  - 겹치는 데칼은 `SortOrder`가 큰 쪽이 위에 그려진다.
  - 각 모듈 레벨의 `Ground` 폴더에 `GroundDecal_<이름>`으로 둔다.
- 1차 배치. 위치는 모듈 원점 기준 cm, 크기는 X×Y 반 크기다. Trampled와 Track은 길 데칼(`PathMode`, 아래)이라 길이/폭이 `PathRepeat`(7, 6)에 맞게 잡았다.

| 모듈 | 데칼 |
|---|---|
| 오두막 | Yard Dirt (50,0) 560×620, 문 앞 Path Trampled (1050,0) 700×100 |
| 우물 | Mud (0,0) 380×380, 디딤돌 Path Trampled (800,0) 700×100 |
| 발전기 | Yard Gravel (0,0) 650×620, Oil Mud (250,-150) 220×200 |
| 탈출구 | Road Gravel (0,0) 1000×480, Booth Gravel (-250,-450) 450×500 |
| 쓰레기장 | Yard Gravel (0,0) 1650×1650, Mud (300,-700) 350×300 |
| 벌목장 | Clearing Dirt (100,-100) 1100×1100, Sawdust (-650,800) 750×650, Track Track (1150,-650) 900×150 |
| 헛간 | Front Dirt (1750,0) 650×800, 우리 Pen Mud (75,-1500) 1050×650, Side Dirt (1400,1200) 700×450 |
| 폐교회 | 자갈길 Path Gravel (2100,0) 750×220, 계단 앞 Steps Dirt (1650,0) 300×350 |

- 확인용 배치 (`Lv_Modules`)
  - 데칼은 아래 "바닥 갤러리"에서 한꺼번에 볼 수 있다.
  - `Showcase_Floor_Modules`: 모듈 미리보기 아래에 깐 숲 바닥판이다. `Floor_Ground`와 겹쳐 깜빡이지 않도록 2cm 낮게 두었다.
  - 발전기와 탈출구 미리보기 `LI_Generator_M`(-6000,5000), `LI_Exit_L`(8000,4500)도 추가했다.
  - 슬롯 크기 표시용 `SlotPreview_*` 액터의 `Ground`(60m 판, 윗면 z=0)는 바닥판보다 2cm 위에 있다. 예전 임시 머티리얼 `MI_ForestSoilPine`이 바닥판을 덮어 일부가 칠해지지 않은 것처럼 보여서, `MI_Ground_Main`으로 바꿨다.

#### 길 데칼 (`PathMode`)
- `M_MapGen_GroundDecal`의 정적 스위치 `PathMode`를 켜면 월드 좌표 대신 데칼 UV로 텍스처를 입힌다. 바퀴 자국처럼 방향이 있는 무늬가 길을 따라 놓인다.
  - 길 방향은 데칼의 월드 X(`DecalSize` Z)다. 다른 방향이 필요하면 Yaw로 돌린다.
  - 폭 방향으로만 경계가 흐려지고, 양 끝은 마지막 몇 %에서만 흐려진다.
  - `PathRepeat`: 길 방향으로 텍스처가 반복되는 횟수. 길이 / 폭(= `DecalSize` Z / Y)에 맞추면 무늬가 늘어나지 않는다.

| 인스턴스 | 바닥 | 폭 | 조정값 |
|---|---|---|---|
| `MI_GroundDecal_Track` | 수레·차 길. 바퀴 자국 두 줄(지그재그 홈, 웅덩이), 가운데와 가장자리에 풀 | 3m | `PathRepeat` 6, `EdgeWidth` 0.4, `EdgeNoise` 1.3, `HeightContrast` 0.8, `Tint` 0.45 |
| `MI_GroundDecal_Trampled` | 사람이 밟아 다진 오솔길. 가운데 맨흙, 양옆 눌린 풀 | 2m | `PathRepeat` 7, `EdgeWidth` 0.55, `EdgeNoise` 1.2, `HeightContrast` 1.4, `Tint` 0.5 |

- 확인용: 아래 "바닥 갤러리" 3줄
- 정적 스위치를 쓰는 인스턴스는 셰이더를 따로 컴파일하므로, 처음 열 때 잠깐 검게 보일 수 있다.

### 실내 바닥 머티리얼 `M_MapGen_Floor`
- 경로: `/Game/MapGen/Materials/M_MapGen_Floor`. 건물 안 바닥 메시(큐브, 바닥판)에 직접 입히는 머티리얼이다.
- 메시 UV를 쓰지 않고 월드 XY로 입힌다. 그래서 바닥판을 늘리거나 여러 개 이어도 텍스처 크기가 그대로이고 이음매가 없다.
  - 노멀은 월드 공간으로 출력한다(`Tangent Space Normal` 끔). 위를 향한 바닥에서만 맞으므로 벽이나 경사면에는 쓰지 않는다.
- 파라미터: `BaseColor`, `Normal`, `Roughness`, `TileSize`(200cm), `Rotation`(도. 90이면 판자가 Y 방향으로 놓인다), `Tint`, `RoughnessScale`(1보다 작으면 젖은 바닥처럼 반들거림)

| 인스턴스 | 바닥 | 텍스처 | `Tint` |
|---|---|---|---|
| `MI_Floor_Planks` | 낡은 나무 판자. 타일당 10장, 엇갈린 이음, 틈, 못 | `T_Ground_Planks_*` | (0.55, 0.5, 0.45) |
| `MI_Floor_Concrete` | 콘크리트. 골재, 패인 곳, 이끼 낀 균열, 기름 얼룩, 2m마다 줄눈 | `T_Ground_Concrete_*` | 0.5 |
| `MI_Floor_Flagstone` | 판석. 엇갈린 5줄, 깨진 모서리, 흙과 이끼 낀 틈 | `T_Ground_Flagstone_*` | 0.5 |

- 확인용: 아래 "바닥 갤러리" 4줄
- 모듈 적용
  - 오두막: `SM_Cabin_Floor`의 0번 슬롯(`M_Wood`, 마루판)에 `MI_Floor_Planks`
  - 헛간: `Barn_01`(`SM_Barn_Main`)의 3번 슬롯(`M_Concrete`, 바닥 상자만 씀)에 `MI_Floor_Concrete`
    - 바닥 상자 옆면은 4번 슬롯 `M_ConcreteSide`(메시 기본값 `MI_Exit_Concrete`, UV 기준)로 나눴다. `MI_Floor_Concrete`는 위에서 투영해 옆면이 세로로 늘어나기 때문(탈출구 기단과 같은 방식)
  - 폐교회: 바닥 슬롯 `M_StoneDark`를 부벽도 같이 쓰므로, 바닥 위에 1cm 두께 판을 덮었다. `Ground` 폴더의 `Floor_Nave`(0,0) 2080×980, `Floor_Tower`(1350,0) 380×380, 윗면 z=11, `MI_Floor_Flagstone`. 충돌과 그림자는 껐다(밑의 원래 바닥이 충돌을 맡음).
  - 발전기, 탈출구는 건물 바닥이 없어 적용하지 않았다.

### 바닥 갤러리 (`Lv_Modules`)
- `Showcase/FloorGallery` 폴더, X 0~5000 / Y 16000~19000. 바닥 하나당 8×8m 판, 이름표를 붙였다.
  - 1줄(Y 16000) 숲 바닥 층: Forest, Field, ForestLitter, ForestMoss, ForestRocky, Ground024
  - 2줄(Y 17000) 모듈 데칼: Dirt, Mud, Gravel, Sawdust
  - 3줄(Y 18000) 길 데칼: Track, Trampled (실제 비율 그대로)
  - 4줄(Y 19000) 실내 바닥: Planks, Concrete, Flagstone
- 숲 바닥 층은 한 머티리얼 안에서 섞이므로, 층 하나만 보이게 한 확인용 인스턴스 `/Game/MapGen/Materials/Instances/Showcase/MI_Show_Ground_*`(부모 `MI_Ground_Main`)를 썼다. Field는 숲 상자를 1km 떨어진 곳으로 옮겨서 들판만 보이게 했다.

### 바닥 텍스처 목록 (`build_ground.py`)
- `python build_ground.py <이름...>`으로 원하는 것만 다시 만든다.

| 이름 | 쓰임 |
|---|---|
| `Forest`, `Field` | `M_MapGen_Ground` 기본 바닥 |
| `ForestLitter`, `ForestMoss`, `ForestRocky` | `M_MapGen_Ground` 숲 변형 층 |
| `Dirt`, `Mud`, `Gravel`, `Sawdust` | 모듈 바닥 데칼 |
| `Track`, `Trampled` | 길 데칼(`PathMode`). 길 방향이 텍스처 U |
| `Planks`, `Concrete`, `Flagstone` | 실내 바닥 `M_MapGen_Floor` |

- 돌 모양 함수 `stone()`은 꼭짓점 수 `sides`가 1, 2이면 네모나 쐐기 모양이 생겨서 0(둥근 돌)으로 처리한다. 그래서 `Dirt`와 `Concrete`를 다시 만들었다.

### 공용 공포 머티리얼 `M_MapGen_Horror`

- 경로: `/Game/MapGen/Materials/M_MapGen_Horror`. 모듈 머티리얼은 이것의 인스턴스로 만든다.
- 텍스처 파라미터: `BaseColor`, `Normal`, `Roughness`, `Tiling` (UV 1 = 1m 기준), `Tint`, `Desaturation`, `NormalStrength`
- 메시 로컬 높이 기반 습기 얼룩: `GrimeHeight`(cm), `GrimeStrength`, `GrimeFalloff`, `GrimeColor`, `Wetness`(얼룩 부분 광택), 분포는 `GrimeNoise` 텍스처로 흩뜨린다
- 이끼: `MossAmount`, `MossThreshold`, `MossColor`. 실내용 인스턴스는 `MossAmount` 0
- 로컬 높이를 쓰므로 메시 원점이 지면(z=0)에 있어야 의도대로 나온다.
- 텍스처는 Blender에서 절차적으로 생성했다. 원본은 `SourceArt/MapGen/<모듈명>/Textures`, 공용은 `SourceArt/MapGen/Shared`

### 건물 외벽 머티리얼 `M_MapGen_Wall` (POM)

- 경로: `/Game/MapGen/Materials/M_MapGen_Wall`. `M_MapGen_Horror`를 복제하고 엔진 함수 `ParallaxOcclusionMapping`(시차 매핑)을 넣었다. BaseColor·Normal·Roughness가 POM이 밀어낸 UV로 샘플링되어 벽돌·돌이 실제로 튀어나와 보인다. 습기·이끼 등 나머지 파라미터는 `M_MapGen_Horror`와 같다.
- 추가 파라미터(그룹 `Parallax`): `Height`(높이 텍스처), `HeightDepth`(요철 깊이 cm), `POMMinSteps` 8, `POMMaxSteps` 32. `Tiling` 기본값은 0.5(텍스처 한 장 = 2m, 실제 크기)
- 텍스처: `SourceArt/MapGen/Walls/build_walls.py` → `/Game/MapGen/Walls/Textures/T_Wall_<이름>_{BC,N,R,H}` (2048px, 2m 타일). `python build_walls.py <이름...>`으로 원하는 것만 다시 만든다.

| 인스턴스 | 내용 | `HeightDepth` |
|---|---|---|
| `MI_Wall_Brick` | 붉은 벽돌, 길이쌓기. 색 편차, 깨진 모서리, 깊은 줄눈, 그을음·백화, 빠진 벽돌 | 3.0 |
| `MI_Wall_Plaster` | 회반죽이 크게 벗겨져 어두운 벽돌이 드러난 벽. 회반죽은 1.8cm 두께, 잔금 | 4.4 |
| `MI_Wall_CMU` | 콘크리트 블록 40×20cm. 거친 표면, 구멍, 금 간 블록 | 1.5 |
| `MI_Wall_Ashlar` | 다듬은 석재. 25~40cm 단, 40~100cm 블록, 부푼 면, 닳은 모서리, 지의류 | 4.0 |
| `MI_Wall_Rubble` | 막돌 쌓기. 크기·색이 다른 들돌과 두꺼운 회반죽 줄눈, 이끼 | 3.3 |
| `MI_Wall_BarnRed` | 표면용. 바랜 붉은 페인트가 결을 따라 벗겨져 회색 나무가 드러남, 옹이, 못 구멍 | 1.0 |
| `MI_Wall_WoodGrey` | 표면용. 칠 안 된 회색 고재, 무른 결이 패여 나이테가 도드라짐, 갈라짐, 옹이, 녹 번진 못 구멍 | 1.0 |
| `MI_Wall_Corrugated` | 골함석(골 76mm, 깊이 18mm, 골이 세로). 겹친 이음, 나사 줄과 흘러내린 녹, 아연 백화 | 2.1 |
| `MI_Wall_HewnLog` | 표면용. 껍질 벗기고 도끼로 다듬은 통나무 면, 결 따라 깊은 갈라짐, 이끼 | 1.7 |

- 표면용(판자·통나무)은 이음매 없는 표면이라 헛간 판자처럼 하나하나 모델링된 부재에 입힌다. 결은 U 방향(`Builder.box`가 긴 변을 U로 잡으므로 부재 길이 방향)이다.

- 갤러리: `Lv_Modules`의 `Showcase/Walls` 폴더, Y −22000 줄 X −6000~−400(700 간격, 9장)에 4×3m 견본 벽 `SM_Wall_SamplePanel`(`build_panel.py`, 미터 UV)과 이름표, 바닥판 `WallShow_Ground`.
- 메시 UV가 미터 단위(UV 1 = 1m)이고 V가 세로여야 무늬가 바르게 나온다. `Builder.box`는 기본적으로 가장 긴 변을 U로 잡고 상자마다 UV를 무작위로 어긋나게 하므로, 벽에 쓸 상자는 `box(..., world_uv=True)`로 만든다. 그러면 옆면은 U = 벽 방향 위치, V = 높이(미터)가 되어 이웃 상자끼리 무늬가 이어진다(회전 `rot`은 무시).
- 적용: 폐교회 본당 `MI_Wall_Rubble`, 종탑 `MI_Wall_Ashlar`. 헛간 `SM_Barn_Main`·`SM_Barn_Door`의 `M_BarnWall` 슬롯(판자벽, 문짝) `MI_Wall_BarnRed`, `M_BarnTrim` 슬롯(기둥, 보, 문틀) `MI_Wall_WoodGrey`. 오두막 `SM_Cabin_Walls`의 `M_Log` 슬롯 `MI_Wall_HewnLog`(통나무 UV가 길이 방향 1UV = 1m라 그대로 맞음). 메시 슬롯 기본값만 바꿨고 레벨은 그대로다. 예전 `MI_Barn_Wall`, `MI_Cabin_Log`는 남아 있다. 사일로 `SM_Barn_Silo`의 `M_Metal` 슬롯(몸통) `MI_Wall_Corrugated`: 원기둥 UV는 U가 높이라 골이 수평으로 둘러 감긴다(실제 사일로와 같음). 대신 텍스처의 녹 흘러내림이 옆으로 누운다.

### 제작된 모듈

| 모듈 | 등급 | 경로 | 상태 | 비고 |
|---|---|---|---|---|
| 오두막 | S | `/Game/MapGen/Modules/Cabin/Lv_Cabin_S01` | 1차 모델 | 통나무 오두막(본체 6×8m, 30° 박공지붕, 용마루 약 4.1m). 문은 +X 방향이고 따로 분리된 메시(`SM_Cabin_Door`, 경첩이 원점)라 열린 상태로 배치. 메시는 `Modules/Cabin/Meshes`에 있고 UCX 충돌 포함. 머티리얼은 `M_MapGen_Horror` 기반(아래 참고). 서쪽 창 아래 책상은 `SM_Prop_Desk`(아래 공용 소품 참고), 나머지 실내 가구와 외부 소품은 아직 그레이박스 |
| 쓰레기장 | M | `/Game/MapGen/Modules/Junkyard/Lv_Junkyard_M01` | 1차 모델 | 둘레 ±17m에 함석·판자 울타리를 두르고 각 면에 틈 2~3곳(쓰러진 패널 포함). 안쪽: 컨테이너(문 열림, 내부 진입 가능), 폐차 5대(1대는 겹쳐 쌓임, 1대는 옆으로 누움), 고철 더미 3(중간 디테일로 다시 깎음: 녹 부스러기 둔덕 위에 찌그러진 드럼통·타이어·휠·함석판·휜 파이프·H빔·차 문짝·보닛·세탁기·철근·팔레트 판자를 흩뿌림, A 약 1.5만·B 약 1.1만 삼각형, 생성 스크립트 `SourceArt/MapGen/Junkyard/build_junk.py`, 재질 `MI_Lib_*`), 드럼통 10, 타이어 11, 냉장고 2, 팔레트 6. 소품 메시 10종은 `Modules/Junkyard/Meshes`에 있고 다른 모듈에서도 재사용 가능. 칠한 금속은 액터별 오버라이드(0번 슬롯)로 색을 바꿈. 폐차·타이어·드럼통은 중간 디테일로 다시 깎음(폐차: 바퀴 아치가 열린 차체, 열린 보닛, 금 간 앞유리와 깨진 옆유리, 문 틈·손잡이·사이드미러, 범퍼·그릴·전조등, 실내 시트·대시보드·핸들, 녹 번진 문턱, 바람 빠진 앞바퀴, 약 6천 삼각형 / 타이어: 트레드와 옆면 글자 띠 / 드럼통: 굴림 테, 찌그러짐, 마개 2개). 슬롯 순서와 크기·피벗은 그대로이고, 레벨의 `MI_Junk_*` 오버라이드는 같은 색의 `MI_Lib_*`로 옮김(타이어·드럼통을 쓰는 헛간·발전기·탈출구·우물·벌목장·시작 모듈 포함). 생성 스크립트 `SourceArt/MapGen/Junkyard/build_junk.py` |
| 헛간 | L | `/Game/MapGen/Modules/Barn/Lv_Barn_L01` | 1차 모델 | 꺾인 박공지붕(갬브럴) 헛간, 20×12m, 용마루 9.6m, 1층. 정면(+X) 큰 미닫이문 개구부(한 짝은 열림, 한 짝은 떨어져 누움)와 건초 반입구, 뒤쪽 쪽문. 바랜 붉은 판자벽에 빠진 판자, 녹슨 함석지붕에 빠진 함석. 안쪽은 통로 양옆 가축 칸막이와 사각 건초 더미. 바깥: 사일로(14m), 울타리 우리(문 하나 쓰러짐)와 물통, 원형 건초, 트랙터, 건초 수레, 쓰레기장 소품 재사용. 소품 6종은 중간 디테일로 다시 깎음(트랙터: 둥근 보닛·그릴·러그 타이어·펜더·3점 링크, 약 1.5만 삼각형 / 수레: 판자 바닥·바퀴살 나무바퀴·사각 건초 4개, 약 1.4만 / 사각 건초: 압축 덩어리 10개와 끈 / 원형 건초: 바닥이 눌린 회전체와 끈 / 물통: 둥근 끝 아연 탱크, 속이 빔 / 울타리: 깎은 기둥과 쪼갠 가로대). 재질은 `MI_Lib_*` 메시 9종은 `Modules/Barn/Meshes`, 생성 스크립트 `SourceArt/MapGen/Barn/build_barn.py` |

- 헛간 손상·충돌 정리 (2026-11-13)
  - 판자벽 손상: 예전에는 손상 판자를 통째로 빼서 바닥부터 처마까지 세로 틈이 났다. 이제 손상 판자는 부서진 모양으로 남는다
    - 아래쪽이 차여 뚫리고 문턱에 짧은 토막이 남음
    - 가운데 한 토막이 빠짐(길이 2m 넘는 판자만)
    - 처마 밑 윗부분이 뜯김
    - 짧아짐
    - 창 아래처럼 70cm 안 되는 토막만 통째로 빠진다
    - 부러진 끝은 들쭉날쭉한 톱니 모양. 덧댄 쫄대(batten)는 남은 부분에만 붙는다
    - 손상 모양은 별도 난수 `DMG = random.Random(9)`에서 뽑아 기존 `rnd` 순서를 바꾸지 않는다. 그래서 같은 스크립트로 문·울타리 등 다른 헛간 메시를 다시 뽑아도 모양이 그대로다
  - 창·쪽문 같은 작은 개구부(폭 3m 미만)에 문틀 판(`M_BarnTrim`)을 둘렀다. 큰 미닫이문 개구부는 원래 기둥과 인방이 있다
  - 충돌: 안쪽 칸막이 가로대만 있고 칸 문(8개)과 통로 쪽 기둥(10개)에는 없었다. 둘 다 UCX를 추가했다(UCX 21 → 39개)
  - 바깥에 떨어진 문짝 `Door_02`가 한쪽 끝만 땅에 닿고 기울어 떠 있었다. 바닥에 납작하게 눕혔다(pitch −90, z 2.8)
  - 다시 뽑기: `SM_Barn_Main`만 내보낼 때는 `rnd = random.Random(2024); random.seed(2024)` 뒤 `build_barn(rnd)`, `export_fbx("SM_Barn_Main", ...)`. UE에 다시 넣은 뒤 슬롯 재질(`M_ConcreteSide` 포함)과 라이트맵 해상도 64를 되살린다
| 우물 | S | `/Game/MapGen/Modules/Well/Lv_Well_S01` | 1차 모델 | 돌을 쌓은 우물(지름 약 1.8m, 높이 0.9m, 돌은 모서리를 고르지 않게 깎은 막돌). 안쪽은 새까만 구멍, 깨진 판자 뚜껑, 두 기둥 위 박공지붕(판자 한 장 빠짐)과 손잡이 달린 도르래 축, 우물 속으로 늘어진 밧줄. 주변: 넘어진 두레박, 반지름 5.2m 말뚝 울타리(+X 입구와 무너진 틈 2곳, 기운 칸과 쓰러진 칸), 디딤돌 길, 쓰러진 통나무, 그루터기, 드럼통, 바위. 메시 5종은 `Modules/Well/Meshes`, 생성 스크립트 `SourceArt/MapGen/Well/build_well.py`. 중간 디테일로 다시 깎음(우물: 막돌 쌓기, 기둥 가새, 팔각 축과 쇠 손잡이, 축에 감긴 밧줄, 겹쳐 댄 지붕 판자와 박공 판, 띠장 댄 뚜껑, 약 8천 삼각형 / 두레박: 통널 14장과 쇠테 2줄, 손잡이 / 울타리: 뾰족한 살, 빠진 살 1개와 부러진 살 1개 / 통나무: 부러진 끝의 나뭇결 조각, 가지 / 디딤돌: 둥글게 닳은 납작돌). 재질은 나무 `MI_Lib_Wood`, 밧줄 `MI_Lib_Rope`, 쇠 `MI_Lib_Iron` |
| 벌목장 | M | `/Game/MapGen/Modules/Logging/Lv_Logging_M01` | 1차 모델 | 숲을 베어 낸 빈터에 잘린 그루터기 30개(3종: 평평하게 잘림, 부러져 쪼개진 조각이 남은 굵은 것, 비스듬히 잘림. 숲 나무 굵기에 맞춘 반지름 0.65~1m, 뿌리가 땅을 움켜쥠)를 흩뿌림. 앞이 트인 연장 헛간(작업대, 톱날), 녹슨 원형톱 작업대와 톱밥 더미, 통나무 더미 2, 긴 통나무 4, 통나무 실은 트레일러, 통나무 받침대, 도끼가 꽂힌 장작 받침. +X 쪽 통로는 비워 둠. 메시 11종은 `Modules/Logging/Meshes`, 생성 스크립트 `SourceArt/MapGen/Logging/build_logging.py`. 중간 디테일로 다시 깎음(그루터기: 골진 나무껍질과 뿌리 돌기, 평평한 것은 찢긴 경첩 섬유 띠, 부러진 것은 높은 나무 가시, 비스듬한 것은 기운 단면 / 통나무: 양끝 나이테 단면, 잘린 가지 / 연장 헛간: 골함석 지붕(한 장 빠지고 한 장 밀려남), 서까래·도리·가새, 덧댄 판자벽, 작업대·바이스·톱날·톱·도끼·기름통, 약 9천 삼각형 / 원형톱: 판자 상판, 톱니 날·덮개, 냉각핀 모터와 벨트 / 트레일러: H빔 프레임, 버팀목과 말뚝, 판스프링 2축 4바퀴, A형 견인봉과 받침 다리, 통나무와 묶음 사슬 / 장작 받침: 도끼, 쪼갠 장작 / 톱질 모탕: X자 다리, 통나무에 꽂힌 활톱 / 톱밥 더미: 나뭇조각). 재질은 나무 `MI_Lib_Wood`, 쇠 `MI_Lib_Rust`·`MI_Lib_Iron`, 칠 `MI_Lib_PaintGreen`. `SM_Log_Long`은 숲·빈터 모듈에서도 씀 |
| 폐교회 | L | `/Game/MapGen/Modules/Church/Lv_Church_L01` | 1차 모델 | 돌로 쌓은 본당(22×11m, 처마 7.8m, 용마루 13.5m)과 정면(+X) 종탑(20m, 첨탑과 철 십자가, 꼭대기 30m). 양옆 벽에 뾰족 아치 창 5개씩, 제단 쪽 박공에 큰 창. 남쪽(-Y) 벽 일부가 들쭉날쭉 무너졌고 지붕은 절반 이상 내려앉아 서까래만 남음. 종탑 아래 정문(문짝 하나 열림, 하나 떨어져 누움)과 계단. 내부: 신도석 10개(일부 쓰러지고 부서짐), 제단과 나무 십자가, 무너진 벽 아래 돌무더기와 들보, 떨어진 종. 바깥: 묘지(비석 3종 40기, 기울어진 것 포함), 철제 울타리 둘레(+X 입구, 빠지거나 쓰러진 칸), 자갈길, 고사목. 소품 9종은 중간 디테일로 다시 깎음(신도석: 곡선 옆판·둥근 좌석·등판 3장·책 선반, 부서진 것은 꺾여 처진 조각과 나뭇조각 / 제단: 2단 단상, 아치 패널 3개, 상판, 나무 십자가, 촛대 / 비석: 둥근 머리 비석과 봉분 테두리·금 간 덮개돌, 끝이 퍼진 십자가, 계단 받침 오벨리스크 / 철제 울타리: 돌 기둥과 창끝 살, 빠진 살 2개 / 돌무더기: 둔덕 위 깬 돌·부러진 서까래·슬레이트 / 종: 속이 빈 회전체 종, 추, 나무 헤드스톡, 약 3천 삼각형). 재질은 `MI_Lib_*`(신도석 WoodDark, 제단 StoneDark·WoodDark·Bronze, 비석 Stone, 울타리 Iron·StoneDark, 종 Bronze·WoodDark·Iron). 떨어진 종은 본당 벽에 묻혀 있어 종탑 바닥(1330,-90)으로 옮김. 메시 11종은 `Modules/Church/Meshes`, 생성 스크립트 `SourceArt/MapGen/Church/build_church.py`. 외벽: 본당 벽(슬롯 `M_Stone`)은 `MI_Wall_Rubble`, 종탑 벽(슬롯 `M_WallTower`)은 `MI_Wall_Ashlar`. 벽 상자는 `world_uv`로 만들어 40cm 기둥 사이에서 무늬가 이어진다 |
| 숲 | S/M/L | `/Game/MapGen/Modules/Forest/Lv_Forest_{S01,M01,L01}` | 1차 모델 | 슬롯을 주변 숲처럼 채우는 "빈 자리" 모듈. `PCG_Forest`와 같은 밀도(30㎡당 1그루, 간격 3.5m, V3 나무 5종을 가문비 35·소나무 25·부러진 나무 15·그루터기 15·고사목 10 비율로, 20~40cm 묻음, 크기 0.85~1.15), 쓰러진 통나무 1/2/3개, 바위(120㎡당 1개). 아이템 영역 없음. 액터 수 S 22, M 72, L 156 |
| 공터 | S/M/L | `/Game/MapGen/Modules/Clearing/Lv_Clearing_{S01,M01,L01}` | 1차 모델 | 숲 속 빈터. 가운데 근처에 꺼진 모닥불 자리(작은 돌 8개 원, 탄 나뭇가지 3개, 그을린 바닥·밟힌 풀 데칼), 바깥 28% 띠에만 숲의 12% 밀도로 나무를 둬서 숲으로 이어짐. 그루터기 2/3/5, 쓰러진 통나무 1/1/2, 작은 바위 3/5/8, 풀 덤불(14㎡당 1개). 아이템 영역 1곳(모닥불 옆) |

- 숲·공터 미리보기: `Lv_Modules`의 Y −17000 줄(기존 갤러리 남쪽)에 Level Instance 6개(`LI_Forest_L/M/S`, `LI_Clearing_S/M/L`)와 바닥판 `Showcase_Floor_ForestClearing`. 그 동쪽 (23000, −17000)에 시작 모듈 `LI_Start_M`

### 숲 나무 에셋 (잎 없음)
- 북유럽 침엽수림 느낌의 죽은 나무 5종을 Blender에서 절차적으로 만들었다. 원본은 `SourceArt/MapGen/Forest/Forest_Trees.blend`, 메시는 `/Game/MapGen/Forest/Meshes`에 있다. 모두 Nanite를 켰다.

| 메시 | 높이 | 삼각형 | 특징 |
|---|---|---|---|
| `SM_Forest_Spruce_A` | 42m | 8.3k | 기본 가문비. 9m부터 층층이 처진 마른 가지 |
| `SM_Forest_Broken_B` | 29m | 7.7k | 27m에서 부러진 꼭대기, 쪼개진 나무 조각. 8m부터 가지 |
| `SM_Forest_Pine_C` | 40m | 4.6k | 아래 27m는 맨줄기, 위쪽만 가지(소나무형) |
| `SM_Forest_Snag_D` | 22m | 2.1k | 아주 굵은 고사목(밑동 지름 약 2.2m), 가지 없이 그루터기만 |
| `SM_Forest_Stump_E` | 3m | 0.2k (V3 4.2k) | 부러진 그루터기. V3는 2026-11-12에 `build_stumps.py`의 썩은 그루터기로 바꿈(아래 "그루터기") |

- 가지를 높이 달아서, 눈높이에서 올려다보면 가지와 꼭대기가 어둠과 안개에 묻혀 끝이 보이지 않는다. 손전등 범위(약 10m) 안에는 줄기와 마른 가지 그루터기만 들어온다.
- 생성 스크립트: `SourceArt/MapGen/Forest/build_trees.py`. `TREES` 목록의 높이(H), 밑동 반지름(R0), 가지 시작 높이(br_from), 가지 길이(lmax)를 바꾸고 Blender에서 다시 실행하면 같은 모양으로 다시 만들어진다.
- 줄기는 밑동 지름 약 1.7~2.2m이고, 밑동이 뿌리 쪽으로 넓게 퍼진다. 충돌은 줄기에만 UCX 박스로 넣었다(가지는 충돌 없음).
- 머티리얼: `MI_Forest_Bark`(세로 골이 깊은 어두운 회갈색 껍질, 지면 1.6m까지 이끼·습기), `MI_Forest_EndGrain`(부러진 단면의 나이테). 둘 다 `M_MapGen_Horror` 기반
- 시험 숲: `Lv_NightPreview`의 `ForestTest` 폴더에 45그루를 손으로 흩뿌렸다(최소 간격 3.5m). 확인용 손전등 `Night/Preview_Flashlight_Grove`
- 잎(침엽)은 아직 없다. 추가할 때는 가지 끝에 카드 메시를 붙이는 방식을 검토한다.
- 메인 맵 배치: 아래 "숲 PCG `PCG_Forest`"

#### V2 (매끈한 줄기 + 새 껍질, 비교 중)
- 같은 5종을 덜 각지게 다시 만든 `SM_Forest_*_V2`. 원본 블렌드 파일은 V1과 같다(`build_all(2)`, `export_all(2)`). `build_all(1)`로 만든 V1은 그대로 유지된다.
- 바뀐 점: 줄기 둘레 40분할(V1 22), 높이 간격 25cm(V1 50cm), 줄기 휘어짐과 가지 굽음을 부드러운 곡선으로, 스무스 셰이딩(50° 이상 각은 날카롭게 유지)
- 삼각형: Spruce 151k, Broken 65k, Pine 50k, Snag 7.7k, Stump 0.6k (Nanite)
- 껍질: `build_bark_v2()` → `T_Forest_BarkV2_BC/N/R`, `MI_Forest_BarkV2`(Tiling 0.55, 한 장 약 1.8m). 위로 길쭉한 비늘판이 붉은 갈색 틈으로 갈라진 침엽수 껍질
- V3: V2 메시를 UE에서 복제한 `SM_Forest_*_V3`에 더 어두운 껍질 `MI_Forest_BarkV3`를 씌운 것. 노멀·러프니스는 V2와 같고 색만 `T_Forest_BarkV3_BC`(`build_bark_v2("BarkV3", 0.50, (0.30, 0.28, 0.26))`, 전체 밝기 0.72→0.50, 판 윗면의 바랜 회색도 어둡게)
- 비교: `Lv_Modules`의 `Showcase/TreeCompare` (V1 Y=24000, V2 Y=26500, V3 Y=29000). `PCG_Forest`는 V3를 쓴다.

#### 그루터기 (2026-11-12 다시 만듦)
- 공용 생성기 `SourceArt/MapGen/Forest/build_stumps.py`의 `make_stump(name, seed, R, h, kind, bark, wood, flare, fungus)`. 숲 그루터기와 벌목장 그루터기가 함께 쓴다. 피벗은 지면 중심이고 줄기는 지면 아래 25cm부터 시작한다. 재질 슬롯은 껍질, 나무 2개뿐이라 UE 재질은 그대로다.
- 공통: 뿌리 쪽으로 퍼지는 판근(4~6갈래), 판으로 갈라진 깊은 껍질 골, 껍질이 벗겨져 나무가 드러난 상처 1곳(가장자리가 뜯겨 위로 좁아짐), 단면보다 살짝 솟은 껍질 테, 판근에서 나와 땅을 기다 파고드는 뿌리(일부는 갈라짐), 선반 버섯(`fungus` 개수)
- 잘린 모양(`kind`): `flat` 전기톱 벌목(받침 베기와 뒤 베기 사이 3~6cm 턱, 턱을 따라 찢긴 섬유), `slant` 비스듬히 잘림, `snap` 쓰러지며 부러짐(가운데로 낮아지는 거친 단면, 한쪽에 몰린 긴 가시, 테두리의 껍질 조각), `rotten` 오래 썩은 부러진 그루터기(톱니 같은 테두리, 속이 썩어 깊이 40~60cm 빈 구멍, 가시)
- `SM_Log_StumpA/B/C`: `build_logging.py`의 `stump()`가 `make_stump`를 부른다(A flat R80 h60 버섯 1, B snap R100 h90, C slant R65 h70). 크기와 피벗은 예전 그대로라 배치는 바꾸지 않았다. 예전 함수 `stump_v1`도 먼저 돌리고 버리는데, 다른 벌목장 메시의 난수 순서를 예전과 똑같이 유지하기 위해서다. 삼각형 약 3.6~4k
- `SM_Forest_Stump_E_V3`: `build_trees.py`의 `stump_v2()`(rotten, R75 h105, 버섯 2). FBX는 `SM_Forest_Stump_E_V2.fbx`이고 UE에서는 `_V3` 에셋에 넣는다(V1과 UE의 `_V2` 에셋은 예전 모양 그대로). Nanite, 삼각형 약 4.2k. 충돌은 몸통 UCX 1개(예전에는 4.8m 높이 박스였다)
- 다시 넣는 법: UE에서 에셋을 지우고 같은 이름으로 가져온 뒤 재질·LightMapResolution·Nanite를 되돌린다. 참조하는 레벨과 `PCG_Forest`는 경로로 찾으므로 그대로 새 메시를 쓴다(그 패키지들이 열려 있지 않을 때 지울 것)

### 숲 바위 에셋
- 숲에 흩뿌릴 화강암 바위 5종. Blender에서 절차적으로 만들었다. 원본은 `SourceArt/MapGen/Forest/Forest_Rocks.blend`, 메시는 `/Game/MapGen/Forest/Meshes`에 있다. 모두 Nanite를 켰다.

| 메시 | 크기(가로×세로×높이) | 특징 |
|---|---|---|
| `SM_Forest_Boulder_A` | 3.4×2.9×2.5m | 둥근 큰 바위 |
| `SM_Forest_Boulder_B` | 4.4×2.9×1.9m | 납작하고 긴 바위, 윗면이 평평함 |
| `SM_Forest_Rock_C` | 1.5×1.25×1.15m | 중간 바위 |
| `SM_Forest_Rock_D` | 0.6×0.5×0.45m | 작은 돌 |
| `SM_Forest_RockPile_E` | 약 3×2.5m | 바위 5개 무더기 |

- 피벗은 바닥 중앙. 메시 아래쪽 10~35cm가 피벗보다 아래로 내려가 있어서 Z=0에 놓으면 땅에 박힌 것처럼 보인다(경사지에 놓아도 틈이 덜 생긴다).
- 충돌은 바위마다 UCX 볼록 껍질 1개, 무더기는 5개.
- 생성 스크립트: `SourceArt/MapGen/Forest/build_rocks.py`. `ROCKS`/`PILE` 목록의 크기, 시드, 깎는 면 수(cuts)를 바꾸고 Blender에서 다시 실행하면 같은 규칙으로 다시 만들어진다. 텍스처(`T_Forest_Rock_BC/N/R`, 한 장이 2m)도 같은 스크립트로 만든다.
- 머티리얼: `MI_Forest_Rock`(`M_MapGen_Horror` 기반). 지면 0.6m까지 때, 윗면에 이끼, 습기 0.5
- 확인용 배치: `Lv_Modules`의 `Module_Forest/Rocks` 폴더(PlayerStart 북쪽)

### 공용 소품
- 여러 모듈에서 함께 쓰는 실내 소품. 원본은 `SourceArt/MapGen/Props`, 메시는 `/Game/MapGen/Props/Meshes`, 텍스처는 `/Game/MapGen/Props/Textures`.

| 메시 | 크기(가로×세로×높이) | 특징 |
|---|---|---|
| `SM_Prop_Desk` | 140×70×76cm | 오래된 원목 책상. 앞면(서랍 쪽)이 −Y. 왼쪽 서랍장 3칸(가운데 칸은 13cm 열림), 가운데 넓은 서랍, 오른쪽은 가늘어지는 사각 다리. 판자 4장 상판, 황동 손잡이와 열쇠구멍. 상판 윗면은 높이 76cm에서 평평해서 아이템 영역을 올릴 수 있다 |
| `SM_Prop_Crate_A` | 80×60×62cm | 틀을 짠 나무 운송 상자. 틈이 있는 가로 판자, 바깥쪽 테두리 각재와 면마다 대각선 보강재, 못 머리, 바닥에 받침목 2개. 뚜껑 판자가 평평해서(62cm) 아이템을 올리거나 다른 상자를 쌓을 수 있다 |
| `SM_Prop_Crate_B` | 60×45×46cm | 작은 상자. 앞면(−Y) 판자 하나가 부서져 안이 보인다 |
| `SM_Prop_SupplyChest` | 110×55×48cm | 칠한 강철 장비함(시작 모듈 보급 상자). 앞면(−Y)에 걸쇠 2개와 열린 자물쇠, 양옆 손잡이, 뒤 경첩, 바닥 받침 2개. 뚜껑 윗면이 평평해서(48cm) 아이템을 올린다. 머티리얼 `MI_Prop_SupplyPaint`(올리브색), 철물은 `MI_Junk_Rust`. 생성 스크립트 `build_supply.py`(Blender 백그라운드 실행 가능). 충돌은 UCX 박스 1개 |
| `SM_Prop_SellHopper` | 126×157×228cm (뚜껑을 연 높이, 테두리는 120cm) | 판매용 깔대기. `ASellMachineActor`가 이 메시를 쓰고, `Lv_Exit_L01`의 패드 동쪽(`Exit_SellHopper`, (770, 230), 패드를 바라봄)에 놓였다. 다리 4개로 선 아연도금 사각 호퍼, 뒤(+Y) 가장자리에 경첩으로 열린 뚜껑, 앞면(−Y)에 노란 표지판 자리. 아래 사각 목이 녹슨 관으로 이어져 바닥 플랜지 속으로 들어간다. 슬롯 `M_Galv`→`MI_Lib_Galv`, `M_Iron`→`MI_Lib_Iron`, `M_Rust`→`MI_Lib_Rust`, `M_Hazard`→`MI_Exit_PaintYellow`, `M_Black`→`MI_Lib_Rubber`. 생성 스크립트 `build_hopper.py`. 충돌은 UCX 박스 2개(몸체, 열린 뚜껑) |
| `SM_Prop_LampPole_Wood` | 202×180×745cm | 나무 전봇대 갓등. 살짝 기운 타르칠 전봇대, 애자 4개가 달린 가로대와 끊어진 전선, 발판, 분전함. 꺾인 철관 팔 끝에 녹색 법랑 갓과 전구가 +X 쪽으로 매달린다. 슬롯 `M_Wood`→`MI_Lib_WoodDark`, `M_Iron`→`MI_Lib_Iron`, `M_Rust`→`MI_Lib_Rust`, `M_Paint`→`MI_Lib_PaintGreen`, `M_Glass`→`MI_Lib_PaintCream`, `M_Black`→`MI_Lib_Rubber`, `M_Bulb`→`MI_Lamp_BulbWarm`. 전구 위치(로컬) (150, 0, 560). 충돌은 기둥 UCX 1개 |
| `SM_Prop_Chair` | 44×46×96cm | 나무 의자. 앞면 −Y, 등받이는 +Y로 6° 젖혀짐. 앉는 판 윗면 46cm가 평평하다. 슬롯 `M_Wood`→`MI_Lib_WoodDark`. 충돌 UCX 2개(몸체, 등받이) |
| `SM_Prop_Dresser` | 92×55×84cm | 4단 서랍장. 앞면 −Y, 맨 아래 서랍이 9cm 열려 있고 황동 손잡이. 윗판 84cm가 평평하다. 슬롯 `M_Wood`→`MI_Lib_WoodDark`, `M_Brass`→`MI_Prop_Brass`. 충돌 UCX 1개 |
| `SM_Prop_Workbench` | 160×104×140cm | 작업대. 두꺼운 상판(90cm, 평평), 아래 낮은 선반, 뒤(+Y) 공구걸이에 녹슨 공구, 앞 왼쪽 모서리에 바이스. 슬롯 `M_Wood`→`MI_Lib_Wood`, `M_Iron`→`MI_Lib_Iron`, `M_Rust`→`MI_Lib_Rust`. 충돌 UCX 2개(몸체, 공구걸이) |
| `SM_Prop_BarrelWood` | 지름 58×86cm | 쇠테 4줄을 두른 나무 통. 뚜껑 86cm가 평평하다(위에 아무것도 없어야 아이템 겹침 검사에 걸리지 않는다). 슬롯 `M_Wood`→`MI_Lib_Wood`, `M_Iron`→`MI_Lib_Iron`. 충돌 UCX 1개 |
| `SM_Prop_LampPost_Iron` | 230×48×512cm | 철제 가로등. 홈이 파인 받침, 가늘어지는 기둥, 휘어진 팔 끝의 코브라형 갓과 아래쪽 유리 덮개. 슬롯 `M_Iron`→`MI_Lib_Iron`, `M_Rust`→`MI_Lib_Rust`, `M_Black`→`MI_Lib_Rubber`, `M_Bulb`→`MI_Lamp_Sodium`. 전구 위치(로컬) (175, 0, 488). 충돌은 UCX 2개(받침, 기둥) |

- 피벗은 바닥 중앙. 모서리는 모두 0.35cm 베벨. 충돌은 UCX 박스 4개(상판, 서랍장, 다리 2).
- 머티리얼: `MI_Prop_DeskWood`, `MI_Prop_DeskWoodInner`(서랍 안쪽, 조금 어둡게), `MI_Prop_Brass`. 모두 `M_MapGen_Horror` 기반이라 금속도가 없어 황동이 칠처럼 보인다.
- 생성 스크립트: `SourceArt/MapGen/Props/build_desk.py` (`build_desk_textures()`, `build_desk()`). 나무 텍스처는 한 장이 1m.
- 상자: 생성 스크립트 `SourceArt/MapGen/Props/build_crate.py` (`build_crate_textures()`, `build_crate(name, W, D, H, seed, broken)`). 텍스처는 거칠게 켠 바랜 소나무(`T_Prop_CratePine_*`, 한 장이 1m). 머티리얼 `MI_Prop_CratePine`, `MI_Prop_CratePineInner`, 못은 `MI_Junk_Rust`. 충돌은 상자 전체를 덮는 UCX 박스 1개
- 가구(의자, 서랍장, 작업대, 나무 통): 생성 스크립트 `SourceArt/MapGen/Props/build_furniture.py`(Blender 백그라운드 실행 가능, `Props_Furniture.blend`도 저장). 텍스처 없이 `MI_Lib_*`를 쓴다. 아이템을 올리는 면은 틈 없는 한 면이다. 모듈마다 `ItemProps` 폴더에 놓였고, 아이템 영역을 올리기 위한 소품이다(아래 아이템 영역 표 참고).
- 배치: `Lv_Cabin_S01`의 `Cabin_Desk`(창 아래, 의자와 마주봄). 상자는 `Lv_Junkyard_M01`에 5개, `Lv_Barn_L01`에 4개, `Lv_Well_S01`에 3개(`Props/Crates` 폴더, 라벨 `Crate_##`). 확인용으로 `Lv_Modules`의 `Showcase/Props` 폴더(X −3500, Y 23000)에 책상과 상자 3개, 판매 호퍼(`PropShow_SellHopper`), 가로등 2개(`PropShow_LampPole_Wood`, `PropShow_LampPost_Iron`)와 각 전구 아래 스포트라이트(`PropShow_SL_*`)

### 소품 재질 라이브러리 `MI_Lib_*`
모듈 안 소품(트랙터, 비석, 건초 등)이 함께 쓰는 타일 재질. 소품마다 텍스처를 따로 만들지 않고 이 인스턴스를 슬롯에 연결한다.

- 텍스처: `SourceArt/MapGen/Props/build_matlib.py` (numpy만 사용, `python build_matlib.py [이름...]`) → `/Game/MapGen/Props/Library/Textures/T_Lib_<이름>_{BC,N,R}`. 한 장이 1m(2048px). 결이 있는 재질(나무, 짚)은 이미지 X 방향으로 결이 나 있고, Blender 빌더가 U를 부품의 긴 방향으로 펴므로 결이 부품을 따라간다.
- 인스턴스: `/Game/MapGen/Materials/Instances/MI_Lib_*`, 모두 `M_MapGen_Horror` 기반, `Tiling` 1. UE 쪽 생성은 비슷한 기존 인스턴스(`MI_Junk_*`, `MI_Barn_Hay` 등)를 복제해 습기·이끼 설정을 이어받고 텍스처와 Tint만 바꿨다.

#### 가로등 (빛 내는 소품)
- 생성 스크립트: `SourceArt/MapGen/Props/build_lamps.py` (`SM_Prop_LampPole_Wood`, `SM_Prop_LampPost_Iron`). 피벗은 기둥 바닥 중심이고 등은 +X 쪽에 달린다. 전구 위치는 스크립트의 `LAMP_AT`
- 메시는 빛을 내지 않는다. 실제 조명은 따로 둔 라이트 액터다. 전구 위치(로컬 좌표를 액터 위치·Yaw로 변환)에서 6cm 아래에 SpotLight를 아래로 향하게(Pitch −90) 둔다. Movable, Lumens, 색은 `bUseTemperature`+`Temperature`(`LightColor`는 MCP로 바뀌지 않음). 진열대 값: 나무 2700K 1800lm, 철제 2000K 2200lm, 감쇠 반경 1600, 원뿔 25°/62°
- 괴물 빛 감지(`LightSourceComponent`)는 붙이지 않았다. 순수 조명용
- 발광 머티리얼 `/Game/MapGen/Materials/M_MapGen_Emissive`: 벡터 파라미터 `Color` × 스칼라 `Intensity` → Emissive, BaseColor는 거의 검정. 인스턴스 `MI_Lamp_BulbWarm`(따뜻한 전구, 1/0.72/0.4, 25), `MI_Lamp_Sodium`(나트륨등 주황, 1/0.5/0.16, 25)

| 인스턴스 | 텍스처 | 용도 |
|---|---|---|
| `MI_Lib_PaintRed`, `MI_Lib_PaintCream` | Paint | 칠한 강철(트랙터 몸체·바퀴). 텍스처는 흰색에 가까워 `Tint`로 색을 정한다. 칠이 벗겨진 곳은 프라이머와 녹 |
| `MI_Lib_Rust` | Rust | 두껍게 일어난 녹(배기관, 링크, 좌석) |
| `MI_Lib_Iron` | Iron | 검게 칠한 주철, 칠이 벗겨져 녹(엔진, 바퀴 쇠테, 철물) |
| `MI_Lib_Galv` | Galv | 아연도금 강판(물통, 양동이) |
| `MI_Lib_Rubber` | Rubber | 낡은 고무(타이어) |
| `MI_Lib_Straw`, `MI_Lib_Twine` | Straw | 건초·짚 / 건초 끈(같은 텍스처에 주황 Tint) |
| `MI_Lib_Stone`, `MI_Lib_StoneDark` | Stone | 풍화된 석회암(비석) / 어두운 석재(제단, 울타리 기둥) |
| `MI_Lib_Wood`, `MI_Lib_WoodDark` | Wood | 비바람에 바랜 판재(수레, 울타리) / 짙은 목재(신도석, 제단 십자가, 종 헤드스톡) |
| `MI_Lib_PaintBlue`, `MI_Lib_PaintWhite`, `MI_Lib_PaintGreen` | Paint | 파란 칠·흰 가전 칠(고철 더미, 폐차, 드럼통) / 초록 칠(벌목장 트레일러, 원형톱 모터) |
| `MI_Lib_Rope` | Straw | 밧줄(우물). 짚 텍스처에 갈색 Tint |
| `MI_Lib_Bronze` | Rust | 녹청 낀 청동(종, 촛대). Rust 텍스처에 청록 Tint |

- 메시 빌더(`Tools/mapgen_blender.py`)에 소품용 도형을 추가했다: `hull`(점들의 볼록 껍질, 평면 UV), `chamfer_box`(모서리 45° 베벨, 윗면 테이퍼), `round_box`(둥근 모서리), `lathe`(회전체, 부분 회전·단면 변형 가능), `mound`(울퉁불퉁한 둔덕, 높이 함수를 돌려줘서 위에 물건을 얹을 수 있음), `group`(여러 상자를 한 덩어리로 묶어 함께 회전). `tube(cap_start=True)`는 시작 쪽도 막아서 양끝이 잘린 통나무를 만든다. `finish(smooth=각도)`는 그 각도보다 꺾인 모서리만 끊고 나머지는 부드럽게 셰이딩한다.
- 메시 교체: UE의 `import_file`은 같은 이름을 덮어쓰지 않으므로 `_New` 폴더에 가져온 뒤 레벨 참조를 옮기고, 옛 에셋 삭제 → 이동 → 레벨을 최종 경로로 다시 저장한 다음에 리디렉터를 지운다. **레벨이 아직 리디렉터를 참조하는 상태에서 리디렉터를 지우면 액터의 메시가 비어 버린다.**

### 숲 PCG `PCG_Forest`
- 그래프 `/Game/MapGen/PCG/PCG_Forest`, `Lv_MapGen_Main`의 `Forest/PCG_Forest` 볼륨(중심 (0,0,8m), 스케일 (415,415,20) → ±415m. 들판 띠(420m~) 안쪽)에 붙였다.
- 나무: Landscape 표면 샘플(30㎡당 1개) → 앵커 슬롯 안과 PlayerStart 둘레 30×30m 제거 → `Spatial Noise` 0.25 미만 제거(빈터) → 슬롯 경계에서 10m까지 거리에 비례해 무작위로 솎음(전환 구간) → 줄기 간격 최소 3.5m(`Self Pruning`) → 똑바로 세우고 20~40cm 묻음, 크기 0.85~1.15
  - 메시 비율(모두 `_V3`): Spruce_A 35, Pine_C 25, Broken_B 15, Stump_E 15, Snag_D 10
- 바위: 표면 샘플(120㎡당 1개) → 슬롯, PlayerStart, 나무 줄기 자리 제거 → 기울기 ±6°, 크기 0.7~1.3
  - 메시 비율: Rock_D 30, Rock_C 30, Boulder_A 15, RockPile_E 15, Boulder_B 10
- 충돌 `BlockAll`, 그림자 켬. 결과: 나무 약 1만 5천 그루, 바위 약 3천 5백 개
- 슬롯은 `AMapGenAnchorSlot` 클래스로 찾으므로 슬롯을 옮기면 PCG를 다시 생성하면 된다.
- `GenerationTrigger`는 `GenerateOnDemand`다. 에디터에서 만든 결과가 레벨에 저장되고 게임 중에는 다시 생성하지 않는다(서버·클라이언트가 같은 숲). 다시 만들려면 볼륨 선택 → 디테일의 Generate
- 밀도는 `TreeSampler`/`RockSampler`의 `Points Per Squared Meter`, 빈터 비율은 `Clearings`의 Lower Bound, 전환 구간 폭은 `SlotFalloff`의 Maximum Distance로 조절한다.
- 슬롯 안은 PCG가 비워 두므로, 그 자리는 숲 모듈·공터 모듈이 채운다(`EmptySlotRatio` 0이라 빈 슬롯이 생기지 않는다). 비율을 다시 올리면 빈 슬롯은 빈터로 남는다.

### 로비 `Lv_Lobby` (지하 대피소)
숲 오두막 로비는 폐기하고, 리프트 아래의 지하 대피소로 정했다. 멀티플레이 쪽이 쓰는 `/Game/Maps/L_Lobby`는 건드리지 않고 `/Game/MapGen/Level/Lv_Lobby`에 따로 만들었다.

- 메시 생성: `SourceArt/MapGen/Lobby/build_lobby.py` → `/Game/MapGen/Lobby/Meshes/SM_Lobby_*` (Shell, Pipes, Rubble, Door, ShopCounter, Cot, Table, Stove, Locker, MapBoard, Lamp, FluoLamp, Shelf). 쉘은 world UV 상자이고 상자마다 UCX 1개라서 계단·구덩이도 그대로 걸어 다닌다. 배관(`SM_Lobby_Pipes`)은 UCX가 없어 UE가 홀 전체를 덮는 볼록 충돌체를 자동으로 만들므로 충돌을 지웠다(지우지 않으면 플레이어가 끼어 움직이지 못한다). 다시 가져오면 충돌을 다시 지울 것.
- 천장 머티리얼은 `MI_Lobby_Ceiling`(`MI_Exit_Concrete`에서 Wetness만 0). 젖은 천장(0.7)은 반들거려서, 가까운 전등과 수직갱 빛이 반짝이는 물결처럼 비쳤다.
- 수직갱 벽은 천장판 위(4.4m)부터 시작한다. 천장판 밑면(4.2m)부터 세우면 판과 겹친 면이 깜빡인다.
- 재질은 기존 인스턴스를 쓴다: 벽 `MI_Wall_CMU`, 바닥 `MI_Floor_Concrete`, 천장 `MI_Exit_Concrete`, 경고 띠 `MI_Exit_PaintYellow`, 철물 `MI_Lib_Iron`, 간이침대 `MI_Lib_Canvas`/`MI_Lib_Cloth`(이번에 추가)
- 배치 (원점 = 리프트 중심, 단위 cm)

| 구역 | 범위 | 내용 |
|---|---|---|
| 리프트 홀 | X −450~450, Y −450~450, 천장 4.2m | 바닥에 2.2m 리프트 구덩이(깊이 6.2m, 경고 띠). 위로 18m 수직갱, 맨 위는 닫힌 해치와 3cm 틈(`RL_ShaftCrack`). 벽에 사다리 발판. `SM_Lobby_LiftPlatform`이 바닥 높이에 있다. 탈출 모듈의 리프트와 같은 모델인데 열린 쪽의 체인만 뺐다(`build_lift_platform(chain=False)`) |
| 대기실 | X 480~1580, Y −550~550, 천장 3.4m | 간이침대 4, 테이블과 무전기, 난로, 사물함, 지도 게시판. PlayerStart 4개(X 650~1250, Y 200, 리프트 쪽을 봄) |
| 보급실(상점) | X 650~1350, Y −1130~−580 | 상점. 대기실 남쪽 벽의 출입구(문 없이 열어 둠)로 들어간다. `AVendingMachineActor` 7대를 `L_Lobby`와 같은 설정(아이템·가격·색)으로 놓았다: 안쪽 벽에 조명탄 30·무전기 60·구급상자 80·탄약 10, 동쪽 벽에 손전등 40·오르골 50·산탄총 150. 대기실에서는 철망 창구(폭 3m, 높이 0.95~2.15m) 너머로 자판기가 보인다 |
| 무너진 계단 | X 1610~2050, Y −160~160 | 지상으로 가는 계단 14단을 흙더미가 막고, 입구는 판자로 막았다. 리프트 말고는 나갈 길이 없다는 설정 |

- 조명: 로비는 안전한 곳이라 밝고 따뜻하게 했다. 리프트 홀 벽등 2(3000K, 2000lm), 대기실 형광등 2(3800K, 3200/2800lm), 난로(1700K), 보급실 전구(2800K)와 형광등(3800K, 3000lm), 수직갱 틈만 차가운 햇빛(9000K). 모두 Movable, Lumens 단위
  - 색은 `Temperature`로 정한다. MCP `set_properties`로는 `LightColor`가 바뀌지 않는다.
- 노출: `PPV_Lobby`(Unbound)가 EV100 3.5로 고정. 0으로 두면 하얗게 날아가고 Lumen 경고가 뜬다.
- 화면 효과는 메인 맵 `PPV_Night`와 같다: 블룸 0.2, 비네트 0.6, 색수차·렌즈 플레어·필름 그레인·모션 블러 0. 노출만 로비 값(EV100 3.5)을 쓴다(메인 맵의 수동 노출 +2를 쓰면 로비가 하얗게 날아간다).
- 리프트 연출은 아직 없다. 자리만 표시해 두었다(태그로 찾으면 된다). 상점은 자판기를 놓아 동작한다.

| 액터 | 태그 | 용도 |
|---|---|---|
| `Lift_Anchor` (0,0,0) | `LobbyLift` | 리프트 기준점. 플랫폼을 이 점에서 위로 올리면 된다 |
| `Lift_Spot_1..4` (±80, ±80) | `LobbyLiftSpot` | 리프트에 탄 플레이어가 설 자리 |
| `Lift_Platform` | `LobbyLiftPlatform` | 움직일 플랫폼 메시 |
| `Lift_Panel`, `Lift_ControlBox` | `LobbyLiftPanel` | 출발 버튼(상호작용) 자리 |
| `VM_*` 자판기 7대 | `LobbyShop` | 상점(자판기에 가서 상호작용으로 구매) |

- 2026-11-12부터 실제 로비로 쓴다(`UMultiplayerSessionSubsystem::LobbyMap`). `L_Lobby`의 H/F/J 테스트 단축키는 로비 메뉴 위젯이 대신해서 옮기지 않았고, GameMode는 프로젝트 기본값과 같아 오버라이드가 필요 없다
- 바닥 데칼이 없는 레벨이라 소품의 `Receives Decals`는 기본값 그대로다.

---

## 6. 조명·안개·포스트 프로세스

> 기준 레벨: `/Game/MapGen/Level/Lv_NightPreview`. 메인 맵을 만들 때 아래 액터와 값을 그대로 옮긴다. [확정]

### 원칙
- 태양, Sky Light, Sky Atmosphere를 두지 않는다.
- **`Lv_MapGen_Main`에는 달빛이 없다.** 갈대밭만 밝히던 `Moonlight`(위치 마스크 Light Function)는 멀티플레이에서 마스크가 먹지 않고 맵 전체가 밝아져 2026-11-12에 지웠다. 맵 안의 빛은 손전등, 국소 광원, 플레이어 보조광뿐이다. (`Lv_NightPreview`의 마스크 달빛은 그대로 남아 있다)
- 하늘에 달은 두지 않는다(검은 하늘 유지). 달빛만 들판에 내린다.
- **가까운 곳은 손전등 없이도 보인다.** 플레이어 캐릭터에 그림자 없는 약한 보조광 `NearSightLight`(PointLight)가 있어 주변 약 7m가 희미하게 보이고, 그보다 멀리는 손전등이 있어야 보인다. 각자 자기 컴퓨터의 자기 캐릭터에서만 켜지고, `LightSourceComponent`가 없어 빛 괴물은 감지하지 않는다. 값은 캐릭터 블루프린트의 `Visibility|Near Sight`(`NearSightRadius` 700cm, `NearSightIntensity` 0.5, `NearSightFalloffExponent` 2, `NearSightHeight` 80cm). 세기가 너무 낮으면 로우파이 필터의 `BlackCut`에 걸려 다시 검게 보인다.
- 모든 설정은 맵에 둔다. 플레이어 카메라의 포스트 프로세스는 건드리지 않는다.

### 맵에 넣을 액터
| 액터 | 핵심 설정 |
|---|---|
| 검은 하늘 (`SM_SkySphere` + `M_Sky_Black`) | Unlit 검정. 그림자와 충돌 끔. 맵 전체를 덮는 크기로 배치 |
| 달빛 `Moonlight` (Directional Light) | 회전 (pitch -28, yaw 135), Movable. Light Function `MI_LF_FieldMask_Main`, DisabledBrightness 0, LightFunctionFadeDistance 3km. `Lv_NightPreview`는 4 lux 푸른빛 (0.62, 0.72, 1.0). **`Lv_MapGen_Main`에서는 지웠다**(멀티플레이에서 맵 전체가 밝아짐) |
| Exponential Height Fog | Density 0.06, Height Falloff 0.05, Inscattering 약 (0.0015, 0.002, 0.0026), Start Distance 0, Max Opacity 1. 두 번째 층(땅안개): Density 0.12, Falloff 1.2, Offset 0. **Volumetric Fog 끔** |
| Post Process Volume (Unbound) | 노출 Manual, Bias +2 / Motion Blur 0 / Lens Flare 0 / Bloom 0.2 / Vignette 0.6 / Film Grain 0 / Chromatic Aberration 0 / Blendables: `MI_PP_LoFi` (Weight 1) |

### 로우파이 필터 `M_PP_LoFi` / `MI_PP_LoFi`
- 경로: `/Game/MapGen/Materials/PostProcess/`. Post Process 머티리얼이고 톤매핑 이후에 적용된다. Custom HLSL 노드 하나로 구현했다.
- 처리 순서: 저해상도 픽셀화 → 채도 감소와 그림자 틴트 → 아주 어두운 부분 검정 처리 → 4×4 Bayer 디더 → 색 단계 축소
- 파라미터(MI에서 조절)

| 이름 | 기본값 | 설명 |
|---|---|---|
| `TargetHeight` | 360 | 세로 해상도(px). 낮을수록 픽셀이 커진다 |
| `Levels` | 12 | 채널당 색 단계 수 |
| `DitherStrength` | 1 | 디더 세기. 0이면 띠(banding)가 그대로 보인다 |
| `Saturation` | 0.75 | 1이면 원래 채도 |
| `ShadowTint` | (0.8, 0.9, 1.1) | 어두운 부분에 곱하는 색. 차가운 그림자 |
| `BlackCut` | 1 | 밝기가 이 값(색 단계 단위)보다 낮은 픽셀은 양자화 전에 검정으로 부드럽게 떨어뜨린다. 거의 검은 안개·하늘에서 파란 채널만 첫 단계를 넘어 파란 디더 점이 찍히는 것을 막는다. 0이면 끈다. 0.75에서는 점이 일부 남았고 1 이상에서 사라졌다 |

- 텍스처 반복 무늬나 그레이박스 소품의 깨끗함은 이 필터로 상당 부분 가려진다.
- 픽셀화할 때 읽는 위치는 화면 안쪽 1.5px로 제한한다(화면 바깥을 읽지 않게 하는 안전장치).
- 알려진 현상: **에디터 뷰포트에서만** 카메라를 돌리면 화면 맨 아래 가장자리에 파랑·검정 점선이 보일 때가 있다. 플레이(PIE) 화면에서는 나타나지 않으므로 게임에는 영향이 없다. 위 제한으로 일부 각도에서는 사라졌지만 완전히 없어지지는 않았다.

### 들판 달빛
- 에셋 위치: `/Game/MapGen/Sky/`
- **들판 마스크 `M_LF_FieldMask`(Light Function):** 사각형 박스 바깥만 밝게 한다. 밝기 = smoothstep(-Softness, Softness, 박스 경계까지 거리)
  - `MI_LF_FieldMask_Main`: 중심 (0, 0), 반 크기 420m. 410~430m에서 서서히 밝아진다. 메인 맵의 `Moonlight`를 지워서 지금은 쓰는 곳이 없다
  - `MI_LF_FieldMask_NightPreview`: 중심 (-15, 28.5)m, 반 크기 (85, 61.5)m. 숲·모듈 구역은 어둡고 남쪽 들판 시험 구간만 밝다
- 레벨마다 들판 위치가 다르면 MI를 하나 더 만들어 박스만 바꾼다.

### 맵 가장자리 들판
- 1km 영역의 바깥 80m(420~500m)를 들판 띠로 둔다. 숲 PCG는 이 띠를 제외하고, 들판 PCG가 **마른 갈대 무더기**를 흩뿌린다. (예전에는 낮은 마른 풀이었다. 풀 에셋은 남아 있지만 PCG에서는 쓰지 않는다)
- 갈대 에셋: `/Game/MapGen/EdgeField/Meshes/SM_Field_Reed_{A,B,C}` (Nanite, 충돌 없음). 머티리얼 `MI_Field_Reed`(M_MapGen_Horror, 양면, 이끼·얼룩 끔, 텍스처 `T_Field_Reed_{BC,N,R}`)
  - 줄기(3면 관), 늘어진 잎, 한쪽으로 숙인 이삭으로 된 마른 갈대. 한 장의 텍스처를 U로 나눠 쓴다(줄기 0~0.22, 잎 0.22~0.58, 이삭 0.58~1, V는 아래→끝)
  - A: 지름 약 2.2m, 줄기 70개, 높이 1.32m / B: 지름 1.5m, 줄기 40개, 1.22m / C: 지름 1.2m, 줄기 20개, 1.15m, 꺾인 줄기가 많음. PCG 크기 0.85~1.15배라 실제 높이는 약 1.0~1.5m로, 눈높이 아래라 시야는 막지 않는다
  - 생성 스크립트 `SourceArt/MapGen/EdgeField/build_reeds.py`(Blender에서 실행, 원본 `EdgeField_Reeds.blend`). `CLUMPS`의 반지름·줄기 수·높이·꺾인 비율을 바꾸고 다시 실행하면 FBX와 텍스처가 다시 만들어진다
  - 바람 흔들림(WPO)은 아직 없다
  - 확인용: `Lv_Modules`의 `Showcase/ReedField` 폴더. (18000, 0)에 40m 들판 바닥 `Showcase_Floor_ReedField`(`MI_Show_Ground_Field`)와 같은 그래프를 붙인 PCG 볼륨 `PCG_ReedField`(±19m)가 있다
- 풀 에셋(사용 안 함): `/Game/MapGen/EdgeField/Meshes/SM_Field_GrassClump_{A,B,C}` (높이 10~48cm, 삼각형 54~108개, 충돌 없음). 머티리얼은 `MI_Field_Grass`(M_MapGen_Horror, 양면, 이끼·얼룩 끔)
- `SM_Field_GrassTile_8m`: 8m 정사각형에 풀 무더기 약 450개를 미리 합친 타일. PCG를 붙이기 전 시험 배치용이다. 90°씩 돌려 깔면 반복이 덜 보인다.
- 맨땅 느낌은 풀 밀도를 노이즈로 낮춘 빈자리와 바위 패치(`GroundPatch_Rock_*`)로 낸다. 최종 맨땅 색은 Landscape 머티리얼에서 정한다.
- **안개 벽:** 들판 바깥 끝을 따라 Local Fog Volume을 약 10m 간격으로 이어 둔다. 스케일은 (8, 6, 5) 정도, Radial Extinction 2.0, Height Extinction 1.0, Albedo 약 (0.02, 0.022, 0.026), Emissive 0. 손전등 빛이 이 앞에서 끊기고 그 너머는 보이지 않는다.
- **투명 벽:** 안개 바로 바깥에 BoxComponent(콜리전 프로필 `InvisibleWall`, Hidden in Game)를 두른다. 높이 20m
- 시험 구간: `Lv_NightPreview`의 `EdgeFieldTest` 폴더(숲 샘플 남쪽, 한 변만).
- **메인 맵 적용** (`Lv_MapGen_Main`의 `Boundary` 폴더)
  - 갈대: PCG 그래프 `/Game/MapGen/PCG/PCG_EdgeField`를 PCG 볼륨 4개(`PCG_EdgeField_N/S/E/W`. N/S는 중심 ±460m·스케일 (500,40,0.5), E/W는 중심 ±460m·스케일 (40,420,0.5))에 붙였다. 순서는 Volume Sampler(가로 1.7m 간격) → 점을 30m 올림 → 아래로 레이캐스트(50m, PCG가 만든 메시는 무시)해 땅 위에 놓기 → Perlin 노이즈를 Density에 기록 → Density 0.4 미만 제거(맨땅 빈자리) → 무작위 위치(±65cm)·회전·크기(0.85~1.15) → 갈대 무더기 3종(가중치 4:4:2, 35~45m에서 컬링, 충돌·그림자 없음).
  - `GenerationTrigger`는 숲처럼 `GenerateOnDemand`다. 예전 `GenerateOnLoad`는 게임 시작 때 다시 생성하면서 지형 충돌이 준비되기 전에 레이캐스트가 빗나가, 멀티플레이에서 갈대가 제대로 놓이지 않았다. 볼륨을 고치면 에디터에서 Generate로 다시 만들고 레벨을 저장할 것.
  - `Lv_NightPreview`의 시험 구간도 같은 그래프를 쓰므로, 그 레벨에서 PCG를 다시 생성하면 갈대로 바뀐다(아직 다시 생성하지 않음).
  - 밀도를 바꾸려면 `Sampler` 노드의 voxelSize X/Y를, 맨땅 비율을 바꾸려면 `BareFilter`의 최소값을 조절한다.
  - PCG 볼륨은 높이를 얇게(±50cm) 둔다. 두꺼우면 여러 높이에 풀이 겹쳐 생긴다.
  - 안개 벽: `EdgeFog_{N,S,E,W}00~19` 80개를 경계 바깥 ±506m에 50m 간격으로 둔다(스케일 30, 6, 5).
  - 투명 벽: 액터 `MapBoundary`의 BoxComponent 4개, ±510m, 높이 20m

### 미리보기용 액터 (메인 맵에는 넣지 않음)
- `Night/Preview_Flashlight`: 바깥에서 오두막을 비추는 손전등 대용 스포트라이트
- `Night/Preview_Flashlight_Interior`: 실내 확인용. 기본은 밝기 0이고, Intensity를 300으로 올려서 쓴다
- `Night/Preview_Flashlight_Junkyard`, `Night/Preview_Flashlight_Edge`: 쓰레기장, 가장자리 들판 확인용
- `Lighting/Preview_DayLight`: 모듈을 밝게 둘러보기 위한 흰색 Directional Light(25 lux, Movable, ForwardShadingPriority -1). 에디터에서는 아웃라이너 눈 아이콘으로, PIE에서는 Light 컴포넌트의 `Visible`로 켜고 끈다
- 예전 `Preview_Moonlight`(마스크 없는 확인용 달빛)는 들판 전용 `Moonlight`로 바뀌었다. 숲을 밝게 둘러보고 싶으면 `Moonlight`의 Light Function을 잠시 비우면 된다.

---

## 7. 멀티플레이 연동

### 게임 시작 흐름 [확정]
1. 로비에서 방장이 게임을 시작하면 `UMultiplayerSessionSubsystem`이 seamless `ServerTravel`로 게임 맵에 간다.
   - 게임 맵은 프로젝트 설정 **Game > Multiplayer Maps > GameMap**(`Config/DefaultGame.ini`)이 정한다. 기본값은 `Lv_MapGen_Main`이다.
   - 값을 비우면 예전 테스트 맵 `L_MultiplayerTest`로 간다(`UMultiplayerSessionSubsystem::GetGameMapPath()`).
2. `Lv_MapGen_Main`의 GameMode는 `BP_MultiplayerTestGameMode`이고(L_MultiplayerTest와 같음), PlayerStart는 남쪽 경계 근처에 4개 있다.
3. 서버의 `AMapGenDirector::BeginPlay`가 무작위 시드로 배치하고, `ActiveSeed`가 복제되면 클라이언트도 같은 시드로 `Generate`한다.
4. 모듈은 `ULevelStreamingDynamic`으로 스트리밍한다. 레벨 이름은 `MapGen_Slot%02d_<ModuleId>`로 서버와 클라이언트가 같다. 나중에 모듈 안에 복제 액터(발전기 등)를 넣어도 같은 객체로 맞춰지게 하는 규칙이다.
5. `AMapGenDirector::IsMapReady()`는 시드를 받았고 모든 모듈 레벨이 보이면 true다. 준비되면 `OnMapReady`를 한 번 브로드캐스트하고 `MapGenDirector: seed N ready, M modules (server|client)` 로그를 남긴다.
6. 로딩 화면(`ULoadingScreenSubsystem::IsWorldReady`)은 월드에 Director가 있으면 `IsMapReady()`까지 기다린다. 그래서 서버의 모든 플레이어 로딩 완료 판정도 맵 생성 이후가 된다. `MaxPlayerWait`(60초)를 넘기면 경고를 남기고 진행한다.
- 자동화 테스트: `gogameso.MapGen.Assignment`(`Source/gogameso/Tests/MapGenDirectorTest.cpp`). 같은 시드면 같은 배치, 시드가 다르면 다른 배치, 탈출구·발전기 수, 등급 일치, MaxCount를 시드 50개로 검사한다.
- 시작 위치와 장비: 시작 모듈과 보급 상자(5장 "시작 모듈" 참고). `BP_MultiplayerTestCharacter`의 `StartingItemClass`(플레이어마다 손전등 1개)는 아직 그대로 켜져 있다.
- 발전기·탈출문 연결: `Lv_Generator_M01`에 `BP_Generator`(`Generator_Interact`), `Lv_Exit_L01`의 제어함에 `BP_ExitGate`(`ExitGate_Interact`)를 넣었다. 둘 다 그레이박스 모형을 감싸는 크기로 키우고 상자 모양만 숨겨서(충돌은 그대로) 모형을 보고 상호작용하면 작동한다. 탈출문은 0.25초마다 발전기 수를 다시 세므로 모듈이 스트리밍된 뒤 자동으로 `0 / 3`이 된다.
- 상점 구매 아이템: 생성 맵에서는 게임 모드가 처음 스폰 자리에 놓지 않고, 디렉터가 플레이어를 시작 모듈로 옮긴 직후 놓는다. 시작 모듈의 보급 상자 뒤에 구매 테이블 자리 `ItemArea_BoughtTable_0~3`(`bBoughtItems`, `TableOrder` 순서)이 한 줄로 있고, 플레이어가 아이템을 받을 때마다 다음 자리를 하나 맡아 그 아래 땅에 나무 보급 테이블 `SM_Prop_SupplyTable`(Meshy 생성, `TableScale`로 1.6×0.8m, 원본 `SourceArt/MapGen/Props/SupplyTable`)을 서버에서 만들어(`ABoughtItemTable`) 모두에게 복제한다. 그래서 테이블은 사람 수만큼만 생긴다. 테이블 앞 가로대에는 크림색 판(`MI_Lib_PaintCream`)을 덧대고 주인의 스팀 이름을 한글 UI 글꼴로 적는다(긴 이름은 판에 맞게 줄어듦). 산 아이템은 자기 테이블 위 빈 자리에 놓이고, 탄약은 산 개수만큼의 탄을 담은 상자 하나로 합쳐진다. 자리가 모자라면 남은 것만 플레이어 앞 바닥에 놓는다. 이 자리들은 랜덤 아이템 추첨에서 빠진다. 시작 조명 `Start_Light`는 시작 지점·보급 상자·테이블 줄까지만 비춘다.
- 내비메시: 메인 맵 전체(1km)를 `NavMeshBounds_Map`이 덮고, 내비메시는 실행 중에 만든다(`RuntimeGeneration=Dynamic`). 1km를 다 굽지 않도록 괴물(반경 60m, 80m 밖에서 지움)과 플레이어(반경 40m) 주변만 만든다(`bGenerateNavigationOnlyAroundNavigationInvokers`, 각자의 `NavInvoker` 컴포넌트). 모듈이 스트리밍된 뒤 붙은 건물·소품도 그대로 반영된다.
- 괴물 배치: 맵이 준비되면 서버의 디렉터가 괴물 `MonsterCount`(12)마리를 4종(`MonsterClasses`)이 각각 최소 한 마리씩 나오게 하고 나머지는 무작위(중복 허용)로 골라 놓고, 판이 끝날 때까지 그대로 둔다(항상 활성). `ModuleMonsterCount`(8)마리는 시작 모듈을 뺀 모듈을 섞어 한 곳에 한 마리씩, 모듈 가장자리 밖 `ModuleMonsterGap`(5~30m) 둘레에 두고, 나머지는 맵 안쪽(`MonsterAreaHalfSize` 460m) 아무 데나 둔다. 시작 지점에서 `MonsterMinStartDistance`(150m) 안, 다른 괴물과 `MonsterMinSpacing`(30m) 안은 피하고, 지형(랜드스케이프) 위의 평평한 땅이면서 몸이 들어가고, 둘레 8방향 중 6방향 이상으로 `MonsterClearance`(2m)만큼 움직일 수 있는 자리만 쓴다(건물 지붕·소품 위, 나무·벽 사이 틈 제외). 시드에서 뽑아서 같은 시드면 같은 배치다.
- 아직 연결하지 않은 것: 리프트 올라오는 연출

---

## 8. 구현 순서 (제안)

1. ~~지형(Landscape) 제작과 앵커 슬롯 액터 배치~~ → 임시 평면 위에 슬롯 액터 12개 배치 완료. 가장자리 들판·안개 벽·투명 벽 완료. Landscape는 남음
2. ~~임시 모듈로 배치 파이프라인 구현~~ → `AMapGenDirector` 완료 (오두막·쓰레기장 + 임시 탈출구·발전기 그레이박스)
3. ~~PCG로 숲 채우기와 모듈 주변 제외 영역/전환 구간 구성~~ → `PCG_Forest` 완료. 빈 슬롯은 숲·공터 모듈로 대체
4. 지도 UI에 생성된 배치 데이터 연동
5. 실제 모듈(쓰레기장, 발전소, 오두막)을 교체하며 밸런싱
6. 빈 슬롯 비율, 나무 밀도 등 파라미터 조정
7. (필요할 때만) 도달 가능성 검증 방식 검토

---

## 9. 미결정 항목 요약

- [x] 시드 공유 방식 → 서버가 정해 복제
- [ ] 도달 가능성 검증을 쓸지, 쓴다면 어떤 방식으로 쓸지 (선택 사항)
- [ ] 모듈의 출입구 방향 정보, 괴물 스폰 슬롯, 조건 슬롯
- [x] 모듈별 아이템 스폰 장소의 구체적인 구조 → 박스 영역 `AMapGenItemArea`, 영역마다 확률, 아이템은 공용 확률표에서 뽑아 바로 놓음
- [x] `ItemTable`에 넣을 아이템 종류와 비율 → 임시 확률표(빈 칸 가중치 포함), 플레이 테스트 후 조정
- [ ] 출구 리프트 동작: 리프트가 올라오는 방식과 타이밍, 탈출 판정(들어가면 개인 탈출 / 레버로 출발), 출발 후 다시 올라오는지, 작동 소리로 괴물을 부를지
- [x] 맵 크기와 앵커 슬롯 개수, 크기 등급 구성 → 1km, S/M/L 20/40/60m, 12개 내외
- [x] 지형 기복의 정도 → 완만한 언덕
- [x] 모듈 제작 단위 → Level Instance
- [x] 발전기 개수 → 3개
- [x] 가장자리 처리 → 80m 갈대 들판 + 안개 벽 + 투명 벽

---

## 10. Claude Code 사용 안내

> 보류: 공용 프로젝트라 다른 팀원에게 혼동을 줄 수 있어 **당분간 `CLAUDE.md`는 만들지 않는다.** 아래 내용은 나중에 도입할 때 쓸 안내 문구다.

이 문서를 UE 프로젝트의 `docs/MAP_GENERATION.md`에 두고, 프로젝트 루트 `CLAUDE.md`에 다음과 같이 한 줄을 추가한다.

```
맵 생성 관련 작업을 할 때는 docs/MAP_GENERATION.md를 먼저 읽고, [확정] 항목을 따를 것. [미결정] 항목은 임의로 정하지 말고 질문할 것. 데모/프로토타입 단계이므로 도달 가능성 검증, 최적화, 예외 처리에 과하게 신경 쓰지 말 것.
```

---

## 11. 커밋 메시지 규칙

커밋 메시지는 `타입: 설명` 형식으로 작성한다. (예: `feat: 앵커 슬롯 액터 추가`)

| 타입 | 용도 |
|---|---|
| `feat` | 새로운 기능에 대한 커밋 |
| `fix` | 버그 수정에 대한 커밋 |
| `build` | 빌드 관련 파일 수정 / 모듈 설치 또는 삭제에 대한 커밋 |
| `chore` | 그 외 자잘한 수정에 대한 커밋 |
| `ci` | CI 관련 설정 수정에 대한 커밋 |
| `docs` | 문서 수정에 대한 커밋 |
| `style` | 코드 스타일 혹은 포맷 등에 관한 커밋 |
| `refactor` | 코드 리팩토링에 대한 커밋 |
| `test` | 테스트 코드 수정에 대한 커밋 |
| `perf` | 성능 개선에 대한 커밋 |
