// Arleon — оружие врагов: меч (ближний бой) или лук (стреляет издалека).
// Модели собраны из простых фигур, как топор героя. Лучник стоит на месте и стреляет,
// а вблизи отбивается обычными ударами врага из шаблона.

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

	/** Враг умер: перестать стрелять. */
	void NotifyOwnerDied();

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

	/** Лучник стоит на месте (не бежит за героем). */
	UPROPERTY(EditAnywhere, Category = "Enemy Weapon|Bow")
	bool bArcherHoldsPosition = true;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void BuildSword();
	void BuildBow();
	void UpdateBow(float DeltaTime);
	void Shoot(const APawn* Target);
	bool HasLineOfSight(const APawn* Target, const FVector& From) const;
	USceneComponent* MakeRoot(FName Socket, const FTransform& Offset);
	UStaticMeshComponent* AddPart(USceneComponent* Root, const TCHAR* Name, UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation, const FVector& Scale, const FLinearColor& Color);

	ACharacter* GetCharacter() const;

	EArleonEnemyWeapon ResolvedWeapon = EArleonEnemyWeapon::None;
	bool bDead = false;
	float ShotCooldown = 1.5f;
	float AimRemaining = -1.f;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> WeaponRoot;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> String;
};
