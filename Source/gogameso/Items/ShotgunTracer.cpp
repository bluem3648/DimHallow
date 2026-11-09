#include "Items/ShotgunTracer.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

AShotgunTracer::AShotgunTracer()
{
	PrimaryActorTick.bCanEverTick = true;
	SetReplicates(false);
	SetCanBeDamaged(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AShotgunTracer::Launch(UNiagaraSystem* Trail, const FVector& Start, const FVector& End, float Speed)
{
	StartLocation = Start;
	EndLocation = End;
	FlySpeed = FMath::Max(Speed, 1.0f);
	SetActorLocationAndRotation(Start, (End - Start).Rotation());
	// 궤적 이펙트는 움직인 거리만큼 리본을 그리므로, 컴포넌트를 총구에서 맞은 곳까지 직접 옮깁니다.
	TrailComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(Trail, RootComponent, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
		EAttachLocation::KeepRelativeOffset, false, false);
	if (!TrailComponent) { Destroy(); return; }
	// 이펙트가 스스로 날아가지 않게 하고, 이 액터가 옮기는 만큼만 그리게 합니다.
	TrailComponent->SetVariableFloat(TEXT("User.InitialSpeed"), 0.0f);
	TrailComponent->SetVariablePosition(TEXT("User.SpawnPosition"), Start);
	TrailComponent->Activate(true);
}

void AShotgunTracer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bArrived) return;
	// 첫 프레임은 총구에 둡니다. 이펙트가 총구 위치를 한 번 기록해야 궤적이 총구에서부터 이어집니다.
	if (!bStarted)
	{
		bStarted = true;
		return;
	}

	const float Length = FVector::Distance(StartLocation, EndLocation);
	Travelled = FMath::Min(Travelled + FlySpeed * DeltaSeconds, Length);
	SetActorLocation(FMath::Lerp(StartLocation, EndLocation, Length > 0.0f ? Travelled / Length : 1.0f));
	if (Travelled >= Length)
	{
		// 남은 리본이 사라질 시간을 주고 정리합니다.
		bArrived = true;
		if (TrailComponent) TrailComponent->Deactivate();
		SetLifeSpan(1.0f);
	}
}
