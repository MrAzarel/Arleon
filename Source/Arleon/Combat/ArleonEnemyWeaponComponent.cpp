// Arleon — оружие врагов.

#include "ArleonEnemyWeaponComponent.h"
#include "ArleonArrow.h"
#include "ArleonGrip.h"
#include "Arleon.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

UArleonEnemyWeaponComponent::UArleonEnemyWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

ACharacter* UArleonEnemyWeaponComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

float UArleonEnemyWeaponComponent::GetMeleeDamage() const
{
	switch (ResolvedWeapon)
	{
	case EArleonEnemyWeapon::Sword: return SwordDamage;
	case EArleonEnemyWeapon::Bow:   return BowMeleeDamage;
	default:                        return BowMeleeDamage;
	}
}

void UArleonEnemyWeaponComponent::BeginPlay()
{
	Super::BeginPlay();

	ResolvedWeapon = Weapon;
	if (ResolvedWeapon == EArleonEnemyWeapon::Random)
	{
		// Зависит от имени актёра: одни и те же враги с одним и тем же оружием.
		const uint32 Hash = GetTypeHash(GetOwner()->GetName());
		ResolvedWeapon = (Hash % 3 == 0) ? EArleonEnemyWeapon::Bow : EArleonEnemyWeapon::Sword;
	}

	switch (ResolvedWeapon)
	{
	case EArleonEnemyWeapon::Sword: BuildSword(); break;
	case EArleonEnemyWeapon::Bow:
		BuildBow();
		if (bArcherHoldsPosition)
		{
			if (ACharacter* Character = GetCharacter())
			{
				Character->GetCharacterMovement()->MaxWalkSpeed = 0.f;
			}
		}
		break;
	default: break;
	}
	ShotCooldown = FMath::FRandRange(0.8f, ShotInterval);
}

// ---------------------------------------------------------------------------
// Модели

USceneComponent* UArleonEnemyWeaponComponent::MakeRoot(FName Socket, const FTransform& Offset)
{
	ACharacter* Character = GetCharacter();
	USceneComponent* Root = NewObject<USceneComponent>(Character, TEXT("EnemyWeaponRoot"));
	Root->SetupAttachment(Character->GetMesh(), Socket);
	Root->RegisterComponent();
	Root->SetRelativeTransform(Offset);
	return Root;
}

UStaticMeshComponent* UArleonEnemyWeaponComponent::AddPart(USceneComponent* Root, const TCHAR* Name, UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation, const FVector& Scale, const FLinearColor& Color)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner(), Name);
	Part->SetStaticMesh(Mesh);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetupAttachment(Root);
	Part->RegisterComponent();
	Part->SetRelativeLocationAndRotation(Location, Rotation);
	Part->SetRelativeScale3D(Scale);
	if (UMaterialInstanceDynamic* M = Part->CreateDynamicMaterialInstance(0))
	{
		M->SetVectorParameterValue(TEXT("Color"), Color);
	}
	return Part;
}

void UArleonEnemyWeaponComponent::BuildSword()
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!Cube || !Cylinder || !Sphere)
	{
		return;
	}
	// Хват по костям пальцев: Z — вдоль рукояти вверх, X — куда смотрит лезвие.
	FTransform Grip = FTransform::Identity;
	ArleonGrip::ComputeHandGrip(GetCharacter()->GetMesh(), TEXT("hand_r"), TEXT("_r"), Grip);
	WeaponRoot = MakeRoot(TEXT("hand_r"), Grip);
	const FLinearColor Steel(0.6f, 0.62f, 0.65f), Iron(0.2f, 0.2f, 0.22f), Leather(0.15f, 0.08f, 0.04f);
	AddPart(WeaponRoot, TEXT("SwordGrip"), Cylinder, FVector(0.f, 0.f, 2.f), FRotator::ZeroRotator, FVector(0.035f, 0.035f, 0.16f), Leather);
	AddPart(WeaponRoot, TEXT("SwordPommel"), Sphere, FVector(0.f, 0.f, -7.f), FRotator::ZeroRotator, FVector(0.05f), Iron);
	AddPart(WeaponRoot, TEXT("SwordGuard"), Cube, FVector(0.f, 0.f, 10.5f), FRotator::ZeroRotator, FVector(0.2f, 0.04f, 0.025f), Iron);
	AddPart(WeaponRoot, TEXT("SwordBlade"), Cube, FVector(0.f, 0.f, 48.f), FRotator::ZeroRotator, FVector(0.055f, 0.012f, 0.72f), Steel);
	AddPart(WeaponRoot, TEXT("SwordTip"), Cube, FVector(0.f, 0.f, 84.f), FRotator(45.f, 0.f, 0.f), FVector(0.039f, 0.012f, 0.039f), Steel);
}

