# Dimhallow

최대 4인 1인칭 협동 공포 게임 (캡스톤). 기획 요약과 미합의 항목은 [README.md](README.md) 참고 — 기획이 상충하는 부분은 임의로 정하지 말고 먼저 물어볼 것.

## 환경

- Unreal Engine 5.8 (런처 빌드), C++ 모듈 하나: `Source/Dimhallow`
- 에디터가 켜져 있으면 `unreal-mcp` (`.mcp.json`, `localhost:8000`)로 에디터를 직접 조작할 수 있음. 연결이 안 되면 에디터가 꺼져 있는 것
- 에디터 MCP 서버는 기본으로 꺼져 있음. 에디터 콘솔에서 `ModelContextProtocol.StartServer`를 실행하거나 Editor Preferences → Model Context Protocol → Auto Start Server를 켤 것
- `meshy` MCP(3D 모델 생성)는 각자 사용자 환경 변수 `MESHY_API_KEY`에 Meshy API 키를 넣어야 동작함. 키는 커밋하지 않음
- 셸은 PowerShell. `git`이 PATH에 없을 수 있음 (GitHub Desktop 사용)

## 빌드

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" DimhallowEditor Win64 Development -Project="$PWD\Dimhallow.uproject" -WaitMutex
```

- 엔진 경로는 PC마다 다를 수 있음
- 에디터가 켜진 상태에서는 위 명령이 실패함. 이때는 에디터의 라이브 코딩(Ctrl+Alt+F11)으로 컴파일하고, `EditorToolset.LogsToolset`으로 결과 로그를 확인
- 헤더에서 `UPROPERTY`/`UFUNCTION`/클래스 구조를 바꾼 경우에는 라이브 코딩 대신 에디터를 끄고 전체 빌드
- 새 폴더를 만들면 `Dimhallow.Build.cs`의 `PublicIncludePaths`에 추가
- 호스트 부하 측정: 호스트를 `/Game/MapGen/Level/Lv_MapGen_Main?listen -game -nosteam -nullrhi -nosound -HostBench -MapSeed=12345 -ExecCmds="t.MaxFPS 60"`로, 클라이언트 3개를 `127.0.0.1 -game -nosteam -nullrhi -nosound`로 띄우면 판이 준비된 뒤 측정해서 로그에 `[HostBench]` 한 줄(게임 스레드 ms, CPU, 송신량)을 남기고 끝남 (`UHostBenchSubsystem`, 개발 빌드 전용)
- 맵 디버그 모드(임시, `AMapDebugGameMode`): 호스트 콘솔에서 `MapDebug.Start [시드]`를 치거나 맵 URL에 `?game=MapDebug`를 붙이면 열림. 슬롯마다 이름표와 들어간 모듈이 떠 보이고, `MapDebug.Help`로 명령 목록(슬롯별 배치·넣을 수 있는 모듈 보기, 슬롯에 모듈 지정, 시드 변경, 괴물 끄기, 발전기 배터리 미리 넣기, 슬롯으로 이동)을 볼 수 있음

## 코드 구조

- `Monster/` — 괴물. `AMonsterBase`의 서버 FSM(`UpdateState`)을 상속해서 종류별로 구현. 빛 감지는 `LightSourceComponent` + `LightSourceSubsystem`, 소리 감지는 `SoundSourceComponent` + `SoundSourceSubsystem`. 괴물별 동작과 다른 파트 연동 방법은 [Docs/MonsterPart.md](Docs/MonsterPart.md)
- `Shop/` — 돈과 상점 규칙. 돈과 구매 목록은 방마다 팀 공용(`ARoomBank`, 서버 권한·복제), 세이브는 방장 PC의 슬롯 3개(`URoomSaveSubsystem`, `Room_1~3`). 판 도중 변화는 정산 때만 저장되고 도중에 나가면 판 시작 전으로 되돌아감. 판 정산·지급 규칙은 `FShopRules`, 수치는 Project Settings → Game → Shop. 서버에서 방에 돈을 넣을 때는 `ARoomBank::Get(this)->AddMoney(Price)`
- `Variant_Horror/` — 실제 게임에 쓰는 캐릭터·게임모드·UI
- `Variant_Shooter/` — 엔진 템플릿 코드. 참고용이며 게임 기능을 여기에 추가하지 않음
- `Content/`의 `.uasset`/`.umap`은 바이너리라 직접 편집 불가 — unreal-mcp로만 수정

## 규칙

- 멀티플레이 전제(호스트 기반). 게임플레이 로직은 서버 권한(`HasAuthority()`)으로 실행하고, 클라이언트에 보여야 하는 상태는 `Replicated` / RPC로 전달
- 밸런스 수치는 하드코딩하지 말고 `UPROPERTY(EditAnywhere, ...)`에 `ClampMin`, `Units` 메타와 함께 노출
- 기존 스타일 유지: 탭 들여쓰기, 모든 멤버에 `/** */` 영어 주석, `Category="Monster|Attack"` 형식
- `.uasset`은 머지가 안 되므로 레벨·블루프린트를 수정하기 전에 어떤 에셋을 건드릴지 먼저 알릴 것
