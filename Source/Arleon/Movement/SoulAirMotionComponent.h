// Arleon — движение от заклинаний Воздуха: перенос по прямой (Рывок, Притяжение) и Полёт.
// Живёт на герое и тикает сам: способности GAS завершаются сразу после каста,
// и их таймеры при этом сбрасываются, поэтому длительные эффекты держит этот компонент.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SoulAirMotionComponent.generated.h"

class ACharacter;

UCLASS(ClassGroup = (Arleon), meta = (BlueprintSpawnableComponent))
class USoulAirMotionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USoulAirMotionComponent();

	/** Быстро перенести героя в точку за Duration секунд. Стена останавливает перенос. */
	void StartTravel(const FVector& Target, float Duration, const FVector& ExitVelocity);

	/** Полёт на Duration секунд. Если уже летим — время добавляется к оставшемуся. */
	void StartFlight(float Duration, float FlySpeed, float LiftSpeed);

	/** Вихрь: в верхней точке подброса герой зависает на Duration секунд (как короткий Полёт). */
	void HoverAtApex(float Duration);

	UFUNCTION(BlueprintPure, Category = "Air")
	bool IsFlying() const { return FlightRemaining > 0.f; }

	UFUNCTION(BlueprintPure, Category = "Air")
	bool IsTravelling() const { return bTravelling; }

	UFUNCTION(BlueprintPure, Category = "Air")
	float GetFlightRemaining() const { return FlightRemaining; }

	/** Прервать всё (смерть, телепорт). */
	void StopAll();

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	ACharacter* GetCharacter() const;
	bool IsTraversing() const;
	void FinishTravel(bool bBlocked);
	void EndFlight();

	bool bTravelling = false;
	FVector TravelStart = FVector::ZeroVector;
	FVector TravelEnd = FVector::ZeroVector;
	FVector TravelExitVelocity = FVector::ZeroVector;
	float TravelDuration = 0.f;
	float TravelElapsed = 0.f;

	float FlightRemaining = 0.f;
	float PendingHover = 0.f;
	bool bHoverLeftGround = false;
	float SavedMaxFlySpeed = 600.f;
	float SavedBrakingFlying = 0.f;
};
