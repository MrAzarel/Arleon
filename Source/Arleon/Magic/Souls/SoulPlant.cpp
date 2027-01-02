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
		Material->SetVectorParameterValue(TEXT("Color"), Crown ? TrunkColor : AliveColor);
	}
	if (Crown)
	{
		CrownBaseScale = Crown->GetRelativeScale3D();
		CrownMaterial = Crown->CreateDynamicMaterialInstance(0);
		if (CrownMaterial)
		{
			CrownMaterial->SetVectorParameterValue(TEXT("Color"), AliveColor);
		}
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

	if (Crown)
	{
		// Дерево засыхает: ствол стоит, крона сереет и съёживается.
		if (CrownMaterial)
		{
			CrownMaterial->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(AliveColor, WitheredColor, WitherProgress));
		}
		Crown->SetRelativeScale3D(CrownBaseScale * (1.f - 0.45f * WitherProgress));
		if (WitherProgress >= 1.f)
		{
			SetActorTickEnabled(false);
		}
		return;
	}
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

// ---------------------------------------------------------------------------

ASoulTree::ASoulTree()
{
	SoulValue = 6;

	// Ствол — цилиндр 40 x 300 см, крона — конус.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));

	if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
	}
	Mesh->SetRelativeScale3D(FVector(0.4f, 0.4f, 3.f));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));

	Crown = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crown"));
	Crown->SetupAttachment(RootComponent);
	if (ConeMesh.Succeeded())
	{
		Crown->SetStaticMesh(ConeMesh.Object);
	}
	Crown->SetRelativeScale3D(FVector(2.2f, 2.2f, 3.f));
	Crown->SetRelativeLocation(FVector(0.f, 0.f, 380.f));
	Crown->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
