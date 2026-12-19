#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "GeneratorActor.generated.h"

class UStaticMeshComponent;
class UNiagaraComponent;
class UMaterialInterface;
class ADimhallowCharacter;

// 서버 수리 진행도와 스킬 체크 결과를 관리하고 가동 상태를 복제합니다.
UCLASS(Blueprintable)
class DIMHALLOW_API AGeneratorActor : public AActor, public IInteractable
{
	GENERATED_BODY()
public:
	AGeneratorActor();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	UFUNCTION(BlueprintPure, Category="Generator") float GetRepairProgress() const { return RepairProgress; }
	UFUNCTION(BlueprintPure, Category="Generator") bool IsPowered() const { return RepairProgress >= 1.0f; }
	void StopRepair(ADimhallowCharacter* Character);
	bool CanRepair(const ADimhallowCharacter* Character) const;
	void ApplySkillResult(int32 Result);
	virtual FText GetInteractionText_Implementation() const override;

	// RPC가 아닙니다. 캐릭터의 서버 RPC가 거리/장애물 검사를 통과한 뒤 호출합니다.
	bool HandleInteractionRequest(ADimhallowCharacter* RequestingCharacter);

	/** Where a repairing player stands and which way they face, in world space. The first of the repair spots */
	FTransform GetRepairSpot() const;

	/** How many players can repair at once, one per repair spot */
	int32 GetRepairSpotCount() const { return RepairSpots.Num(); }

	/** One of the repair spots, in world space: two side by side in front of the open head and two behind it */
	FTransform GetRepairSpotAt(int32 Index) const;

	/** Where a repairing player puts their hands, in world space. Follows the shaking engine */
	void GetRepairHandTargets(FVector& OutLeft, FVector& OutRight) const;

	/** Where a player repairing from From puts their hands, in world space: on the rim of the open head on the side facing them,
	 *  so a second repairer standing beside the first or across from them still gets their hands spread along the rim.
	 *  Also gives the way into the head and the way along the rim from that side. From the repair spot this is GetRepairHandTargets */
	void GetRepairHandTargetsFrom(const FVector& From, FVector& OutLeft, FVector& OutRight, FVector& OutInto, FVector& OutAlong) const;

	/** Server, for tests: fails a skill check as if a repairer missed it, or sets the repair progress (1 powers it) */
	UFUNCTION(BlueprintCallable, Category="Generator|Debug") void DebugFailCheck() { ApplySkillResult(3); }
	UFUNCTION(BlueprintCallable, Category="Generator|Debug") void DebugSetProgress(float Value) { SetProgress(Value); }

	/** World time of the last failed skill check seen on this machine, or a negative number. Repairing players flinch at it */
	double GetLastFailTime() const { return LastFailTime; }

	/** True once a battery is in the control box (or this generator needs none). Until then it cannot be repaired */
	UFUNCTION(BlueprintPure, Category="Generator") bool HasBattery() const { return !bRequiresBattery || bBatteryInstalled; }

	/** Server: takes the battery out of this player's hands and puts it in the control box. False if they hold none or one is already in */
	bool InstallBattery(ADimhallowCharacter* Character);

	/** Server, for tests: a battery is in at once, lid shut */
	UFUNCTION(BlueprintCallable, Category="Generator|Debug") void DebugInstallBattery();

protected:
	/** If true, a battery has to go into the control box before the generator can be repaired */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Battery")
	bool bRequiresBattery = true;

	/** Whether the battery is in. Every machine shuts the lid and wakes the gauges from it */
	UPROPERTY(ReplicatedUsing=OnRep_Battery)
	bool bBatteryInstalled = false;

	/** Server world time the battery went in, so the lid shuts at the same moment on every machine. Negative before */
	UPROPERTY(Replicated)
	double BatteryInstallTime = -1.0;

	UFUNCTION() void OnRep_Battery();

	/** Lid of the control box, hinged on its back top edge. Open until the battery is in */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Battery")
	TObjectPtr<UStaticMeshComponent> PanelLid;

	/** The battery as it sits in the control box, shown once it is in */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Battery")
	TObjectPtr<UStaticMeshComponent> InstalledBattery;

	/** What players look at and press E on to put the battery in. Spawned by the server */
	UPROPERTY(Transient)
	TObjectPtr<class AGeneratorBatteryBox> BatteryBox;

	/** How far the lid stands open, back past upright */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Battery", meta=(ClampMin="0", ClampMax="180", Units="deg"))
	float LidOpenAngle = 112.0f;

	/** Pause after the battery goes in before the lid starts to swing shut */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Battery", meta=(ClampMin="0", Units="s"))
	float LidCloseDelay = 0.25f;

	/** How long the lid takes to swing shut, slow at first and quicker as it falls */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Battery", meta=(ClampMin="0.05", Units="s"))
	float LidCloseTime = 0.7f;

