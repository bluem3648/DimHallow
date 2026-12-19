#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Multiplayer/LobbyLiftActor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "CollisionShape.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiftCageTest, "Dimhallow.Lift.Cage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLiftCageTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	ALobbyLiftActor* Lift = World->SpawnActor<ALobbyLiftActor>();
	if (!TestNotNull(TEXT("Lift spawned"), Lift)) return false;

	// 리프트 가운데 서 있는 사람(캡슐)이 각 방향으로 걸어 나갈 때 벽에 막히는지 봅니다.
	const FTransform Platform(FRotator(0, 30, 0), FVector(1000, -500, 200));
	const FCollisionShape Capsule = FCollisionShape::MakeCapsule(34.0f, 88.0f);
	auto Sweep = [&](const FVector& LocalDir, float Up, FHitResult& Hit)
	{
		const FVector Start = Platform.TransformPosition(FVector(0, 0, 90.0f + Up));
		const FVector End = Start + Platform.TransformVectorNoScale(LocalDir) * 600.0f;
		return World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Pawn, Capsule);
	};
	const FVector Dirs[] = { FVector::ForwardVector, -FVector::ForwardVector, FVector::RightVector, -FVector::RightVector, FVector(1, 1, 0).GetSafeNormal() };

	Lift->Cage.Update(Platform, true);
	for (const FVector& Dir : Dirs)
	{
		FHitResult Hit;
		const bool bHit = Sweep(Dir, 0.0f, Hit);
		TestTrue(FString::Printf(TEXT("Wall blocks walking toward %s"), *Dir.ToString()), bHit);
		// 벽 안쪽 면(198cm)에 캡슐 반지름만큼 못 미쳐 멈춥니다. 모서리 쪽은 대각선이라 더 멉니다.
		if (bHit) TestTrue(TEXT("Stops at the platform edge"), Hit.Distance > 150.0f && Hit.Distance < 300.0f);
	}
	FHitResult High;
	TestTrue(TEXT("Wall still blocks a jump"), Sweep(FVector::ForwardVector, 150.0f, High));

	Lift->Cage.Update(Platform, false);
	for (const FVector& Dir : Dirs)
	{
		FHitResult Hit;
		TestFalse(TEXT("Open cage lets people off"), Sweep(Dir, 0.0f, Hit));
	}
	FHitResult Sight;
	Lift->Cage.Update(Platform, true);
	TestFalse(TEXT("Cage does not block sight"), World->LineTraceSingleByChannel(Sight, Platform.GetLocation() + FVector(0, 0, 160),
		Platform.TransformPosition(FVector(500, 0, 160)), ECC_Visibility));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
