# 모듈 소리

임시로 넣어 두었던 소리를 2026-12-14에 모두 교체했다. 남은 임시 소리는 없다.
에셋은 `Content/Audio/Module`에 있고, 원본은 Sonniss GDC Game Audio 묶음을 자르고 겹친 것이다.

| 쓰는 곳 | 소리 | 바꾸는 곳 |
|---|---|---|
| 문 열기 | `Door_Creak` | `ADoorActor` → `OpenSound` |
| 문 닫기 | `Door_Shut` | `ADoorActor` → `CloseSound` |
| 괴물이 문 두드리기 | `Door_Knock` | `ADoorActor` → `KnockSound` |
| 문 부서짐 | `Door_Break` | `ADoorActor` → `BreakSound` |
| 큰 문 부서짐(폭 180cm 이상) | `Door_BreakBig` | `ADoorActor` → `BigBreakSound` |
| 아이템 지직거림(먹통 직전) | `Shock_Crackle_Loop` | `AItemBase` → `ShockCrackleSound` |
| 아이템 먹통 되는 순간 | `Shock_Pop` | `AItemBase` → `ShockPopSound` |
| 먹통인 아이템 누르기 | `Shock_DeadClick` | `AItemBase` → `ShortedUseSound` |
| 송전탑 짧은 방전 | `Pylon_ArcShort` | `APylonShock` → `ShortSparkSound` |
| 송전탑 긴 방전(0.6초 이상) | `Pylon_ArcLong` | `APylonShock` → `LongSparkSound` |
| 쓰레기 더미 뒤지기 | `Trash_Rummage` | `ATrashPileActor` → `RummageSound` |
| 쓰레기 더미 무너짐 | `Trash_Collapse` | `ATrashPileActor` → `CollapseSound` |
| 깡통 쏟아짐 | `Trash_Can_01~07` | `ATrashPileActor` → `CanSounds` |
| 쥐 떼(랜덤) | `Trash_Rats_01~02` | `ATrashPileActor` → `RatSounds` |
| 제단에 유골함 올리기 | `Altar_UrnPlace` | `AChurchAltarActor` → `PlaceSound` |
| 부활 기다리는 동안 | `Altar_Bell` | `AChurchAltarActor` → `BeatSound` |
| 부활하는 순간 | `Altar_Return` | `AChurchAltarActor` → `ReturnSound` |
