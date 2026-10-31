# 임시 멀티플레이 어두운 테스트 맵

## 위치와 구성

- 맵: `/Game/Maps/MultiplayerTest/L_MultiplayerTest`
- 전용 게임모드: `BP_MultiplayerTestGameMode` (기존 멀티플레이 게임모드 기반)
- 캐릭터: `BP_MultiplayerTestCharacter` (Horror 캐릭터 기반: 체력, 발소리, 음성, 달리기)
- 컨트롤러: `BP_MultiplayerTestController` (멀티 메뉴·결과 UI 유지, IMC_Horror 추가)
- 로비 StartGame 목적지를 이 맵으로 연결했고 패키징 MapsToCook에도 추가했습니다.

## 레벨 설계

팀원 커밋 `b85e52c`, `1884b38` 및 `/Game/Levels/Monster_test`를 참고했습니다. 원본 시험 맵은 변경하지 않았습니다.

60×50m 바닥, 높이 4m 외벽, 17개 내부 칸막이로 갈림길·우회로·막다른 보급실을 구성했습니다. 시작은 서쪽, 출구는 동쪽입니다. 발전기는 북서쪽·남쪽·북동쪽 세 곳에 있습니다. 3개를 모두 수리하고 남은 팀원이 전원 탈출해야 승리합니다.

- 서쪽: 4인 PlayerStart, 손전등 4개, 구급상자 2개, 무전기, 오르골.
- 탐색 보급품: 샷건, 탄약, 조명탄, 무전기, 추가 구급상자.
- 괴물: LightFear, LightSeeker, SoundSeeker, ShotFear 각 1마리. 팀원 원본 임시 모델과 행동을 사용하며 시작 구역에서 떨어져 배치했습니다.
- 태양광/스카이 라이트 강도 0. 원본 노출 설정 유지. 시작 보급품을 찾도록 시작 구역 비상등 하나만 두었습니다. 발전기 상태등과 아이템 광원은 작동합니다.
- NavMeshBoundsVolume을 맵 전체로 확장하고 Recast RuntimeGeneration을 Dynamic으로 설정해 칸막이를 반영합니다.
- 아웃라이너 폴더: Geometry, PlayerStarts, Supplies, Objectives, Signs, Navigation, Monsters.

## 조작과 편집

WASD 이동, 마우스 시점, Shift 달리기, E 상호작용/수리, Space 스킬 체크, 1/2 또는 휠 슬롯, 좌클릭 아이템 사용, G 버리기, R 재장전, Tab 멀티 메뉴.

에디터에서 구조를 밝게 보려면 뷰포트의 Unlit(라이팅 제외) 모드를 사용합니다. 이는 에디터 보기만 바꾸며 실제 게임 조명을 켜지 않습니다. 실제 어둠은 Lit(라이팅포함) 또는 Play에서 확인합니다.

## 확인 결과와 한계

PIE에서 전용 게임모드와 발전기 0/3 HUD가 정상 생성됐습니다. 네 괴물 모두 초기 위치와 다른 위치로 이동한 것을 런타임 좌표로 확인했습니다. Steam 두 PC 플레이, 한 판 완료와 로비 재진입은 별도 검증이 필요합니다. Horror 전용 스태미나 HUD 연결은 아직 추가하지 않았으며 달리기 로직 자체는 작동합니다.

괴물 모델은 팀원이 사용한 임시 형태입니다. 최종 아트/배치 밸런스를 확정하는 맵이 아니라 멀티 기능과 괴물 반응을 함께 확인하기 위한 블록아웃입니다.

정식 Editor Development 빌드 성공. 맵을 다시 열어 사용자가 확인할 수 있도록 에디터를 실행했습니다.

## 시작 손전등

테스트 맵 전용 `BP_MultiplayerTestCharacter`의 `Starting Item Class`에 기존 `BP_Item_Flashlight`를 지정했습니다. 새 캐릭터의 BeginPlay에서 서버만 아이템을 생성하고 기존 인벤토리에 넣습니다. 기본 1번 슬롯이 선택되어 있어 즉시 손에 장착됩니다. 전원은 꺼진 상태이며 좌클릭으로 켭니다. 기절 후 부활은 같은 캐릭터라 추가 지급하지 않고, 새 라운드에서 새 캐릭터가 생성되면 다시 지급합니다. 바닥의 손전등 4개는 예비 보급품입니다.

시작 손전등 검증: Editor Development 빌드 성공. PIE 시작 시 1번 슬롯의 손전등(꺼짐)과 서버 지급 로그를 확인했고, 좌클릭 후 손전등(켜짐)으로 전환되는 것을 확인했습니다.
