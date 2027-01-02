// Arleon — стрела лучника: летит по дуге, ранит первого, в кого попала.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ArleonArrow.generated.h"

class USphereComponent;
class UProjectileMovementComponent;

UCLASS()
class AArleonArrow : public AActor
{
	GENERATED_BODY()

public:
	AArleonArrow();

	/** Запустить стрелу: кто стрелял, куда и с каким уроном. */
	void Launch(AActor* Shooter, const FVector& Velocity, float InDamage);

protected:
	UPROPERTY(VisibleAnywhere, Category = "Arrow")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Arrow")
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(VisibleAnywhere, Category = "Arrow")
	TObjectPtr<UStaticMeshComponent> Shaft;

	UPROPERTY(VisibleAnywhere, Category = "Arrow")
	TObjectPtr<UStaticMeshComponent> Head;

	UFUNCTION()
	void OnArrowHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

private:
	float Damage = 8.f;
	bool bSpent = false;
};
