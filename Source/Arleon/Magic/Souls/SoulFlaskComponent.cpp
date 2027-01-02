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

USoulFlaskComponent::USoulFlaskComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

}

// Части фляги создаются в BeginPlay, а не в конструкторе: подобъекты внутри компонента
// в Blueprint-персонаже цепляются к шаблону (ошибка «Template Mismatch during attachment»).
void USoulFlaskComponent::BuildParts()
{
	AActor* Owner = GetOwner();
	UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* CylinderMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	auto MakePart = [this, Owner](const TCHAR* Name, UStaticMesh* Mesh, const FVector& Location, const FVector& Scale)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner, Name);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		Part->SetGenerateOverlapEvents(false);
		Part->SetupAttachment(this);
		Part->RegisterComponent();
		Part->SetRelativeLocation(Location);
		Part->SetRelativeScale3D(Scale);
		return Part;
	};

	// Колба — сам светящийся шар душ (Souls), вокруг него тёмный обод-оплётка.
	Body = MakePart(TEXT("FlaskBand"), CylinderMesh, FVector::ZeroVector, FVector(0.125f, 0.09f, 0.015f));
	Souls = MakePart(TEXT("FlaskSouls"), SphereMesh, FVector::ZeroVector, FVector(0.1f));
	Neck = MakePart(TEXT("FlaskNeck"), CylinderMesh, FVector(0.f, 0.f, 8.f), FVector(0.04f, 0.04f, 0.05f));
	Cork = MakePart(TEXT("FlaskCork"), CylinderMesh, FVector(0.f, 0.f, 11.5f), FVector(0.045f, 0.045f, 0.03f));

	Glow = NewObject<UPointLightComponent>(Owner, TEXT("FlaskGlow"));
	Glow->SetupAttachment(this);
	Glow->RegisterComponent();
	Glow->SetAttenuationRadius(120.f);
	Glow->SetCastShadows(false);
	Glow->SetIntensity(0.f);
}

void USoulFlaskComponent::BeginPlay()
{
	Super::BeginPlay();

	BuildParts();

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
	if (!Souls || !Glow)
	{
		return;
	}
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
