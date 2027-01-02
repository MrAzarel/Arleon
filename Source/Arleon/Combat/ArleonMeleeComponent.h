// Arleon — ближний бой: рунный топор-заглушка и комбо из трёх ударов на ЛКМ.
// По дизайну герой дерётся слабо: оружие — запасной вариант, магия сильнее.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ArleonMeleeComponent.generated.h"

class UAnimSequenceBase;
class UStaticMesh;
class UStaticMeshComponent;
class USceneComponent;
class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;
class APlayerController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMeleeHit, AActor*, Target, float, Damage);

UCLASS(ClassGroup = (Arleon), meta = (BlueprintSpawnableComponent))
class UArleonMeleeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UArleonMeleeComponent();

	void SetupInput(UEnhancedInputComponent* Input, APlayerController* PlayerController);

	/** Удар: первый, или следующий в комбо, если нажать во время текущего. */
	UFUNCTION(BlueprintCallable, Category = "Melee")
	void Attack();

	/** Прервать удар (уворот, получение урона). */
	UFUNCTION(BlueprintCallable, Category = "Melee")
	void CancelAttack();

	UFUNCTION(BlueprintPure, Category = "Melee")
	bool IsAttacking() const { return bAttacking; }

	UPROPERTY(BlueprintAssignable, Category = "Melee")
	FOnMeleeHit OnHit;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Урон одного удара. У врагов шаблона 3 ед. здоровья: топор убивает за 3 удара, Искра души — за 1. */
	UPROPERTY(EditAnywhere, Category = "Melee")
	float Damage = 1.f;

	/** Третий удар комбо сильнее. */
	UPROPERTY(EditAnywhere, Category = "Melee")
	float FinisherDamageMultiplier = 2.f;

	/** Дальность удара от центра героя, см. */
	UPROPERTY(EditAnywhere, Category = "Melee")
	float Reach = 170.f;

	/** Ширина взмаха, см. */
	UPROPERTY(EditAnywhere, Category = "Melee")
	float SweepRadius = 60.f;

	UPROPERTY(EditAnywhere, Category = "Melee")
	float KnockbackImpulse = 250.f;

	/** Длительность одного удара, с. Анимация ускоряется под неё. */
	UPROPERTY(EditAnywhere, Category = "Melee")
	float AttackDuration = 0.55f;

	/** Момент попадания внутри удара, доля 0..1. */
	UPROPERTY(EditAnywhere, Category = "Melee", meta = (ClampMin = "0", ClampMax = "1"))
	float HitMoment = 0.45f;

	/** С какой доли удара можно заказать следующий удар комбо. */
	UPROPERTY(EditAnywhere, Category = "Melee", meta = (ClampMin = "0", ClampMax = "1"))
	float ComboInputFrom = 0.3f;

	/** Анимации ударов по порядку комбо. */
	UPROPERTY(EditAnywhere, Category = "Melee|Animation")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> AttackAnimations;

	UPROPERTY(EditAnywhere, Category = "Melee|Animation")
	FName AnimationSlotName = TEXT("DefaultSlot");

	// ---- Оружие ----

	/** Готовая модель оружия. Пусто — топор-заглушка из простых фигур. */
	UPROPERTY(EditAnywhere, Category = "Melee|Weapon")
	TSoftObjectPtr<UStaticMesh> WeaponMesh;

	/** Сокет или кость руки. */
	UPROPERTY(EditAnywhere, Category = "Melee|Weapon")
	FName WeaponSocket = TEXT("hand_r");

	/** Положение оружия в руке: подбери в Blueprint, если топор держится криво. */
	UPROPERTY(EditAnywhere, Category = "Melee|Weapon")
	FTransform WeaponOffset = FTransform(FRotator(0.f, 0.f, 0.f), FVector(0.f, 0.f, 0.f));

	UPROPERTY(EditAnywhere, Category = "Melee|Debug")
	bool bDrawDebug = false;

private:
	void StartSwing(int32 Index);
	void DoHitTrace();
	void BuildWeapon();

	bool bAttacking = false;
	bool bHitDone = false;
	bool bComboQueued = false;
	int32 ComboIndex = 0;
	float Elapsed = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> WeaponRoot;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AttackAction;
};
