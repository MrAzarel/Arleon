// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ArleonGameMode.generated.h"

/**
 *  Simple GameMode for a third person game
 */
UCLASS(abstract)
class AArleonGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	
	/** Constructor */
	AArleonGameMode();

	virtual void StartPlay() override;

protected:
	/** Если на карте нет ни одного растения, расставить траву и деревья вокруг старта (для прототипа). */
	UPROPERTY(EditAnywhere, Category = "Flora")
	bool bScatterFloraIfEmpty = true;

	/** Карты, где растения расставлены вручную: здесь ничего не рассыпать. Имя карты без пути. */
	UPROPERTY(EditAnywhere, Category = "Flora")
	TArray<FString> MapsWithoutScatter = { TEXT("Lvl_Derevnya") };

	UPROPERTY(EditAnywhere, Category = "Flora")
	int32 GrassCount = 70;

	UPROPERTY(EditAnywhere, Category = "Flora")
	int32 TreeCount = 14;

	/** Радиус вокруг точки старта, см. */
	UPROPERTY(EditAnywhere, Category = "Flora")
	float FloraRadius = 3000.f;

	/** Зерно случайности: одинаковая расстановка при каждом запуске. */
	UPROPERTY(EditAnywhere, Category = "Flora")
	int32 FloraSeed = 1917;

private:
	void ScatterFlora();
};



