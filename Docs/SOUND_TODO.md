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

# 의뢰·카트·아이템 물리 소리 (2026-12-24)

사용자가 듣고 고른 소리다. BigSoundBank(CC0)와 전에 받아 둔 후보를 잘라 만들었다(출처는 `SourceArt/Audio/CREDITS.md`).
드럼통 내려놓는 소리는 `Battery_Drop` 그대로다. 괴물이 듣는 소리의 범위는 바꾸지 않았다.

| 쓰는 곳 | 소리 | 바꾸는 곳 |
|---|---|---|
| 의식 주문(반복) | `Ritual_ChantLoop` | `ARitualAltarActor` → `ChantSound` |
| 의식 촛불 켜짐 / 재물 올림 / 끝남 | `Ritual_CandleIgnite` / `Ritual_PlaceOffering` / `Ritual_FinishBell` | `ARitualAltarActor` → `CandleSound` / `OfferingSound` / `FinishSound` |
| 카트 구르기(반복) / 부딪힘 | `Cart_RollLoop` / `Cart_Bump` | `AShoppingCartActor` → `RollSound` / `BumpSound` |
| 아이템 떨어짐(3kg 미만 / 이상) | `Item_LandLight` / `Item_LandHeavy` | `AItemBase` → `LandingLightSound` / `LandingHeavySound`, 아이템별 `LandingSound` |
| 폐기물 자루 / 재물 내려놓기 | `Waste_SackDrop` / `Offering_Drop` | `ASmallWasteItem` → `LandingSound`, `AOfferingItem` → `DropSound` |
| 축음기 음악(반복) / 바늘 긁힘 | `Phonograph_Loop` / `Phonograph_Needle` (2026-12-25 코드로 합성, 아직 듣고 고르지 않음) | `APhonographItem` → `SoundSource.Sound` / `NeedleSound` |
| 무거운 물건 끌기(반복) | `Heavy_DragLoop` | `ADimhallowCharacter` → `HeavyDragSound` |
| 폐기물 묻힘 | `Landfill_Bury` | `ALandfillPitActor` → `BurySound` |
| 의뢰 수주·완료 | `Commission_Bell` | `ARoundState` → `CommissionSound` |
| 키카드 발권 / 부활 단말기 | `Keycard_Print` / `Revive_Switch` | `AKeycardDispenserActor` → `PrintSound`, `AReviveTerminalActor` → `CallSound` |
| 시작 리프트 올리기 / 돌려줌 / 의뢰 물건 도착 | `Lift_Place` / `Lift_Reject` / `Lift_Delivery` | `AStartLiftActor` → `PlaceSound` / `RejectSound` / `DeliverySound` |