	/** Click of the battery seating in the box, the moment it goes in */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Battery")
	TObjectPtr<USoundBase> BatteryInsertSound;

	/** Clang of the lid shutting */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Battery")
	TObjectPtr<USoundBase> LidCloseSound;

	/** How far players hear the lid shut, and how far monsters do */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Battery", meta=(ClampMin="0", Units="cm"))
	float LidNoiseRadius = 1500.0f;

	/** How far up the gauges jump once the battery is in, as a share of the way to running */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Battery", meta=(ClampMin="0", ClampMax="1"))
	float BatteryNeedleShare = 0.2f;

	/** If true, this machine has played the clang for the battery that is in */
	bool bLidClangPlayed = false;

	/** If true, this machine has played the click for the battery that is in */
	bool bInsertClickPlayed = false;

	/** Plays a battery-box sound at the lid, heard as far as the lid noise. Not on a dedicated server */
	void PlayBoxSound(USoundBase* Sound) const;

	/** Every machine: swings the lid for the battery state and plays the clang as it shuts */
	void UpdateLid();

	/** Server: tells nearby monsters about the lid shutting */
	void ReportLidNoise();

	FTimerHandle LidNoiseTimer;

	friend class FGeneratorRepairTest;
	friend class FEscapeTest;
	friend class FDownedTest;
	UPROPERTY(ReplicatedUsing=OnRep_Progress, BlueprintReadOnly, Category="Generator") float RepairProgress = 0;
	/** Time one player takes to repair the generator from dead to running; more repairers share it */
	UPROPERTY(EditDefaultsOnly, Category="Generator", meta=(ClampMin="1", Units="s")) float RepairSeconds = 60.0f;
	UPROPERTY(EditDefaultsOnly, Category="Generator", meta=(ClampMin="0", ClampMax="1")) float GreatBonus = 0.05f;
	UPROPERTY(EditDefaultsOnly, Category="Generator", meta=(ClampMin="0", ClampMax="1")) float FailurePenalty = 0.08f;
	UPROPERTY(Transient) TArray<TObjectPtr<ADimhallowCharacter>> Repairers;
	UPROPERTY(VisibleAnywhere, Category="Generator") TObjectPtr<class UPointLightComponent> StatusLight;
	UFUNCTION() void OnRep_Progress();
	void SetProgress(float Value);
	/** Updates the authoritative repair effect state from the remaining repairers. */
	void RefreshRepairEffects();
	virtual void BeginPlay() override;
	/** Sustained effects replicate as state, including to late or newly relevant clients. */
	UPROPERTY(ReplicatedUsing=OnRep_Repairing) bool bRepairing = false;
	UFUNCTION() void OnRep_Repairing();
	/** Bright work light and audio active only while at least one player repairs. */
	UPROPERTY(VisibleAnywhere, Category="Generator|Effects") TObjectPtr<class UPointLightComponent> RepairLight;
	UPROPERTY(VisibleAnywhere, Category="Generator|Effects") TObjectPtr<class UAudioComponent> RepairAudio;
	UPROPERTY(VisibleAnywhere, Category="Generator|Effects") TObjectPtr<class USoundSourceComponent> RepairNoise;
	UPROPERTY(VisibleAnywhere, Category="Generator|Effects") TObjectPtr<class ULightSourceComponent> RepairLightSource;
	/** Optional replacement for the synthesized mechanical loop; use a looping sound. */
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects") TObjectPtr<class USoundBase> RepairSound;
	/** Peak work-light intensity and audible/AI noise radius. */
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects", meta=(ClampMin="0", Units="cd")) float RepairLightIntensity = 350.f;
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects", meta=(ClampMin="1", Units="cm")) float RepairNoiseRadius = 5000.f;
	/** Engine running from the moment the repair finishes until the round ends. Only players hear it. */
	UPROPERTY(VisibleAnywhere, Category="Generator|Effects") TObjectPtr<class UAudioComponent> PoweredAudio;
	/** Engine catching, played once when the repair finishes and running straight into RunningSound. */
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects") TObjectPtr<class USoundBase> StartSound;
	/** Steady engine. Use a looping asset so it repeats without a gap and keeps its place while players are out of range. */
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects") TObjectPtr<class USoundBase> RunningSound;
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects", meta=(ClampMin="1", Units="cm")) float PoweredSoundRadius = 1500.f;
	/** Starts RunningSound the moment StartSound ends. */
	FTimerHandle RunningSoundTimer;
	/** Starts the engine sound once the generator is powered. */
	void RefreshPoweredAudio();
	void StartRunningSound();
	/** Plays RunningSound again if it was given a non-looping asset. */
	UFUNCTION() void OnPoweredAudioFinished();

	/** The steel skid on the floor, with the lamp pole. The root: it never moves */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Generator")
	TObjectPtr<UStaticMeshComponent> GeneratorMesh;

