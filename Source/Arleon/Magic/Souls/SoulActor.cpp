// Arleon — душа погибшего существа.

#include "SoulActor.h"
#include "Arleon.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ASoulActor::ASoulActor()
{
	PrimaryActorTick.bCanEverTick = true;

	Orb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Orb"));
	SetRootComponent(Orb);
	Orb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Orb->SetCastShadow(false);
	Orb->SetRelativeScale3D(FVector(0.25f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		Orb->SetStaticMesh(SphereMesh.Object);
	}

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Orb);
	Light->SetIntensity(1500.f);
	Light->SetAttenuationRadius(350.f);
	Light->SetCastShadows(false);
}

ASoulActor* ASoulActor::SpawnSoul(UWorld* World, const FVector& BodyLocation, int32 Souls, float KarmaCost, const FText& SourceName)
{
	if (!World)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASoulActor* Soul = World->SpawnActor<ASoulActor>(ASoulActor::StaticClass(), BodyLocation + FVector(0.f, 0.f, 120.f), FRotator::ZeroRotator, Params);
	if (Soul)
	{
		Soul->SoulValue = Souls;
		Soul->KarmaCost = KarmaCost;
		Soul->SourceName = SourceName;
	}
	return Soul;
}

void ASoulActor::BeginPlay()
{
	Super::BeginPlay();

	BaseLocation = GetActorLocation();
	Light->SetLightColor(SoulColor);

	// Материал рун пользователя (Unlit, Color + Intensity); если его нет — серая сфера.
	if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Magic/M_RuneGlow.M_RuneGlow")))
	{
		Material = UMaterialInstanceDynamic::Create(Glow, this);
		Material->SetVectorParameterValue(TEXT("Color"), SoulColor);
		Orb->SetMaterial(0, Material);
	}
	SetGlow(8.f, 1.f);
}

void ASoulActor::SetGlow(float Intensity, float Scale)
{
	if (Material)
	{
		Material->SetScalarParameterValue(TEXT("Intensity"), Intensity);
	}
	Orb->SetRelativeScale3D(FVector(0.25f * Scale));
	Light->SetIntensity(1500.f * FMath::Clamp(Intensity / 8.f, 0.f, 3.f));
}

void ASoulActor::Absorb(AActor* Target)
{
	if (Fate != ESoulFate::Waiting)
	{
		return;
	}
	Fate = ESoulFate::Absorbed;
	AbsorbTarget = Target;
	FateStartLocation = GetActorLocation();
	FateTime = 0.f;
}

void ASoulActor::Release()
{
	if (Fate != ESoulFate::Waiting)
	{
		return;
	}
	Fate = ESoulFate::Released;
	FateStartLocation = GetActorLocation();
	FateTime = 0.f;
	SoulColor = FLinearColor(1.f, 0.95f, 0.75f); // тёплый свет: душа уходит перерождаться
	Light->SetLightColor(SoulColor);
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), SoulColor);
	}
}

void ASoulActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;

	switch (Fate)
	{
	case ESoulFate::Waiting:
	{
		// Покачивается и пульсирует. В последние 2 секунды тускнеет — скоро уйдёт.
		const float Bob = FMath::Sin(Age * 2.5f) * 12.f;
		SetActorLocation(BaseLocation + FVector(0.f, 0.f, Bob));
		const float Fade = FMath::Clamp(GetTimeLeft() / 2.f, 0.f, 1.f);
		const float Pulse = 1.f + 0.15f * FMath::Sin(Age * 6.f);
		SetGlow(8.f * Pulse * (0.3f + 0.7f * Fade), Pulse);

		if (Age >= Lifetime)
		{
			// Никто не тронул: душа сама уходит в Театр Душ. Карма не меняется.
			Fate = ESoulFate::Departed;
			FateStartLocation = GetActorLocation();
			FateTime = 0.f;
		}
		break;
	}

	case ESoulFate::Absorbed:
	{
		// Летит к фляге на поясе героя.
		FateTime += DeltaSeconds;
		const float A = FMath::Clamp(FateTime / 0.4f, 0.f, 1.f);
		const FVector Target = AbsorbTarget ? AbsorbTarget->GetActorLocation() + FVector(0.f, 0.f, -10.f) : FateStartLocation;
		SetActorLocation(FMath::Lerp(FateStartLocation, Target, FMath::InterpEaseIn(0.f, 1.f, A, 2.f)));
		SetGlow(12.f, FMath::Lerp(1.f, 0.3f, A));
		if (A >= 1.f)
		{
			Destroy();
		}
		break;
	}

	case ESoulFate::Released:
	case ESoulFate::Departed:
	{
		// Поднимается вверх и гаснет.
		FateTime += DeltaSeconds;
		const float Duration = Fate == ESoulFate::Released ? 1.5f : 1.0f;
		const float A = FMath::Clamp(FateTime / Duration, 0.f, 1.f);
		SetActorLocation(FateStartLocation + FVector(0.f, 0.f, 400.f * FMath::InterpEaseIn(0.f, 1.f, A, 2.f)));
		SetGlow((Fate == ESoulFate::Released ? 20.f : 6.f) * (1.f - A), FMath::Lerp(1.f, 0.5f, A));
		if (A >= 1.f)
		{
			Destroy();
		}
		break;
	}
	}
}
