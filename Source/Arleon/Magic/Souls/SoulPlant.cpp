// Arleon — растение с душой.

#include "SoulPlant.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ASoulPlant::ASoulPlant()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Mesh->SetRelativeScale3D(FVector(0.25f, 0.25f, 0.5f));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 25.f)); // у конуса опорная точка в центре

	// Заглушка: конус вместо куста.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	if (ConeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(ConeMesh.Object);
	}
}

void ASoulPlant::BeginPlay()
{
	Super::BeginPlay();
	BaseScale = Mesh->GetRelativeScale3D();
	Material = Mesh->CreateDynamicMaterialInstance(0);
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), AliveColor);
	}
}

int32 ASoulPlant::Harvest()
{
	if (bWithered)
	{
		return 0;
	}
	bWithered = true;
	WitherProgress = 0.f;
	SetActorTickEnabled(true);
	return SoulValue;
}

void ASoulPlant::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Растение вянет за 0,8 с: сереет и никнет.
	WitherProgress = FMath::Min(1.f, WitherProgress + DeltaSeconds / 0.8f);
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(AliveColor, WitheredColor, WitherProgress));
	}
	const float ScaleZ = BaseScale.Z * (1.f - 0.6f * WitherProgress);
	Mesh->SetRelativeScale3D(FVector(BaseScale.X * (1.f + 0.3f * WitherProgress), BaseScale.Y * (1.f + 0.3f * WitherProgress), ScaleZ));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 50.f * ScaleZ));

	if (WitherProgress >= 1.f)
	{
		SetActorTickEnabled(false);
	}
}
