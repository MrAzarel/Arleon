// Arleon — душа погибшего существа. Висит над телом 8 с, потом сама уходит в Театр Душ.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SoulActor.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;

UENUM(BlueprintType)
enum class ESoulFate : uint8
{
	Waiting,    // висит над телом
	Absorbed,   // летит во флягу героя
	Released,   // отпущена героем в Театр Душ
	Departed    // ушла сама, никто не тронул
};

UCLASS()
class ASoulActor : public AActor
{
	GENERATED_BODY()

public:
	ASoulActor();

	/** Создать душу над телом. */
	static ASoulActor* SpawnSoul(UWorld* World, const FVector& BodyLocation, int32 Souls, float KarmaCost, const FText& SourceName);

	/** Сколько душ даст сбор. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Soul")
	int32 SoulValue = 20;

	/** На сколько упадёт карма при сборе и вырастет при отпускании. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Soul")
	float KarmaCost = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Soul")
	FText SourceName;

	/** Сколько секунд душа ждёт над телом. */
	UPROPERTY(EditAnywhere, Category = "Soul")
	float Lifetime = 8.f;

	UFUNCTION(BlueprintPure, Category = "Soul")
	bool IsAvailable() const { return Fate == ESoulFate::Waiting; }

	UFUNCTION(BlueprintPure, Category = "Soul")
	float GetTimeLeft() const { return FMath::Max(0.f, Lifetime - Age); }

	/** Забрать во флягу: душа летит к Target. */
	void Absorb(AActor* Target);

	/** Отпустить: душа поднимается и исчезает. */
	void Release();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "Soul")
	TObjectPtr<UStaticMeshComponent> Orb;

	UPROPERTY(VisibleAnywhere, Category = "Soul")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(EditAnywhere, Category = "Soul")
	FLinearColor SoulColor = FLinearColor(0.6f, 0.85f, 1.f);

private:
	void SetGlow(float Intensity, float Scale);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	UPROPERTY(Transient)
	TObjectPtr<AActor> AbsorbTarget;

	ESoulFate Fate = ESoulFate::Waiting;
	FVector BaseLocation;
	FVector FateStartLocation;
	float Age = 0.f;
	float FateTime = 0.f;
};
