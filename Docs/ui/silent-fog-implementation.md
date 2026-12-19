# DimHallow — Silent Fog UI 적용

## 적용 범위

- 타이틀: 전용 `L_Title`, 숲 이미지, Cormorant Garamond 서체, 시작하기/설정/종료. 설정은 그래픽 품질 및 수직 동기화 저장.
- 로비: 기존 `L_Lobby`를 그대로 걸어 다닌다. 왼쪽 위 팀원 이름/인원수, 왼쪽 아래 이동 및 Tab 안내. 입장 시 메뉴 자동 열림 제거.
- Tab 메뉴: 기존 `WBP_LobbyMenu`를 오른쪽 반투명 패널로 변경. 방 생성/검색/참가/초대/시작/나가기 권한과 세션 처리 유지. 방 참가 후 검색 영역을 접는다.
- 인벤토리: 오른쪽 아래 `WBP_Inventory` 2슬롯. 슬롯 안에 번호와 아이콘, 하단에 샷건 장전/예비 탄약 또는 손전등 ON/OFF 상태를 표시한다.
- 아이콘 9종: 손전등, 샷건, 샷건탄, 구급상자, 무전기, 오르골, 조명탄, 토템, 해골. 각 아이템 블루프린트의 `Icon`에 연결했다.
- 인게임 기본 HUD는 오른쪽 아래 인벤토리만 표시한다. 팀원 카드, 발전기 카운터, 체력/스태미나 상시 표시는 사용자 요청으로 제거했다. 수리 UI는 상호작용할 때만 하단 중앙에 표시한다.
- 발전기: 하단 중앙의 청백색 진행 바, 그 아래 가로 스킬 체크 트랙과 이동 바늘, SPACE 안내를 표시한다. 서버의 기존 시작 시각·판정 구간을 사용하며 판정 로직은 유지한다. 원형 게이지와 중앙의 큰 패널은 제거했다.
- 구조/기절/탈출/라운드 결과 안내도 같은 패널 스타일을 사용한다.
- 타이틀 하단의 협동 인원 및 숲 안내 문구는 제거했다.

## 편집 위치

### 시안 일치 조정 (Silent Fog v2)

- 로비는 `drafts/dimhallow-silent-fog-v2/concept-board.png` 기준: 작은 팀원 목록과 초록 연결 점, 구분선, 테두리 있는 TAB/WASD 키 안내, 오른쪽의 작은 메뉴. 빈 방 검색 영역과 인벤토리는 숨긴다.
- 방 메뉴는 오른쪽의 작은 반투명 패널이며, 버튼에 마우스를 올리거나 키보드로 선택하면 왼쪽에 가는 아이보리 선이 표시된다.
- 인벤토리는 오른쪽 아래 정렬, 슬롯 안 왼쪽 위에 번호, 오른쪽 아래에 탄약/상태를 표시한다. 슬롯 128, 간격 12, 외곽선 1이다. 존재하지 않는 배터리 잔량을 임의로 만들지 않는다.
- 한글 UI는 [나눔명조 Regular](https://github.com/google/fonts/tree/main/ofl/nanummyeongjo), 타이틀 로고는 기존 Cormorant Garamond를 사용한다. 공통 서체/색은 `Source/Dimhallow/SilentFogStyle.h`에서 관리한다. 나눔명조의 SIL OFL 원문은 `Content/UI/Fonts/NanumMyeongjo-OFL.txt`에 포함했다.
- 생성 시안 속 글자는 실제 폰트 원본이 없으므로 획과 분위기가 가까운 서체를 사용했다. 시안의 숲 지형과 오두막은 이번 UI 변경 범위에 포함하지 않는다.

- 텍스처: 콘텐츠 드로어 `UI/SilentFog`. UI 압축/알파 유지, 아이콘 최대 크기 256, 밉맵 없음.
- 아이콘 원본: `SourceArt/UI/icons/*.png`. 타이틀 원본: `SourceArt/UI/title-forest.png`.
- 아이템 연결: `Content/Items/BP_Item_*`의 클래스 기본값 > Item > Icon.
- 인벤토리 위치/크기/색: `UI/Inventory/WBP_Inventory`의 Designer와 클래스 기본값.
- 로비 메뉴 배치/문구: `UI/Multiplayer/WBP_LobbyMenu`. BindWidget 이름을 유지한다. 패널 크기는 입장 상태에 따라 C++에서 조절한다.
- 타이틀과 작은 팀원 HUD는 C++ UMG(`TitleScreenWidget`, `LobbyHUDWidget`). 실제 맵 카메라를 쓰려면 `bUseForestBackdrop=false`.
- 수리/가로 스킬 체크는 `Source/Dimhallow/Interaction/GeneratorRepairWidget.cpp`에서 수정한다. 상시 상태 HUD 클래스와 생성 코드는 제거했다.

시안의 숲 오두막 로비 지형은 컨셉 배경이다. 이번 변경은 UI이며 기존 로비 맵 지형은 바꾸지 않았다. 타이틀 숲은 임시 정적 배경이고, 시안 이미지를 통째로 UI에 붙인 방식이 아니라 버튼과 데이터는 실제 UMG로 동작한다.

## 배포 및 검증

- `UI/SilentFog` 쿠킹 포함, `UI/Fonts` UFS 스테이징 포함.
- 폰트는 [Google Fonts Cormorant Garamond](https://github.com/google/fonts/tree/main/ofl/cormorantgaramond)이며 SIL OFL 원문을 `Content/UI/Fonts/OFL.txt`에 포함했다.
- Win64 Development Editor 빌드 성공.
- 기존 `Dimhallow.*` 자동화 테스트 10개 성공.
- 에디터 PIE: 타이틀/설정 패널, 시작하기 → L_Lobby, Tab 메뉴 열기, 게임 맵의 기본 손전등 아이콘 확인.
- 이전 원형 스킬 체크 구현은 `01 / MINIMAL` 시안의 가로 트랙 구현으로 교체했다.
- 시안 배치 교체 후 Win64 Editor 빌드 성공. 타이틀 파일은 이번 변경에서 제외했다.
- 로비의 초록 연결 점, TAB/WASD 키 테두리, 방 검색 결과가 없을 때 빈 영역을 접는 동작을 확인했다.
- Steam 친구와의 실제 2인 접속 및 패키징 실행은 이번 검증에 포함하지 않았다.
