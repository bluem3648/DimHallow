# 타이틀 전용 맵

## 구성
- `/Game/Maps/L_Title`: 타이틀 전용 맵. 에디터 시작 맵과 게임 기본 맵으로 설정했다.
- `/Game/Maps/L_Lobby`: 기존 방 만들기·찾기·참가 로비. 타이틀을 표시하지 않는다.
- L_Title의 월드 세팅 > 게임 모드 오버라이드: `TitleGameMode`.
- 전용 `TitlePlayerController`가 `TitleCamera` 태그의 CameraActor를 바라본다. 캐릭터·인벤토리·게임 HUD는 생성하지 않는다.
- 시작하기는 OpenLevel로 L_Lobby를 연다. 멀티플레이 세션은 기존 로비 메뉴에서 생성/참가한다.
- 패키징 맵 목록에도 L_Title을 추가했다.

## 나중에 배경 꾸미기
1. 콘텐츠 드로어 > Maps > L_Title을 연다.
2. 배경용 메시·조명·안개 등을 이 맵에 배치한다. 현재 바닥과 하늘은 임시 배경이다.
3. 아웃라이너의 TitleCamera를 이동·회전해 구도를 잡는다. 카메라 액터 태그 `TitleCamera`는 유지한다.
4. `TitleScreenWidget`의 `bUseForestBackdrop`을 false로 설정하면 실제 3D 카메라 배경이 보인다. 현재는 Silent Fog 숲 이미지가 배경을 덮는다.
5. 다른 CameraActor 또는 CineCameraActor를 사용하려면 그 액터에 TitleCamera 태그를 옮긴다. 해당 태그 카메라는 하나만 둔다.

## UI
- 이름은 DimHallow, 시작하기/설정/종료 버튼을 제공한다.
- 설정에서 그래픽 품질과 수직 동기화를 변경하고 저장한다.
- 숲 배경 이미지는 `/Game/UI/SilentFog/T_TitleForest`이며 실제 맵 배경으로 전환할 수 있다.
- UI 레이아웃은 아직 C++ UMG(`TitleScreenWidget`)다. 맵과 게임플레이에서 분리되어 있고, 추후 위젯 블루프린트로 교체할 수 있다.