	/** Engine, alternator and exhaust. Shakes on its rubber mounts while the engine turns */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Parts")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	/** Spoked flywheel at the engine's end, spinning around the crankshaft */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Parts")
	TObjectPtr<UStaticMeshComponent> FlywheelMesh;

	/** Rocker arms in the open cylinder head, nodding out of step with each other */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Parts")
	TArray<TObjectPtr<UStaticMeshComponent>> RockerMeshes;

	/** Rain cap on the exhaust stack, puffed open by the exhaust */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Parts")
	TObjectPtr<UStaticMeshComponent> ExhaustCapMesh;

	/** Work lamp bulb on the pole. Its light is RepairLight, which light monsters see */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Parts")
	TObjectPtr<UStaticMeshComponent> BulbMesh;

	/** Gauge needles on the control box: lying low while dead, twitching up as the repair goes on, swinging past the top when the
	 *  engine catches and settling with a tremble once running */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Parts")
	TArray<TObjectPtr<UStaticMeshComponent>> NeedleMeshes;

	/** Rotating warning beacon on the lamp pole. It turns and throws orange light around once the generator runs,
	 *  so a running generator can be told apart from far away */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Parts")
	TObjectPtr<UStaticMeshComponent> BeaconMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Parts")
	TObjectPtr<USceneComponent> BeaconPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Parts")
	TArray<TObjectPtr<class USpotLightComponent>> BeaconLights;

	/** Sparks out of the control box the moment the engine catches */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Parts")
	TObjectPtr<UNiagaraComponent> StartSparks;

	/** Smoke out of the exhaust: steady while running, a puff on each cough */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Parts")
	TObjectPtr<UNiagaraComponent> ExhaustSmoke;

	/** Sparks and smoke out of the open head when a skill check fails */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Parts")
	TObjectPtr<UNiagaraComponent> FailSparks;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Parts")
	TObjectPtr<UNiagaraComponent> FailSmoke;

	/** Where a repairing player stands, facing the open cylinder head */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Repair")
	TObjectPtr<USceneComponent> RepairSpot;

	/** The other repair spots: beside the first one in front of the head, and the two across from them behind it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Repair")
	TObjectPtr<USceneComponent> RepairSpot2;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Repair")
	TObjectPtr<USceneComponent> RepairSpot3;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Repair")
	TObjectPtr<USceneComponent> RepairSpot4;

	/** All four repair spots, the first one first */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> RepairSpots;

	/** Where the repairing player's hands rest, on the rim of the open head */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Repair")
	TObjectPtr<USceneComponent> RepairHandLeft;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Repair")
	TObjectPtr<USceneComponent> RepairHandRight;

	/** Half the size of the open head the hands rest on, along the generator's own X and Y. The hand points above sit on its edge nearest the repair spot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Repair", meta = (ClampMin = 1, Units = "cm"))
	FVector2D RepairHeadHalfSize = FVector2D(27.0f, 27.0f);

	/** Closest the two hands come to each other along the rim, so a player at the end of the head still gets both hands on it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Repair", meta = (ClampMin = 1, Units = "cm"))
	float RepairHandMinHalfSpread = 9.0f;

	/** How fast the beacon turns, how bright its beams are and their colour */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Lamp", meta=(ClampMin="0", Units="DegreesPerSecond"))
	float BeaconSpinSpeed = 240.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Lamp", meta=(ClampMin="0", Units="cd"))
	float BeaconIntensity = 600.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Lamp")
	FLinearColor BeaconColor = FLinearColor(1.0f, 0.42f, 0.05f);

	/** Lights in this generator's module tagged with this, such as the yard lamp, stay dark until the generator runs and then
	 *  flicker on one after another */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Lamp")
	FName PoweredLightTag = TEXT("GeneratorPowered");

	/**
	 *  Whether the beacon and the yard lamps also bounce light around (Lumen global illumination). Off by default:
	 *  the bounce is hard to see at night but recomputing it is what made switching the generator on hitch
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Lamp")
	bool bPoweredLightsBounce = false;

	/** How long the start-up takes: the engine catching with jolts and a burst of black smoke, the needles swinging past the top,
	 *  the lamp flashing, then the beacon and the yard lights coming on */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0.5", Units="s"))
	float StartupTime = 2.5f;

	/** Where the needles rest dead, where they sit while running, and how far they swing past the top when the engine catches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(Units="Degrees"))
	float NeedleDeadAngle = -60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(Units="Degrees"))
	float NeedleRunAngle = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0", Units="Degrees"))
	float NeedleOvershoot = 45.0f;

	/** Bulb glass while lit and while dark */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Lamp")
	TObjectPtr<UMaterialInterface> BulbLitMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Lamp")
	TObjectPtr<UMaterialInterface> BulbOffMaterial;

	/** How fast the flywheel spins at full speed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0", Units="DegreesPerSecond"))
	float RunSpinSpeed = 600.0f;

	/** How fast the engine comes up to speed and runs down, in full speeds per second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0.01"))
	float SpinUpRate = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0.01"))
	float SpinDownRate = 0.35f;

	/** How far the body shakes on its mounts at full speed, and how hard it jolts on a cough or a failure */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0", Units="cm"))
	float RunShake = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0", Units="cm"))
	float CoughShake = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0", Units="cm"))
	float FailShake = 2.5f;

	/** How far each rocker arm nods, and how many nods a second at full speed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0", Units="Degrees"))
	float RockerAngle = 9.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0"))
	float RockerRate = 7.0f;

	/** How far the exhaust cap lifts at full speed and on a cough */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0", Units="Degrees"))
	float CapLift = 22.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0", Units="Degrees"))
	float CapCoughLift = 55.0f;

	/** While being repaired the engine coughs and nearly catches: this often when the repair starts, and this often near the end */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0.1", Units="s"))
	float CoughIntervalStart = 3.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0.1", Units="s"))
	float CoughIntervalEnd = 0.9f;

	/** How far each cough turns the engine over, as a share of full speed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Motion", meta=(ClampMin="0", ClampMax="1"))
	float CoughSpin = 0.4f;

	/** Light from the work lamp aimed down at the open cylinder head while it is being repaired and once running, without shadows, so the repairer's
	 *  hands and the engine stand out against the dark paint. Monsters don't react to it: they watch RepairLight */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Generator|Lamp")
	TObjectPtr<class USpotLightComponent> RepairWorkLight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Lamp", meta=(ClampMin="0", Units="cd"))
	float RepairWorkLightIntensity = 180.0f;

	/** How much brighter the work lamp burns than RepairLightIntensity while being repaired and once running, so repairers can see their hands */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Lamp", meta=(ClampMin="0"))
	float RepairLampBoost = 2.0f;

	/** Steady lamp brightness while running, and how much it flickers while being repaired */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Lamp", meta=(ClampMin="0", ClampMax="1"))
	float RepairFlicker = 0.35f;

	/** Failed skill checks so far. Each one makes every machine spark, smoke, jolt and flash the lamp */
	UPROPERTY(ReplicatedUsing=OnRep_FailCount)
	uint8 FailCount = 0;

	UFUNCTION()
	void OnRep_FailCount();

	/** Passed skill checks so far. Each one chimes at the generator on every machine */
	UPROPERTY(ReplicatedUsing=OnRep_SuccessCount)
	uint8 SuccessCount = 0;

	UFUNCTION()
	void OnRep_SuccessCount();

	/** Chime at the generator for a passed skill check */
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects")
	TObjectPtr<class USoundBase> CheckSuccessSound;

	/** Bang at the generator for a failed skill check, with the sparks */
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects")
	TObjectPtr<class USoundBase> FailSound;

	/** How far the chime and the bang carry */
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects", meta=(ClampMin="1", Units="cm"))
	float CheckSoundRadius = 2500.f;

	/** Plays a sound at the engine on this machine */
	void PlayGeneratorSound(class USoundBase* Sound) const;

	/** World time this machine saw the generator start, for the start-up; negative while it hasn't, or when it was already
	 *  running when this machine first saw it */
	double StartedAt = -1.0;
	bool bSeenPowered = false;
	bool bStartSparked = false;
	int32 StartJolts = 0;

	/** Gauge needle angle and how fast it is swinging; the beacon's turn */
	float NeedleAngle = 0.0f;
	float NeedleSpeed = 0.0f;
	float BeaconAngle = 0.0f;

	/** Dome material while the beacon turns */
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> BeaconLitMaterial;

	/** Tagged lights in this generator's module and their brightness, dark until it runs */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class ULightComponent>> PoweredLights;
	TArray<float> PoweredLightIntensities;

	/** Finds the tagged lights in this generator's module and darkens them while it is off */
	void GatherPoweredLights();

	/** Engine speed from 0 (stopped) to 1 (running), the cough or jolt still shaking it, and where the moving parts are */
	float EngineSpeed = 0.0f;
	float Jolt = 0.0f;
	float FlywheelAngle = 0.0f;
	float EnginePhase = 0.0f;
	float NextCoughTime = 0.0f;
	float SmokeOffTime = -1.0f;
	double LastFailTime = -1.0;
	bool bBulbLit = false;

	/** Turns, shakes and lights the parts from the replicated state. Runs on every machine that draws */
	void UpdateMotion(float DeltaSeconds);

	/** Coughs the engine once: a jolt, a part turn of the flywheel and a puff of smoke */
	void Cough(float Strength);

	/** Lights or darkens the bulb glass */
	void SetBulbLit(bool bLit);
};
