// Arleon — камера героя: близко из-за плеча, в бою дальше.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatCameraComponent.generated.h"

class USpringArmComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCombatStateChanged, bool, bInCombat);

/**
 * Знает, идёт ли бой, и держит камеру на нужном расстоянии.
 * Вне боя камера стоит близко за плечом (ExploreArmLength). В бою плавно отъезжает
 * на CombatArmLength и держится там до конца боя, затем возвращается.
 *
 * Бой продлевает NotifyCombat(): её вызывают враги, пока видят героя, и любой удар
 * между героем и врагом. Без вызовов бой заканчивается через CombatExitDelay секунд.
 */
UCLASS(ClassGroup = (Arleon), meta = (BlueprintSpawnableComponent))
class UCombatCameraComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatCameraComponent();

	void SetCameraBoom(USpringArmComponent* Boom) { CameraBoom = Boom; }

	/** Начинает бой или продлевает его. */
	UFUNCTION(BlueprintCallable, Category = "Combat Camera")
	void NotifyCombat();

	UFUNCTION(BlueprintPure, Category = "Combat Camera")
	bool IsInCombat() const { return bInCombat; }

	/** То же, что NotifyCombat, для любого актёра: если у него нет этого компонента, ничего не делает. */
	static void NotifyCombatFor(const AActor* Actor);

	UPROPERTY(BlueprintAssignable, Category = "Combat Camera")
	FOnCombatStateChanged OnCombatStateChanged;

	/** Расстояние до камеры вне боя, см. */
	UPROPERTY(EditAnywhere, Category = "Combat Camera", meta = (ClampMin = "50"))
	float ExploreArmLength = 250.f;

	/** Расстояние до камеры в бою, см. */
	UPROPERTY(EditAnywhere, Category = "Combat Camera", meta = (ClampMin = "50"))
	float CombatArmLength = 380.f;

	/** Скорость отъезда в начале боя. Больше — быстрее. */
	UPROPERTY(EditAnywhere, Category = "Combat Camera", meta = (ClampMin = "0.1"))
	float ZoomOutSpeed = 4.f;

	/** Скорость возврата к плечу после боя. */
	UPROPERTY(EditAnywhere, Category = "Combat Camera", meta = (ClampMin = "0.1"))
	float ZoomInSpeed = 2.f;

	/** Сколько секунд после последнего признака боя он ещё считается идущим. */
	UPROPERTY(EditAnywhere, Category = "Combat Camera", meta = (ClampMin = "0"))
	float CombatExitDelay = 4.f;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<USpringArmComponent> CameraBoom;

	bool bInCombat = false;
	float CombatRemaining = 0.f;
};
