// Arleon — растение с душой. Собирается волной на F, после сбора вянет.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SoulPlant.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS()
class ASoulPlant : public AActor
{
	GENERATED_BODY()

public:
	ASoulPlant();

	/** Душ за растение: трава 1–2, дерево 6. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Soul")
	int32 SoulValue = 2;

	/** Засеянное поле, огород, сад: сбор снижает карму. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Soul")
	bool bCultivated = false;

	UFUNCTION(BlueprintPure, Category = "Soul")
	bool IsAlive() const { return !bWithered; }

	/** Дерево собирается отдельно, удержанием у ствола. */
	UFUNCTION(BlueprintPure, Category = "Soul")
	bool IsTree() const { return Crown != nullptr; }

	/** Забрать душу: растение вянет. Возвращает число душ. */
	int32 Harvest();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "Soul")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Крона (только у деревьев). */
	UPROPERTY(VisibleAnywhere, Category = "Soul")
	TObjectPtr<UStaticMeshComponent> Crown;

	UPROPERTY(EditAnywhere, Category = "Soul")
	FLinearColor TrunkColor = FLinearColor(0.22f, 0.13f, 0.06f);

	UPROPERTY(EditAnywhere, Category = "Soul")
	FLinearColor AliveColor = FLinearColor(0.15f, 0.55f, 0.12f);

	/** Цвет мёртвой земли. */
	UPROPERTY(EditAnywhere, Category = "Soul")
	FLinearColor WitheredColor = FLinearColor(0.25f, 0.24f, 0.22f);

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CrownMaterial;

	FVector CrownBaseScale;

	bool bWithered = false;
	float WitherProgress = 0.f;
	FVector BaseScale;
};

/** Дерево: 6 душ, сбор удержанием 1,5 с у ствола. */
UCLASS()
class ASoulTree : public ASoulPlant
{
	GENERATED_BODY()

public:
	ASoulTree();
};
