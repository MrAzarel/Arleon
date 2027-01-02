// Arleon — оружие и поведение врагов: мечник (ближний бой) или лучник (держит дистанцию и стреляет).
// Модели собраны из простых фигур, как топор героя. Поведение ведётся отсюда, а StateTree
// шаблона (кружит, почти не бьёт) для таких врагов останавливается.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ArleonEnemyWeaponComponent.generated.h"

class USceneComponent;
class UStaticMesh;
class ACharacter;
class APawn;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EArleonEnemyWeapon : uint8
{
	Random UMETA(DisplayName = "Случайно (меч 2/3, лук 1/3)"),
	Sword  UMETA(DisplayName = "Меч"),
	Bow    UMETA(DisplayName = "Лук"),
	None   UMETA(DisplayName = "Без оружия")
};

UCLASS(ClassGroup = (Arleon), meta = (BlueprintSpawnableComponent))
class UArleonEnemyWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UArleonEnemyWeaponComponent();

	/** Какое оружие в итоге досталось (после Random). */
	UFUNCTION(BlueprintPure, Category = "Enemy Weapon")
	EArleonEnemyWeapon GetWeapon() const { return ResolvedWeapon; }

	/** Урон удара в ближнем бою с этим оружием (подставляется в MeleeDamage врага). */
	float GetMeleeDamage() const;

	/** Враг умер: перестать стрелять и атаковать. */
	void NotifyOwnerDied();

	/** По врагу попали: прервать удар или выстрел, короткое оглушение. */
	void NotifyOwnerHit();

	/** Слот анимаций врага (берётся из монтажа атак шаблона). */
	void SetAttackSlot(FName Slot) { AttackSlot = Slot; }

	/** Выбор оружия. Случайный выбор зависит от имени врага, поэтому не меняется между запусками. */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon")
	EArleonEnemyWeapon Weapon = EArleonEnemyWeapon::Random;

	/** Урон меча по герою (у героя 100 здоровья). */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Sword")
	float SwordDamage = 10.f;

	/** Урон лучника, если герой подошёл вплотную. */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Bow")
	float BowMeleeDamage = 4.f;

	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Bow")
	float ArrowDamage = 8.f;

	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Bow")
	float ArrowSpeed = 2600.f;

	/** С какого расстояния стреляет, см. */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Bow")
	float BowRange = 2500.f;

	/** Ближе — не стреляет, а бьёт. */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Bow")
	float BowMinRange = 300.f;

	/** Пауза между выстрелами, с. */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Bow")
	float ShotInterval = 2.6f;

	/** Сколько целится перед выстрелом, с: в это время видно натянутую тетиву. */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Bow")
	float AimTime = 0.7f;

	/** Лучник держится на таком расстоянии от героя, см: ближе — отходит, дальше — подходит. */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Bow")
	float ArcherMinDistance = 800.f;

	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Bow")
	float ArcherMaxDistance = 1800.f;

	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Bow")
	float ArcherMoveSpeed = 380.f;

	// ---- Поведение ----

	/** Вести поведение отсюда и остановить StateTree шаблона. */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|AI")
	bool bUseArleonAI = true;

	/** Дальше этого герой не замечается, см. */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|AI")
	float SightRange = 3000.f;

	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Sword")
	float SwordChaseSpeed = 450.f;

	/** С какого расстояния мечник бьёт, см (от центра до центра). */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Sword")
	float SwordReach = 190.f;

	/** Длительность удара мечом и момент попадания (доля). */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Sword")
	float SwordAttackTime = 0.95f;

	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Sword", meta = (ClampMin = "0", ClampMax = "1"))
	float SwordHitMoment = 0.5f;

	/** Пауза между ударами, с (случайно в этих пределах). */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Sword")
	float AttackPauseMin = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Sword")
	float AttackPauseMax = 1.3f;

	/** Оглушение после попадания по врагу, с. */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|AI")
	float HitStunTime = 0.45f;

	/** Удары мечом (анимации Quaternius на Manny). */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Sword")
	TArray<TSoftObjectPtr<class UAnimSequenceBase>> SwordAnimations;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void BuildSword();
	void BuildBow();
	void UpdateBow(float DeltaTime);
	void Shoot(const APawn* Target);
	void UpdateAI(float DeltaTime);
	void UpdateSword(float DeltaTime, APawn* Target, float Dist);
	void UpdateArcherMovement(float DeltaTime, APawn* Target, float Dist);
	void StopTemplateAI();
	void FaceTarget(const APawn* Target, float DeltaTime, float Speed);
	void SwordHit(APawn* Target);
	class AAIController* GetAI() const;
	bool HasLineOfSight(const APawn* Target, const FVector& From) const;
	USceneComponent* MakeRoot(FName Socket, const FTransform& Offset);
	UStaticMeshComponent* AddPart(USceneComponent* Root, const TCHAR* Name, UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation, const FVector& Scale, const FLinearColor& Color);

	ACharacter* GetCharacter() const;

	EArleonEnemyWeapon ResolvedWeapon = EArleonEnemyWeapon::None;
	bool bDead = false;
	float ShotCooldown = 1.5f;
	float CombatNotifyCooldown = 0.f;
	float AimRemaining = -1.f;

	FName AttackSlot = TEXT("DefaultSlot");
	bool bTemplateAIStopped = false;
	float AttackElapsed = -1.f;   // < 0 — не бьём
	bool bSwordHitDone = false;
	int32 SwordComboIndex = 0;
	float AttackPause = 0.5f;
	float StunRemaining = 0.f;
	float RepathTimer = 0.f;
	TWeakObjectPtr<class UAnimMontage> AttackMontage;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> WeaponRoot;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> String;
};
