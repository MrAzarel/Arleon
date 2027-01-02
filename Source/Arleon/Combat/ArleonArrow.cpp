// Arleon — стрела лучника.

#include "ArleonArrow.h"
#include "CombatDamageable.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AArleonArrow::AArleonArrow()
{
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(6.f);
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Collision->SetNotifyRigidBodyCollision(true);
	Collision->CanCharacterStepUpOn = ECB_No;
	RootComponent = Collision;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));

	// Стрела смотрит по оси X: древко — цилиндр, повёрнутый набок, наконечник — конус.
	Shaft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shaft"));
	Shaft->SetupAttachment(Collision);
	Shaft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shaft->SetRelativeLocation(FVector(-30.f, 0.f, 0.f));
	Shaft->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	Shaft->SetRelativeScale3D(FVector(0.015f, 0.015f, 0.7f));
	if (CylinderMesh.Succeeded())
	{
		Shaft->SetStaticMesh(CylinderMesh.Object);
	}

	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(Collision);
	Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Head->SetRelativeLocation(FVector(6.f, 0.f, 0.f));
	Head->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	Head->SetRelativeScale3D(FVector(0.04f, 0.04f, 0.08f));
	if (ConeMesh.Succeeded())
	{
		Head->SetStaticMesh(ConeMesh.Object);
	}

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->InitialSpeed = 0.f;
	Movement->MaxSpeed = 5000.f;
	Movement->ProjectileGravityScale = 0.35f;
	Movement->bRotationFollowsVelocity = true;
	Movement->bShouldBounce = false;
	Movement->bAutoActivate = false;

	InitialLifeSpan = 5.f;
}

void AArleonArrow::Launch(AActor* Shooter, const FVector& Velocity, float InDamage)
{
	Damage = InDamage;
	SetOwner(Shooter);
	if (Shooter)
	{
		Collision->IgnoreActorWhenMoving(Shooter, true);
	}
	Collision->OnComponentHit.AddDynamic(this, &AArleonArrow::OnArrowHit);
	Movement->Velocity = Velocity;
	Movement->Activate(true);
	SetActorRotation(Velocity.Rotation());

	if (UMaterialInstanceDynamic* M = Shaft->CreateDynamicMaterialInstance(0))
	{
		M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.3f, 0.2f, 0.1f));
	}
	if (UMaterialInstanceDynamic* M = Head->CreateDynamicMaterialInstance(0))
	{
		M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.2f, 0.22f));
	}
}

void AArleonArrow::OnArrowHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (bSpent || !OtherActor || OtherActor == GetOwner())
	{
		return;
	}
	bSpent = true;

	// Лучники друг друга не ранят.
	const bool bFriendly = GetOwner() && OtherActor->GetClass() == GetOwner()->GetClass();
	if (!bFriendly)
	{
		if (ICombatDamageable* Damageable = Cast<ICombatDamageable>(OtherActor))
		{
			Damageable->ApplyDamage(Damage, GetOwner(), Hit.ImpactPoint, GetVelocity().GetSafeNormal() * 200.f);
		}
	}

	// Стрела застревает и исчезает через пару секунд.
	Movement->StopMovementImmediately();
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Hit.GetComponent())
	{
		AttachToComponent(Hit.GetComponent(), FAttachmentTransformRules::KeepWorldTransform);
	}
	SetLifeSpan(2.f);
}
