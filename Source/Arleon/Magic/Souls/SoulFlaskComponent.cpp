// Arleon — фляга душ на поясе героя.

#include "SoulFlaskComponent.h"
#include "../SoulAttributeSet.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

USoulFlaskComponent::USoulFlaskComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	auto Setup = [](UStaticMeshComponent* Part)
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		Part->SetGenerateOverlapEvents(false);
	};

	// Колба — сам светящийся шар душ (Souls), вокруг него тёмный обод-оплётка.
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlaskBand"));
	Body->SetupAttachment(this);
	Body->SetRelativeScale3D(FVector(0.125f, 0.09f, 0.015f));
	if (CylinderMesh.Succeeded())
	{
		Body->SetStaticMesh(CylinderMesh.Object);
	}
	Setup(Body);

	Souls = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlaskSouls"));
	Souls->SetupAttachment(this);
	if (SphereMesh.Succeeded())
	{
		Souls->SetStaticMesh(SphereMesh.Object);
	}
	Setup(Souls);

	Neck = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlaskNeck"));
	Neck->SetupAttachment(this);
	Neck->SetRelativeLocation(FVector(0.f, 0.f, 8.f));
	Neck->SetRelativeScale3D(FVector(0.04f, 0.04f, 0.05f));
	if (CylinderMesh.Succeeded())
	{
		Neck->SetStaticMesh(CylinderMesh.Object);
	}
	Setup(Neck);

	Cork = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlaskCork"));
	Cork->SetupAttachment(this);
	Cork->SetRelativeLocation(FVector(0.f, 0.f, 11.5f));
	Cork->SetRelativeScale3D(FVector(0.045f, 0.045f, 0.03f));
	if (CylinderMesh.Succeeded())
	{
		Cork->SetStaticMesh(CylinderMesh.Object);
	}
	Setup(Cork);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlaskGlow"));
	Glow->SetupAttachment(this);
	Glow->SetAttenuationRadius(120.f);
	Glow->SetCastShadows(false);
	Glow->SetIntensity(0.f);
}

void USoulFlaskComponent::BeginPlay()
{
	Super::BeginPlay();

	// Крепим к поясу персонажа.
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		AttachToComponent(Character->GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, AttachBone);
		SetRelativeTransform(FlaskOffset);
	}

	// Корпус тёмного стекла; души внутри — материал рун (Unlit, Color + Intensity).
	if (UMaterialInstanceDynamic* GlassMaterial = Body->CreateDynamicMaterialInstance(0))
	{
		GlassMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.08f, 0.1f, 0.12f));
	}

	if (UMaterialInterface* GlowMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Magic/M_RuneGlow.M_RuneGlow")))
	{
		SoulMaterial = UMaterialInstanceDynamic::Create(GlowMaterial, this);
		SoulMaterial->SetVectorParameterValue(TEXT("Color"), SoulColor);
		Souls->SetMaterial(0, SoulMaterial);
	}

	if (UMaterialInstanceDynamic* CorkMaterial = Cork->CreateDynamicMaterialInstance(0))
	{
		CorkMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.3f, 0.18f, 0.08f));
	}
	if (UMaterialInstanceDynamic* NeckMaterial = Neck->CreateDynamicMaterialInstance(0))
	{
		NeckMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.1f, 0.12f, 0.14f));
	}

	Glow->SetLightColor(SoulColor);
	DisplayedFill = GetFill();
}

float USoulFlaskComponent::GetFill() const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!ASC)
	{
		return 0.f;
	}
	const float Max = ASC->GetNumericAttribute(USoulAttributeSet::GetMaxSoulsAttribute());
	return Max > 0.f ? FMath::Clamp(ASC->GetNumericAttribute(USoulAttributeSet::GetSoulsAttribute()) / Max, 0.f, 1.f) : 0.f;
}

void USoulFlaskComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Time += DeltaTime;

	// Плавно подтягиваем уровень к реальному запасу душ.
	DisplayedFill = FMath::FInterpTo(DisplayedFill, GetFill(), DeltaTime, 4.f);

	// Колба светится тем ярче, чем больше в ней душ; пустая — тусклая.
	const float Pulse = 1.f + 0.06f * FMath::Sin(Time * 3.f) * DisplayedFill;
	const float Size = 0.12f * Pulse;
	Souls->SetRelativeScale3D(FVector(Size, Size * 0.7f, Size * 1.15f));

	if (SoulMaterial)
	{
		SoulMaterial->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(FLinearColor(0.15f, 0.17f, 0.2f), SoulColor, FMath::Min(1.f, DisplayedFill * 3.f)));
		SoulMaterial->SetScalarParameterValue(TEXT("Intensity"), FMath::Lerp(0.6f, 14.f, DisplayedFill) * Pulse);
	}
	Glow->SetIntensity(FMath::Lerp(0.f, 250.f, DisplayedFill) * Pulse);
}
