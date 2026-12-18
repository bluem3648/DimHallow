// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Dimhallow : ModuleRules
{
	public Dimhallow(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"CoreOnline", // 복제된 플레이어 Steam ID(FUniqueNetIdRepl)의 문자열 변환
			"Engine",
			"AudioExtensions",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SlateCore",
			"PCG",
			"Landscape" // 괴물을 지형 위에만 놓을 때 땅이 랜드스케이프인지 확인
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"OnlineSubsystem", //세션 생성, 검색, 참가에 사용할 인터페이스
			"OnlineSubsystemUtils", //현재 게임 월드에 맞는 온라인 기능을 가져오는 보조 도구
			"Synthesis", // 무전기 음성의 필터·비트크러셔 이펙트
			"Niagara", // 샷건 총구 불꽃·궤적·피격 이펙트
			"PhysicsCore", // 조명탄이 덜 튀도록 바꾸는 물리 재질
			"AudioMixer", // 맵 이동 전에 엔진의 음성 재생 컴포넌트 정리, 설정의 스피커 장치 전환
			"Voice", // 설정의 마이크 장치 전환, 공포 이상행동의 목소리 녹음·압축
			"SignalProcessing", // 마이크 소리를 따로 받아 오는 통로(패치)
			"MoviePlayer", // 맵을 불러오는 동안 로딩 화면 표시
			"DeveloperSettings", // 프로젝트 설정의 Loading Screen 항목
			"RenderCore", // 로딩 화면이 셰이더 컴파일 완료를 기다림
			"RHI",
			"AnimationCore", // 아이템을 든 팔의 2본 IK
			"SlateCore"
		});

		PublicIncludePaths.AddRange(new string[] {
			"Dimhallow",
			"Dimhallow/Encounter",
			"Dimhallow/Interaction",
			"Dimhallow/Inventory",
			"Dimhallow/Items",
			"Dimhallow/Map",
			"Dimhallow/MapGen",
			"Dimhallow/Match",
			"Dimhallow/Monster",
			"Dimhallow/Multiplayer",
			"Dimhallow/Shop",
			"Dimhallow/Tests",
			"Dimhallow/Variant_Horror",
			"Dimhallow/Variant_Horror/UI",
			"Dimhallow/Variant_Shooter",
			"Dimhallow/Variant_Shooter/AI",
			"Dimhallow/Variant_Shooter/UI",
			"Dimhallow/Variant_Shooter/Weapons",
			"Dimhallow/Voice"
		});

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd"); // 자동 테스트가 게임 맵을 에디터에서 플레이(PIE)해 보기
			PrivateDependencyModuleNames.Add("PhysicsUtilities"); // 괴물 시체용 물리 몸을 손으로 만들기(RagdollAssetTools)
		}

		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			PublicSystemLibraries.Add("dsound.lib");
			// Steam 중계망을 게임 시작 때 미리 준비해, 첫 손님이 들어올 때 방장 화면이 몇 초 멈추지 않게 합니다
			AddEngineThirdPartyPrivateStaticDependencies(Target, "Steamworks");
			PublicDefinitions.Add("DIMHALLOW_WITH_STEAMWORKS=1"); // 설정의 마이크 장치 목록
		}

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
