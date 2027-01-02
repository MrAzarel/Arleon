// Arleon — ближний бой: рунный топор отца, комбо из трёх ударов на ЛКМ, блок на ПКМ.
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
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMeleeBlocked, AActor*, Attacker, bool, bParried);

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

	/** Поднять топор для блока (ПКМ). */
	UFUNCTION(BlueprintCallable, Category = "Melee|Block")
	void StartBlock();

	UFUNCTION(BlueprintCallable, Category = "Melee|Block")
	void StopBlock();

	UFUNCTION(BlueprintPure, Category = "Melee|Block")
	bool IsBlocking() const { return bBlocking; }

	/**
	 * Вызывается из ApplyDamage героя. true — удар принят топором, урон не проходит.
	 * В первые ParryWindow секунд блока — парирование: атакующий отлетает и теряет удар.
	 */
	bool TryBlockHit(AActor* Attacker, float& InOutDamage);

	UPROPERTY(BlueprintAssignable, Category = "Melee")
	FOnMeleeHit OnHit;

	UPROPERTY(BlueprintAssignable, Category = "Melee|Block")
	FOnMeleeBlocked OnBlocked;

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

	// ---- Блок ----

	/** Половина угла, в котором блок держит удары, градусы. */
	UPROPERTY(EditAnywhere, Category = "Melee|Block", meta = (ClampMin = "10", ClampMax = "180"))
	float BlockHalfAngle = 70.f;

	/** Какая доля урона проходит сквозь блок. */
	UPROPERTY(EditAnywhere, Category = "Melee|Block", meta = (ClampMin = "0", ClampMax = "1"))
	float BlockDamageFraction = 0.f;

	/** Окно парирования с начала блока, с. */
	UPROPERTY(EditAnywhere, Category = "Melee|Block")
	float ParryWindow = 0.25f;

	/** Насколько отбрасывает героя принятый удар, см/с. */
	UPROPERTY(EditAnywhere, Category = "Melee|Block")
	float BlockPushback = 250.f;

	/** Насколько отбрасывает врага парирование, см/с. */
	UPROPERTY(EditAnywhere, Category = "Melee|Block")
	float ParryKnockback = 700.f;

	/** Поза блока (повторяется, пока держишь ПКМ). */
	UPROPERTY(EditAnywhere, Category = "Melee|Animation")
	TSoftObjectPtr<UAnimSequenceBase> BlockIdleAnimation;

	/** Удар по блоку. */
	UPROPERTY(EditAnywhere, Category = "Melee|Animation")
	TSoftObjectPtr<UAnimSequenceBase> BlockHitAnimation;

	/** Парирование. */
	UPROPERTY(EditAnywhere, Category = "Melee|Animation")
	TSoftObjectPtr<UAnimSequenceBase> ParryAnimation;

	// ---- Оружие ----

	/** Готовая модель оружия. Пусто — топор-заглушка из простых фигур. */
	UPROPERTY(EditAnywhere, Category = "Melee|Weapon")
	TSoftObjectPtr<UStaticMesh> WeaponMesh;

	/** Сокет или кость руки. */
	UPROPERTY(EditAnywhere, Category = "Melee|Weapon")
	FName WeaponSocket = TEXT("hand_r");

	/**
	 * Хват считается сам по костям пальцев (рукоять поперёк ладони, лезвие вперёд).
	 * Если выключить — топор просто крепится к сокету со смещением WeaponOffset.
	 */
	UPROPERTY(EditAnywhere, Category = "Melee|Weapon")
	bool bAutoGrip = true;

	/** Доводка положения в руке поверх автоматического хвата: подбери, если топор держится криво. */
	UPROPERTY(EditAnywhere, Category = "Melee|Weapon")
	FTransform WeaponOffset = FTransform(FRotator(0.f, 0.f, 0.f), FVector(0.f, 0.f, 0.f));

	UPROPERTY(EditAnywhere, Category = "Melee|Debug")
	bool bDrawDebug = false;

private:
	void StartSwing(int32 Index);
	void DoHitTrace();
	void BuildWeapon();
	bool ComputeAutoGrip(FTransform& OutGrip) const;
	bool PlayAnim(const TSoftObjectPtr<UAnimSequenceBase>& Animation, float Duration, int32 LoopCount = 1) const;
	void StopAnim(float BlendOut) const;

	bool bAttacking = false;
	bool bHitDone = false;
	bool bComboQueued = false;
	int32 ComboIndex = 0;
	float Elapsed = 0.f;

	bool bBlocking = false;
	double BlockStartTime = -100.0;
	float BlockReactionRemaining = 0.f;
	bool bSavedOrientToMovement = true;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> WeaponRoot;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AttackAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BlockAction;
};