void UArleonEnemyWeaponComponent::BuildBow()
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (!Cube || !Cylinder)
	{
		return;
	}
	// Лук в левой руке: Z — вдоль рукояти (плечи лука вверх и вниз), X — куда летит стрела.
	// Плечи отогнуты назад к лучнику, тетива позади рукояти.
	FTransform Grip = FTransform::Identity;
	ArleonGrip::ComputeHandGrip(GetCharacter()->GetMesh(), TEXT("hand_l"), TEXT("_l"), Grip);
	WeaponRoot = MakeRoot(TEXT("hand_l"), Grip);
	const FLinearColor Wood(0.35f, 0.2f, 0.08f), Leather(0.12f, 0.07f, 0.03f), Cord(0.85f, 0.82f, 0.7f);
	AddPart(WeaponRoot, TEXT("BowGrip"), Cylinder, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.04f, 0.04f, 0.14f), Leather);
	AddPart(WeaponRoot, TEXT("BowLimbUp"), Cube, FVector(-4.f, 0.f, 30.f), FRotator(15.f, 0.f, 0.f), FVector(0.025f, 0.03f, 0.5f), Wood);
	AddPart(WeaponRoot, TEXT("BowLimbDown"), Cube, FVector(-4.f, 0.f, -30.f), FRotator(-15.f, 0.f, 0.f), FVector(0.025f, 0.03f, 0.5f), Wood);
	String = AddPart(WeaponRoot, TEXT("BowString"), Cylinder, FVector(-11.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(0.004f, 0.004f, 1.08f), Cord);
}

// ---------------------------------------------------------------------------
// Лук

void UArleonEnemyWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bDead && ResolvedWeapon == EArleonEnemyWeapon::Bow)
	{
		UpdateBow(DeltaTime);
	}
}

bool UArleonEnemyWeaponComponent::HasLineOfSight(const APawn* Target, const FVector& From) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ArleonBowSight), false, GetOwner());
	Params.AddIgnoredActor(Target);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, From, Target->GetActorLocation() + FVector(0.f, 0.f, 40.f), ECC_Visibility, Params);
}

void UArleonEnemyWeaponComponent::UpdateBow(float DeltaTime)
{
	ACharacter* Character = GetCharacter();
	const APawn* Target = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Character || !Target || Character->GetMesh()->IsSimulatingPhysics())
	{
		return;
	}

	const FVector ToTarget = Target->GetActorLocation() - Character->GetActorLocation();
	const float Dist = ToTarget.Size();
	const bool bInRange = Dist <= BowRange && Dist >= BowMinRange;

	// Поворачиваемся к герою, когда он в зоне выстрела.
	if (bInRange)
	{
		const FRotator Want(0.f, ToTarget.Rotation().Yaw, 0.f);
		Character->SetActorRotation(FMath::RInterpTo(Character->GetActorRotation(), Want, DeltaTime, 6.f));
	}

	// Тетива натягивается, пока лучник целится.
	if (String)
	{
		const float Pull = AimRemaining > 0.f ? 1.f - AimRemaining / FMath::Max(AimTime, 0.01f) : 0.f;
		String->SetRelativeLocation(FVector(-11.f - 14.f * Pull, 0.f, 0.f));
	}

	if (AimRemaining > 0.f)
	{
		AimRemaining -= DeltaTime;
		if (AimRemaining <= 0.f)
		{
			AimRemaining = -1.f;
			if (bInRange)
			{
				Shoot(Target);
			}
			ShotCooldown = ShotInterval;
		}
		return;
	}

	ShotCooldown -= DeltaTime;
	if (ShotCooldown <= 0.f && bInRange && HasLineOfSight(Target, Character->GetActorLocation() + FVector(0.f, 0.f, 60.f)))
	{
		AimRemaining = AimTime;
	}
}

void UArleonEnemyWeaponComponent::Shoot(const APawn* Target)
{
	ACharacter* Character = GetCharacter();
	const FVector Start = Character->GetActorLocation() + Character->GetActorForwardVector() * 60.f + FVector(0.f, 0.f, 55.f);
	if (!HasLineOfSight(Target, Start))
	{
		return;
	}

	// Цель — грудь героя с небольшим упреждением, плюс поправка на падение стрелы.
	FVector Aim = Target->GetActorLocation() + FVector(0.f, 0.f, 30.f);
	const float Flight = FVector::Dist(Start, Aim) / ArrowSpeed;
	Aim += Target->GetVelocity() * Flight * 0.6f;
	const float Gravity = FMath::Abs(GetWorld()->GetGravityZ()) * 0.35f;
	Aim.Z += 0.5f * Gravity * Flight * Flight;

	FActorSpawnParameters Params;
	Params.Owner = Character;
	Params.Instigator = Character;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Dir = (Aim - Start).GetSafeNormal();
	if (AArleonArrow* Arrow = GetWorld()->SpawnActor<AArleonArrow>(AArleonArrow::StaticClass(), Start, Dir.Rotation(), Params))
	{
		Arrow->Launch(Character, Dir * ArrowSpeed, ArrowDamage);
	}
}

void UArleonEnemyWeaponComponent::NotifyOwnerDied()
{
	// Оружие остаётся в руке у тела, лучник просто перестаёт стрелять.
	bDead = true;
	AimRemaining = -1.f;
}
