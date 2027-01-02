// Arleon — оружие врагов.

#include "ArleonEnemyWeaponComponent.h"
#include "ArleonArrow.h"
#include "ArleonGrip.h"
#include "CombatCameraComponent.h"
#include "Arleon.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "CombatDamageable.h"
#include "Components/StateTreeAIComponent.h"
#include "NavigationSystem.h"
#include "Misc/PackageName.h"

UArleonEnemyWeaponComponent::UArleonEnemyWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	for (const TCHAR* Name : { TEXT("A_Axe_Attack_01"), TEXT("A_Axe_Attack_02"), TEXT("A_Axe_Attack_03") })
	{
		SwordAnimations.Add(TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(FString::Printf(TEXT("/Game/Animations/Arleon/%s.%s"), Name, Name))));
	}
}

AAIController* UArleonEnemyWeaponComponent::GetAI() const
{
	const ACharacter* Character = GetCharacter();
	return Character ? Cast<AAIController>(Character->GetController()) : nullptr;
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
	case EArleonEnemyWeapon::Bow: BuildBow(); break;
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
	if (bDead || ResolvedWeapon == EArleonEnemyWeapon::None)
	{
		return;
	}
	if (bUseArleonAI)
	{
		UpdateAI(DeltaTime);
	}
	else if (ResolvedWeapon == EArleonEnemyWeapon::Bow)
	{
		UpdateBow(DeltaTime);
	}
}

// ---------------------------------------------------------------------------
// Поведение

void UArleonEnemyWeaponComponent::StopTemplateAI()
{
	AAIController* AI = GetAI();
	if (!AI)
	{
		return;
	}
	// StateTree шаблона стартует при захвате пешки — останавливаем, как только он запустился.
	if (UStateTreeAIComponent* StateTree = AI->FindComponentByClass<UStateTreeAIComponent>())
	{
		if (StateTree->GetStateTreeRunStatus() == EStateTreeRunStatus::Running)
		{
			StateTree->StopLogic(TEXT("Arleon enemy AI"));
			AI->StopMovement();
			bTemplateAIStopped = true;
		}
	}
	else
	{
		bTemplateAIStopped = true;
	}
}

void UArleonEnemyWeaponComponent::FaceTarget(const APawn* Target, float DeltaTime, float Speed)
{
	ACharacter* Character = GetCharacter();
	const FVector To = Target->GetActorLocation() - Character->GetActorLocation();
	const FRotator Want(0.f, To.Rotation().Yaw, 0.f);
	Character->SetActorRotation(FMath::RInterpTo(Character->GetActorRotation(), Want, DeltaTime, Speed));
}

void UArleonEnemyWeaponComponent::UpdateAI(float DeltaTime)
{
	ACharacter* Character = GetCharacter();
	APawn* Target = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Character || Character->GetMesh()->IsSimulatingPhysics())
	{
		return;
	}
	if (!bTemplateAIStopped)
	{
		StopTemplateAI();
	}
	AAIController* AI = GetAI();
	if (!Target || !AI)
	{
		return;
	}

	if (StunRemaining > 0.f)
	{
		StunRemaining -= DeltaTime;
		return;
	}

	const float Dist = FVector::Dist(Character->GetActorLocation(), Target->GetActorLocation());
	if (Dist > SightRange && AttackElapsed < 0.f && AimRemaining <= 0.f)
	{
		return; // героя не видно — стоим
	}

	// Пока враг видит героя, идёт бой: камера героя отъезжает. Через стены не считается.
	CombatNotifyCooldown -= DeltaTime;
	if (CombatNotifyCooldown <= 0.f)
	{
		CombatNotifyCooldown = 0.25f;
		if (AI->LineOfSightTo(Target))
		{
			UCombatCameraComponent::NotifyCombatFor(Target);
		}
	}

	if (ResolvedWeapon == EArleonEnemyWeapon::Sword || Dist <= SwordReach)
	{
		// Лучник вплотную тоже бьёт (луком, слабее), а чуть дальше — отходит и стреляет.
		UpdateSword(DeltaTime, Target, Dist);
	}
	else
	{
		UpdateArcherMovement(DeltaTime, Target, Dist);
		UpdateBow(DeltaTime);
	}
}

