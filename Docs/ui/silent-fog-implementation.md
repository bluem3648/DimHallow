# DimHallow — Silent Fog UI 적용

## 적용 범위

- 타이틀: 전용 `L_Title`, 숲 이미지, Cormorant Garamond 서체, 시작하기/설정/종료. 설정은 그래픽 품질 및 수직 동기화 저장.
- 로비: 기존 `L_Lobby`를 그대로 걸어 다닌다. 왼쪽 위 팀원 이름/인원수, 왼쪽 아래 이동 및 Tab 안내. 입장 시 메뉴 자동 열림 제거.
- Tab 메뉴: 기존 `WBP_LobbyMenu`를 오른쪽 반투명 패널로 변경. 방 생성/검색/참가/초대/시작/나가기 권한과 세션 처리 유지. 방 참가 후 검색 영역을 접는다.
- 인벤토리: `WBP_Inventory`의 2슬롯, 얇은 선택 테두리, 비율을 유지하는 아이콘, 아래쪽 한 줄 이름/상태/탄약 표기.
- 아이콘 9종: 손전등, 샷건, 샷건탄, 구급상자, 무전기, 오르골, 조명탄, 토템, 해골. 각 아이템 블루프린트의 `Icon`에 연결했다.
- 게임 목표 HUD가 인벤토리를 가리지 않도록 평상시 목표는 왼쪽 위, 상호작용 진행은 중앙에 표시한다.
- 인게임: 왼쪽 아래 체력/지구력, 오른쪽 위 생존자 상태, 오른쪽 아래 조작 안내를 `SurvivalHUDWidget`으로 표시한다. 로비에서는 생성하지 않는다.
- 발전기: 얇은 진행 바와 반투명 패널, 원형 스킬 체크(성공/보너스 구간 및 회전 바늘)를 표시한다. 서버의 기존 시작 시각·판정 구간을 사용하며 판정 로직은 유지한다. 수리 중 중복 상호작용 안내는 숨긴다.
- 구조/기절/탈출/라운드 결과 안내도 같은 패널 스타일을 사용한다.
- 타이틀 하단의 협동 인원 및 숲 안내 문구는 제거했다.

## 편집 위치

- 텍스처: 콘텐츠 드로어 `UI/SilentFog`. UI 압축/알파 유지, 아이콘 최대 크기 256, 밉맵 없음.
- 아이콘 원본: `SourceArt/UI/icons/*.png`. 타이틀 원본: `SourceArt/UI/title-forest.png`.
- 아이템 연결: `Content/Items/BP_Item_*`의 클래스 기본값 > Item > Icon.
- 인벤토리 위치/크기/색: `UI/Inventory/WBP_Inventory`의 Designer와 클래스 기본값.
- 로비 메뉴 배치/문구: `UI/Multiplayer/WBP_LobbyMenu`. BindWidget 이름을 유지한다. 패널 크기는 입장 상태에 따라 C++에서 조절한다.
- 타이틀과 작은 팀원 HUD는 C++ UMG(`TitleScreenWidget`, `LobbyHUDWidget`). 실제 맵 카메라를 쓰려면 `bUseForestBackdrop=false`.
- 체력/지구력/생존자 HUD는 `Source/gogameso/Interaction/SurvivalHUDWidget.cpp`, 수리/원형 스킬 체크는 같은 폴더의 `GeneratorRepairWidget.cpp`에서 수정한다.

시안의 숲 오두막 로비 지형은 컨셉 배경이다. 이번 변경은 UI이며 기존 로비 맵 지형은 바꾸지 않았다. 타이틀 숲은 임시 정적 배경이고, 시안 이미지를 통째로 UI에 붙인 방식이 아니라 버튼과 데이터는 실제 UMG로 동작한다.

## 배포 및 검증

- `UI/SilentFog` 쿠킹 포함, `UI/Fonts` UFS 스테이징 포함.
- 폰트는 [Google Fonts Cormorant Garamond](https://github.com/google/fonts/tree/main/ofl/cormorantgaramond)이며 SIL OFL 원문을 `Content/UI/Fonts/OFL.txt`에 포함했다.
- Win64 Development Editor 빌드 성공.
- 기존 `gogameso.*` 자동화 테스트 10개 성공.
- 에디터 PIE: 타이틀/설정 패널, 시작하기 → L_Lobby, Tab 메뉴 열기, 게임 맵의 기본 손전등 아이콘 확인.
- 추가 PIE 확인: 로비 팀원/Tab 패널, 인게임 체력·지구력·생존자 표시, 실제 발전기 수리 진행 및 원형 스킬 체크 표시. 창 위치에 따른 원형 게이지 오프셋과 중복 수리 안내를 수정하고 재확인했다.
- Steam 친구와의 실제 2인 접속 및 패키징 실행은 이번 검증에 포함하지 않았다.
