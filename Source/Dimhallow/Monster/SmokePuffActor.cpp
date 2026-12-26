#include "Monster/SmokePuffActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ASmokePuffActor::ASmokePuffActor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Smoke(TEXT("/Game/Monster/AltarDigger/M_AltarDigger_Smoke.M_AltarDigger_Smoke"));
	if (Smoke.Succeeded()) SmokeMaterial = Smoke.Object;
	// 빌보드 컴포넌트는 게임 화면에서 그려지지 않아(BillboardSprites 꺼짐) 평면을 직접 카메라 쪽으로 돌립니다
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (Plane.Succeeded()) SpriteMesh = Plane.Object;
}

void ASmokePuffActor::BeginPlay()
{
	Super::BeginPlay();
	if (!SmokeMaterial || !SpriteMesh || GetNetMode() == NM_DedicatedServer)
	{
		SetLifeSpan(0.1f);
		return;
	}
	for (int32 Index = 0; Index < PuffCount; ++Index)
	{
		FPuff& Puff = Puffs.AddDefaulted_GetRef();
		UStaticMeshComponent* Sprite = NewObject<UStaticMeshComponent>(this);
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(SmokeMaterial, Sprite);
		Material->SetScalarParameterValue(TEXT("Opacity"), 0.0f);
		Sprite->SetupAttachment(GetRootComponent());
		Sprite->SetCastShadow(false);
		Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Sprite->SetCanEverAffectNavigation(false);
		Sprite->SetStaticMesh(SpriteMesh);
		Sprite->SetMaterial(0, Material);
		Sprite->SetRelativeScale3D(FVector(StartSize / 100.0f));
		Sprite->RegisterComponent();
		Puff.Sprite = Sprite;
		Puff.Material = Material;
		// 사방으로 고르게 퍼지게 둘레를 나눠 놓고 조금씩 흩뜨립니다
		const float Around = (Index + FMath::FRand()) * 2.399963f;
		const FVector Side(FMath::Cos(Around), FMath::Sin(Around), 0.0f);
		Puff.Start = Side * StartRadius * FMath::Sqrt(FMath::FRand()) + FVector(0.0f, 0.0f, FMath::FRandRange(0.0f, StartRadius * 0.6f));
		Puff.Drift = Side * Spread * FMath::FRandRange(0.4f, 1.0f) + FVector(0.0f, 0.0f, Rise * FMath::FRandRange(0.3f, 1.0f));
		Puff.Delay = StartSpread * Index / PuffCount;
		Puff.Life = PuffLife * FMath::FRandRange(0.75f, 1.2f);
		Puff.Frame = FMath::FRandRange(0.0f, 64.0f);
		Puff.Angle = FMath::FRandRange(0.0f, UE_TWO_PI);
		Puff.Turn = FMath::FRandRange(-0.5f, 0.5f);
	}
}

void ASmokePuffActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Age += DeltaTime;
	const APlayerController* Viewer = GEngine ? GEngine->GetFirstLocalPlayerController(GetWorld()) : nullptr;
	const FVector Eye = Viewer && Viewer->PlayerCameraManager ? Viewer->PlayerCameraManager->GetCameraLocation() : GetActorLocation() + FVector(0.0f, 0.0f, 100.0f);
	// 연기가 몸 뒤에 깔리지 않고 앞을 가리게 보는 사람 쪽으로 조금 당깁니다
	const FVector Middle = GetActorLocation() + (Eye - GetActorLocation()).GetSafeNormal() * TowardsCamera;
	bool bAnyLeft = false;
	for (const FPuff& Puff : Puffs)
	{
		const float Alpha = (Age - Puff.Delay) / Puff.Life;
		if (Alpha < 1.0f) bAnyLeft = true;
		UStaticMeshComponent* Sprite = Puff.Sprite.Get();
		UMaterialInstanceDynamic* Material = Puff.Material.Get();
		if (!Sprite || !Material || Alpha < 0.0f) continue;
		// 처음에 확 퍼졌다가 느려지며 옅어집니다
		const float Eased = FMath::InterpEaseOut(0.0f, 1.0f, FMath::Min(Alpha, 1.0f), 2.5f);
		const float Size = FMath::Lerp(StartSize, EndSize, Eased);
		const FVector Where = Middle + Puff.Start + Puff.Drift * Eased;
		Sprite->SetWorldLocationAndRotation(Where, FRotationMatrix::MakeFromZX(Eye - Where, FVector::UpVector).Rotator());
		Sprite->SetWorldScale3D(FVector(Size / 100.0f));
		const float Shown = FMath::SmoothStep(0.0f, 0.1f, Alpha) * FMath::Pow(1.0f - FMath::Clamp(Alpha, 0.0f, 1.0f), 1.4f);
		Material->SetScalarParameterValue(TEXT("Opacity"), Thickness * Shown);
		Material->SetScalarParameterValue(TEXT("Frame"), Puff.Frame + (Age - Puff.Delay) * 20.0f);
		Material->SetScalarParameterValue(TEXT("Angle"), Puff.Angle + Puff.Turn * Age);
	}
	if (!bAnyLeft) Destroy();
}
