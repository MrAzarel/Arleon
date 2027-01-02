// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#include "ArleonGameMode.h"
#include "UI/ArleonHUD.h"
#include "Magic/Souls/SoulPlant.h"
#include "Arleon.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

AArleonGameMode::AArleonGameMode()
{
	HUDClass = AArleonHUD::StaticClass();
}

void AArleonGameMode::StartPlay()
{
	Super::StartPlay();

	// Второй параметр убирает приставку, которую редактор добавляет к имени карты при запуске игры (UEDPIE_0_).
	if (bScatterFloraIfEmpty && !MapsWithoutScatter.Contains(UGameplayStatics::GetCurrentLevelName(this, true)))
	{
		ScatterFlora();
	}
}

void AArleonGameMode::ScatterFlora()
{
	UWorld* World = GetWorld();
	if (TActorIterator<ASoulPlant>(World))
	{
		return; // на карте уже есть растения — ничего не добавляем
	}

	// Центр — точка старта игрока.
	FVector Center = FVector::ZeroVector;
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		Center = It->GetActorLocation();
		break;
	}

	FRandomStream Random(FloraSeed);
	TArray<FVector> Taken;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	auto TryPlace = [&](TSubclassOf<ASoulPlant> Class, float MinSpacing, int32 SoulMin, int32 SoulMax) -> bool
	{
		for (int32 Attempt = 0; Attempt < 12; ++Attempt)
		{
			const float Angle = Random.FRandRange(0.f, 2.f * PI);
			const float Dist = FMath::Sqrt(Random.FRand()) * FloraRadius;
			const FVector XY = Center + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);

			// Не ближе MinSpacing к другим растениям и 3 м от старта.
			if (FVector::Dist2D(XY, Center) < 300.f)
			{
				continue;
			}
			bool bTooClose = false;
			for (const FVector& Other : Taken)
			{
				if (FVector::Dist2D(Other, XY) < MinSpacing)
				{
					bTooClose = true;
					break;
				}
			}
			if (bTooClose)
			{
				continue;
			}

			// Ставим на пологую землю, не на лаву и не на объекты.
			FHitResult Hit;
			const FVector Start = XY + FVector(0.f, 0.f, 3000.f);
			const FVector End = XY - FVector(0.f, 0.f, 3000.f);
			if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility) || Hit.ImpactNormal.Z < 0.85f)
			{
				continue;
			}
			const AActor* HitActor = Hit.GetActor();
			if (HitActor && (HitActor->GetClass()->GetName().Contains(TEXT("Lava")) || HitActor->IsA<APawn>() || HitActor->ActorHasTag(TEXT("ArleonTestRoom"))))
			{
				continue;
			}

			if (ASoulPlant* Plant = World->SpawnActor<ASoulPlant>(Class, Hit.ImpactPoint, FRotator(0.f, Random.FRandRange(0.f, 360.f), 0.f), Params))
			{
				Plant->SoulValue = Random.RandRange(SoulMin, SoulMax);
				Taken.Add(Hit.ImpactPoint);
				return true;
			}
		}
		return false;
	};

	int32 Trees = 0;
	int32 Grass = 0;
	for (int32 i = 0; i < TreeCount; ++i)
	{
		Trees += TryPlace(ASoulTree::StaticClass(), 500.f, 6, 6) ? 1 : 0;
	}
	// Трава кустами по 3–6 штук.
	for (int32 i = 0; i < GrassCount; ++i)
	{
		Grass += TryPlace(ASoulPlant::StaticClass(), 90.f, 1, 2) ? 1 : 0;
	}
	UE_LOG(LogArleon, Log, TEXT("Флора: %d деревьев, %d кустов травы"), Trees, Grass);
}
