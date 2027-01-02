// Arleon — сбор и отпускание душ: F забрать (душу существа или волной с растений), V отпустить.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SoulHarvestComponent.generated.h"

class ASoulActor;
class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;
class APlayerController;
class UAnimSequenceBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSoulHarvested, int32, Souls, float, KarmaDelta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSoulReleased, float, KarmaDelta);

UCLASS(ClassGroup = (Arleon), meta = (BlueprintSpawnableComponent))
class USoulHarvestComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USoulHarvestComponent();

	/** Вызывается из SetupPlayerInputComponent персонажа. */
	void SetupInput(UEnhancedInputComponent* Input, APlayerController* PlayerController);

	/** Удар по герою прерывает сбор и отпускание. */
	void NotifyOwnerHit();

	/** Ближайшая доступная душа в радиусе или nullptr. */
	UFUNCTION(BlueprintPure, Category = "Souls")
	ASoulActor* FindNearestSoul() const;

	/** Удержание F: 0..1, или -1, если F не нажата. */
	UFUNCTION(BlueprintPure, Category = "Souls")
	float GetHarvestProgress() const;

	/** Удержание V: 0..1, или -1. */
	UFUNCTION(BlueprintPure, Category = "Souls")
	float GetReleaseProgress() const;

	/** Чит для прототипа: кольцо травы вокруг героя. */
	void SpawnTestPlants(int32 Count, float Radius, bool bCultivated);

	UPROPERTY(BlueprintAssignable, Category = "Souls")
	FOnSoulHarvested OnSoulHarvested;

	UPROPERTY(BlueprintAssignable, Category = "Souls")
	FOnSoulReleased OnSoulReleased;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Радиус, в котором можно взять или отпустить душу существа, см. */
	UPROPERTY(EditAnywhere, Category = "Souls")
	float SoulReach = 250.f;

	/** Удержание для души существа, с. */
	UPROPERTY(EditAnywhere, Category = "Souls")
	float SoulHoldTime = 0.5f;

	/** Радиус волны сбора с растений, см. */
	UPROPERTY(EditAnywhere, Category = "Souls")
	float PlantWaveRadius = 400.f;

	/** Удержание для волны сбора с растений, с. */
	UPROPERTY(EditAnywhere, Category = "Souls")
	float PlantHoldTime = 0.6f;

	/** Радиус, в котором можно собрать дерево, см (от ствола). */
	UPROPERTY(EditAnywhere, Category = "Souls")
	float TreeReach = 220.f;

	/** Удержание у ствола дерева, с. */
	UPROPERTY(EditAnywhere, Category = "Souls")
	float TreeHoldTime = 1.5f;

	/** Карма за каждое растение с засеянного поля. */
	UPROPERTY(EditAnywhere, Category = "Souls")
	float CultivatedKarmaCost = 1.f;

	/** Анимация сбора (пока пусто — без анимации). */
	UPROPERTY(EditAnywhere, Category = "Souls|Animation")
	TSoftObjectPtr<UAnimSequenceBase> HarvestAnimation;

	/** Анимация отпускания (пока пусто — без анимации). */
	UPROPERTY(EditAnywhere, Category = "Souls|Animation")
	TSoftObjectPtr<UAnimSequenceBase> ReleaseAnimation;

	/** Слот для анимаций сбора: "UpperBody", чтобы герой мог идти во время сбора. */
	UPROPERTY(EditAnywhere, Category = "Souls|Animation")
	FName AnimationSlotName = TEXT("DefaultSlot");

	UPROPERTY(EditAnywhere, Category = "Souls|Debug")
	bool bShowDebugHUD = true;

private:
	enum class EHold : uint8 { None, Harvest, Release };

	void BeginHold(EHold Kind);
	void EndHold(EHold Kind);
	void CompleteHarvest();
	void CompleteRelease();
	int32 HarvestPlants();
	bool CanInteract() const;
	void AddSouls(int32 Amount) const;
	float GetSouls() const;
	float GetMaxSouls() const;
	void PlayAnimation(const TSoftObjectPtr<UAnimSequenceBase>& Animation, float Duration) const;
	void DrawDebugHUD() const;

	EHold Hold = EHold::None;
	float HoldElapsed = 0.f;
	float HoldRequired = 0.f;
	TWeakObjectPtr<ASoulActor> HoldSoul;
	bool bHoldIsSoul = false;
	TWeakObjectPtr<class ASoulPlant> HoldTree;

	class ASoulPlant* FindNearestTree() const;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> HarvestAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ReleaseAction;
};
