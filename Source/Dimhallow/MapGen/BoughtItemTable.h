// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Blueprint/UserWidget.h"
#include "BoughtItemTable.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
class UTextBlock;
class UWidgetComponent;

/**
 *  Name written on the front of a bought item table, built in code so it can use the Korean UI font
 */
UCLASS()
class DIMHALLOW_API UTableNameWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Shows the owner's name */
	void SetName(const FString& Name);

protected:

	/** Builds the text in code */
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** The owner's name */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;

	/** Name to show once the text exists */
	FString PendingName;
};

/**
 *  Table the server puts at a player's bought item spot in the start module, one per player, with the owner's name
 *  on the front edge so everyone knows whose items are on it. Synced to all players
 */
UCLASS()
class DIMHALLOW_API ABoughtItemTable : public AActor
{
	GENERATED_BODY()

	/** Keeps the table and the name plate unscaled relative to each other */
	UPROPERTY(VisibleAnywhere, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> Root;

	/** The table itself */
	UPROPERTY(VisibleAnywhere, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> TableMesh;

	/** Owner's name on the front edge */
	UPROPERTY(VisibleAnywhere, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UWidgetComponent> NamePlate;

	/** Painted board behind the name, so it reads as a tag fixed to the table */
	UPROPERTY(VisibleAnywhere, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> PlateBoard;

public:

	/** Constructor */
	ABoughtItemTable();

	/** Server: sets the table model, its size and the owner's name. Synced to all players */
	void Setup(UStaticMesh* InMesh, const FVector& InScale, const FString& InOwnerName);

	/** How far the name plate sits below the top of the table */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bought Table", meta = (ClampMin = 0, Units = "cm"))
	float NameDrop = 9.0f;

	/** Size of the name text in the world */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bought Table", meta = (ClampMin = 0.01))
	float NameScale = 0.25f;

	/** Width, thickness and height of the board behind the name */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bought Table", meta = (Units = "cm"))
	FVector PlateSize = FVector(100.0f, 1.5f, 14.0f);

	/** Paint of the board behind the name */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bought Table")
	TObjectPtr<UMaterialInterface> PlateMaterial;

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	/** Table model */
	UPROPERTY(ReplicatedUsing = OnRep_Setup)
	TObjectPtr<UStaticMesh> Mesh;

	/** Table size */
	UPROPERTY(ReplicatedUsing = OnRep_Setup)
	FVector Scale = FVector::OneVector;

	/** Owner's name */
	UPROPERTY(ReplicatedUsing = OnRep_Setup)
	FString OwnerName;

	/** Applies the model, size and name on this machine */
	UFUNCTION()
	void OnRep_Setup();
};
