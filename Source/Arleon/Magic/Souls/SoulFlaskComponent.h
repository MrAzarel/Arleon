// Arleon — фляга душ на поясе героя. По свечению внутри видно, сколько душ осталось.
// Собрана из простых фигур: стеклянный корпус, светящиеся души внутри, горлышко и пробка.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "SoulFlaskComponent.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;

UCLASS(ClassGroup = (Arleon), meta = (BlueprintSpawnableComponent))
class USoulFlaskComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	USoulFlaskComponent();

	/** Кость или сокет меша, к которому крепится фляга. */
	UPROPERTY(EditAnywhere, Category = "Flask")
	FName AttachBone = TEXT("pelvis");

	/** Положение фляги относительно кости: подбери в Blueprint, если висит криво. */
	UPROPERTY(EditAnywhere, Category = "Flask")
	FTransform FlaskOffset = FTransform(FRotator(0.f, 0.f, 90.f), FVector(0.f, -8.f, 22.f));

	/** Цвет душ во фляге. */
	UPROPERTY(EditAnywhere, Category = "Flask")
	FLinearColor SoulColor = FLinearColor(0.55f, 0.85f, 1.f);

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(VisibleAnywhere, Category = "Flask")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Flask")
	TObjectPtr<UStaticMeshComponent> Souls;

	UPROPERTY(VisibleAnywhere, Category = "Flask")
	TObjectPtr<UStaticMeshComponent> Neck;

	UPROPERTY(VisibleAnywhere, Category = "Flask")
	TObjectPtr<UStaticMeshComponent> Cork;

	UPROPERTY(VisibleAnywhere, Category = "Flask")
	TObjectPtr<UPointLightComponent> Glow;

private:
	float GetFill() const;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SoulMaterial;

	float DisplayedFill = 0.f;
	float Time = 0.f;
};