void UArleonEnemyWeaponComponent::UpdateSword(float DeltaTime, APawn* Target, float Dist)
{
	ACharacter* Character = GetCharacter();
	AAIController* AI = GetAI();
	UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance();

	// Идёт удар.
	if (AttackElapsed >= 0.f)
	{
		// Удар сбили (парирование, попадание) — монтаж остановлен.
		UAnimMontage* Montage = AttackMontage.Get();
		if (Montage && AnimInstance && !AnimInstance->Montage_IsPlaying(Montage) && !bSwordHitDone)
		{
			AttackElapsed = -1.f;
			AttackPause = FMath::FRandRange(AttackPauseMin, AttackPauseMax);
			return;
		}

		AttackElapsed += DeltaTime;
		if (!bSwordHitDone)
		{
			FaceTarget(Target, DeltaTime, 8.f);
		}
		if (!bSwordHitDone && AttackElapsed >= SwordAttackTime * SwordHitMoment)
		{
			bSwordHitDone = true;
			SwordHit(Target);
		}
		if (AttackElapsed >= SwordAttackTime)
		{
			AttackElapsed = -1.f;
			AttackPause = FMath::FRandRange(AttackPauseMin, AttackPauseMax);
		}
		return;
	}

	AttackPause -= DeltaTime;

	if (Dist <= SwordReach)
	{
		// Рядом: стоим лицом к герою и бьём, как только прошла пауза.
		AI->StopMovement();
		FaceTarget(Target, DeltaTime, 10.f);
		if (AttackPause <= 0.f)
		{
			AttackElapsed = 0.f;
			bSwordHitDone = false;
			AttackMontage.Reset();
			if (AnimInstance && SwordAnimations.Num() > 0)
			{
				const TSoftObjectPtr<UAnimSequenceBase>& Soft = SwordAnimations[SwordComboIndex % SwordAnimations.Num()];
				if (!Soft.IsNull() && FPackageName::DoesPackageExist(Soft.ToSoftObjectPath().GetLongPackageName()))
				{
					if (UAnimSequenceBase* Anim = Soft.LoadSynchronous())
					{
						const float Rate = FMath::Clamp(Anim->GetPlayLength() / SwordAttackTime, 0.5f, 3.f);
						AttackMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, AttackSlot, 0.1f, 0.2f, Rate);
					}
				}
			}
			++SwordComboIndex;
		}
		return;
	}

	// Далеко: идём прямо к герою, без кружения.
	Character->GetCharacterMovement()->MaxWalkSpeed = SwordChaseSpeed;
	RepathTimer -= DeltaTime;
	if (RepathTimer <= 0.f)
	{
		RepathTimer = 0.4f;
		AI->MoveToActor(Target, SwordReach * 0.6f, true, true, false);
	}
}

void UArleonEnemyWeaponComponent::SwordHit(APawn* Target)
{
	ACharacter* Character = GetCharacter();
	const FVector To = Target->GetActorLocation() - Character->GetActorLocation();
	// Попадает, если герой всё ещё рядом и перед врагом.
	if (To.Size() > SwordReach + 40.f || FVector::DotProduct(Character->GetActorForwardVector(), To.GetSafeNormal2D()) < 0.4f)
	{
		return;
	}
	if (ICombatDamageable* Damageable = Cast<ICombatDamageable>(Target))
	{
		const FVector Impulse = To.GetSafeNormal2D() * 250.f + FVector(0.f, 0.f, 150.f);
		Damageable->ApplyDamage(GetMeleeDamage(), Character, Target->GetActorLocation(), Impulse);
	}
}

void UArleonEnemyWeaponComponent::UpdateArcherMovement(float DeltaTime, APawn* Target, float Dist)
{
	ACharacter* Character = GetCharacter();
	AAIController* AI = GetAI();
	Character->GetCharacterMovement()->MaxWalkSpeed = ArcherMoveSpeed;

	// Пока целится — стоит.
	if (AimRemaining > 0.f)
	{
		AI->StopMovement();
		return;
	}

	RepathTimer -= DeltaTime;
	if (RepathTimer > 0.f)
	{
		return;
	}
	RepathTimer = 0.6f;

	const FVector Loc = Character->GetActorLocation();
	const FVector Away = (Loc - Target->GetActorLocation()).GetSafeNormal2D();
	if (Dist < ArcherMinDistance)
	{
		// Отступаем от героя, немного в сторону, чтобы не упираться в стену.
		const float Side = (GetTypeHash(GetOwner()->GetName()) % 2) ? 1.f : -1.f;
		const FVector Dir = (Away + FVector::CrossProduct(FVector::UpVector, Away) * 0.5f * Side).GetSafeNormal();
		FVector Goal = Loc + Dir * 600.f;
		if (const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
		{
			FNavLocation Projected;
			if (Nav->ProjectPointToNavigation(Goal, Projected, FVector(300.f, 300.f, 300.f)))
			{
				Goal = Projected.Location;
			}
		}
		AI->MoveToLocation(Goal, 50.f, true, true, false, false);
	}
	else if (Dist > ArcherMaxDistance || !HasLineOfSight(Target, Loc + FVector(0.f, 0.f, 60.f)))
	{
		// Далеко или не видно — подходим, пока не окажемся на нужной дистанции.
		AI->MoveToActor(Target, (ArcherMinDistance + ArcherMaxDistance) * 0.5f, true, true, false);
	}
	else
	{
		AI->StopMovement();
	}
}

void UArleonEnemyWeaponComponent::NotifyOwnerHit()
{
	StunRemaining = HitStunTime;
	AttackElapsed = -1.f;
	AimRemaining = -1.f;
	ShotCooldown = FMath::Max(ShotCooldown, 0.8f);
	AttackPause = FMath::Max(AttackPause, 0.4f);
	if (AAIController* AI = GetAI())
	{
		AI->StopMovement();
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

	// Поворачиваемся к герою, когда он в зоне выстрела и лучник не бежит.
	if (bInRange && (AimRemaining > 0.f || Character->GetVelocity().Size2D() < 50.f))
	{
		FaceTarget(Target, DeltaTime, 6.f);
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
	// Оружие остаётся в руке у тела, враг просто перестаёт действовать.
	bDead = true;
	AimRemaining = -1.f;
	AttackElapsed = -1.f;
}
