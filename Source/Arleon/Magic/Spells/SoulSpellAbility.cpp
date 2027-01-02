// Arleon — базовые способности-заклинания магии душ.

#include "SoulSpellAbility.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "CombatDamageable.h"
#include "Movement/ArleonTraversalComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"

USoulSpellAbility::USoulSpellAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
}

void USoulSpellAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacter* Caster = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!Caster)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ExecuteSpell(Caster);
	OnSpellExecuted(Caster);

	// Все стартовые заклинания мгновенные: сразу завершаем способность.
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

bool USoulSpellAbility::GetAim(const ACharacter* Caster, float Range, FVector& OutStart, FVector& OutEnd) const
{
	const AController* Controller = Caster->GetController();
	if (!Controller)
	{
		return false;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);

	// 1. Луч из камеры: куда смотрит игрок.
	const FVector ViewEnd = ViewLocation + ViewRotation.Vector() * (Range + 500.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SoulAim), false, Caster);
	FHitResult ViewHit;
	const FVector AimPoint = Caster->GetWorld()->LineTraceSingleByChannel(ViewHit, ViewLocation, ViewEnd, ECC_Visibility, Params)
		? ViewHit.ImpactPoint
		: ViewEnd;

	// 2. Снаряд летит из груди героя в эту точку.
	OutStart = Caster->GetActorLocation() + FVector(0.f, 0.f, 50.f);
	OutEnd = OutStart + (AimPoint - OutStart).GetSafeNormal() * Range;
	return true;
}

void USoulSpellAbility::DealDamage(ACharacter* Caster, AActor* Target, float Damage, const FVector& HitLocation, const FVector& Impulse) const
{
	if (!Target || Target == Caster)
	{
		return;
	}

	if (ICombatDamageable* Damageable = Cast<ICombatDamageable>(Target))
	{
		Damageable->ApplyDamage(Damage, Caster, HitLocation, Impulse);
		return;
	}

	if (Damage > 0.f)
	{
		UGameplayStatics::ApplyDamage(Target, Damage, Caster->GetController(), Caster, nullptr);
	}

	// Физические предметы просто толкаем.
	if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Target->GetRootComponent()))
	{
		if (Root->IsSimulatingPhysics())
		{
			Root->AddImpulseAtLocation(Impulse * Root->GetMass(), HitLocation);
		}
	}
}

// ---------------------------------------------------------------------------

void USoulBoltSpell::ExecuteSpell(ACharacter* Caster)
{
	FVector Start, End;
	if (!GetAim(Caster, Range, Start, End))
	{
		return;
	}

	UWorld* World = Caster->GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SoulBolt), false, Caster);
	const FVector Direction = (End - Start).GetSafeNormal();

	// Стена останавливает любой снаряд.
	FHitResult WallHit;
	if (World->LineTraceSingleByObjectType(WallHit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		End = WallHit.ImpactPoint;
	}

	FCollisionObjectQueryParams TargetTypes;
	TargetTypes.AddObjectTypesToQuery(ECC_Pawn);
	TargetTypes.AddObjectTypesToQuery(ECC_PhysicsBody);
	TargetTypes.AddObjectTypesToQuery(ECC_WorldDynamic);

	TArray<FHitResult> Hits;
	World->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, TargetTypes, FCollisionShape::MakeSphere(20.f), Params);

	TSet<AActor*> Damaged;
	for (const FHitResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (!Target || Damaged.Contains(Target))
		{
			continue;
		}
		Damaged.Add(Target);
		DealDamage(Caster, Target, Damage, Hit.ImpactPoint, Direction * KnockbackImpulse);

		if (!bPiercing)
		{
			End = Hit.ImpactPoint;
			break;
		}
	}

	if (bDrawDebug)
	{
		DrawDebugLine(World, Start, End, bPiercing ? FColor::Cyan : FColor(180, 220, 255), false, 0.6f, 0, bPiercing ? 4.f : 2.f);
		DrawDebugSphere(World, End, 20.f, 8, FColor::White, false, 0.6f);
	}
}

void USoulBlastSpell::ExecuteSpell(ACharacter* Caster)
{
	UWorld* World = Caster->GetWorld();
	const FVector Center = Caster->GetActorLocation();

	FVector Forward = Caster->GetActorForwardVector();
	if (const AController* Controller = Caster->GetController())
	{
		Forward = FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f).Vector();
	}
	const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(ConeHalfAngle));

	FCollisionObjectQueryParams TargetTypes;
	TargetTypes.AddObjectTypesToQuery(ECC_Pawn);
	TargetTypes.AddObjectTypesToQuery(ECC_PhysicsBody);
	TargetTypes.AddObjectTypesToQuery(ECC_WorldDynamic);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(SoulBlast), false, Caster);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, TargetTypes, FCollisionShape::MakeSphere(Radius), Params);

	TSet<AActor*> Damaged;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!Target || Damaged.Contains(Target))
		{
			continue;
		}

		const FVector ToTarget = Target->GetActorLocation() - Center;
		const FVector FlatDir = FVector(ToTarget.X, ToTarget.Y, 0.f).GetSafeNormal();
		if (ConeHalfAngle < 180.f && FVector::DotProduct(FlatDir, Forward) < CosHalfAngle)
		{
			continue;
		}

		Damaged.Add(Target);
		const FVector Impulse = FlatDir * KnockbackImpulse + FVector::UpVector * LiftImpulse;
		DealDamage(Caster, Target, Damage, Target->GetActorLocation(), Impulse);
	}

	if (bDrawDebug)
	{
		if (ConeHalfAngle >= 180.f)
		{
			DrawDebugCircle(World, Center, Radius, 48, FColor::Purple, false, 0.6f, 0, 4.f, FVector::ForwardVector, FVector::RightVector, false);
		}
		else
		{
			const float HalfRad = FMath::DegreesToRadians(ConeHalfAngle);
			DrawDebugCone(World, Center, Forward, Radius, HalfRad, HalfRad, 16, FColor::Purple, false, 0.6f, 0, 2.f);
		}
	}
}

// ---------------------------------------------------------------------------

USpell_SoulSpark::USpell_SoulSpark()
{
	Damage = 20.f;
	bPiercing = false;
}

USpell_SoulSpear::USpell_SoulSpear()
{
	Damage = 45.f;
	bPiercing = true;
	KnockbackImpulse = 250.f;
}

USpell_Push::USpell_Push()
{
	// Урон символический: шаблонные враги отбрасываются только при ненулевом уроне.
	Damage = 5.f;
	Radius = 400.f;
	ConeHalfAngle = 40.f;
	KnockbackImpulse = 1200.f;
	LiftImpulse = 350.f;
}

USpell_ShockWave::USpell_ShockWave()
{
	Damage = 25.f;
	Radius = 500.f;
	ConeHalfAngle = 180.f;
	KnockbackImpulse = 800.f;
	LiftImpulse = 250.f;
}

// ---------------------------------------------------------------------------
// Руна воздуха

namespace
{
	FVector CameraFlatForward(const ACharacter* Caster)
	{
		if (const AController* Controller = Caster->GetController())
		{
			return FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f).Vector();
		}
		return Caster->GetActorForwardVector();
	}

	/** Полёт и перенос героя не должны сбивать паркур, который тоже держит режим Flying. */
	bool IsCasterTraversing(const ACharacter* Character)
	{
		const UArleonTraversalComponent* Traversal = Character ? Character->FindComponentByClass<UArleonTraversalComponent>() : nullptr;
		return Traversal && Traversal->IsTraversing();
	}
}

USpell_Whirlwind::USpell_Whirlwind()
{
	// Врагов рядом только отталкивает: 1 урона нужен, чтобы шаблонные враги приняли толчок.
	Damage = 1.f;
	Radius = 300.f;
	ConeHalfAngle = 180.f;
	KnockbackImpulse = 700.f;
	LiftImpulse = 450.f;
}

void USpell_Whirlwind::ExecuteSpell(ACharacter* Caster)
{
	Super::ExecuteSpell(Caster);

	const UCharacterMovementComponent* Move = Caster->GetCharacterMovement();
	const float Gravity = Move ? FMath::Abs(Move->GetGravityZ()) : 980.f;
	const float LaunchSpeed = FMath::Sqrt(2.f * Gravity * LaunchHeight);
	Caster->LaunchCharacter(FVector(0.f, 0.f, LaunchSpeed), false, true);

	if (bDrawDebug)
	{
		const FVector Base = Caster->GetActorLocation() - FVector(0.f, 0.f, 90.f);
		for (int32 i = 0; i < 4; ++i)
		{
			DrawDebugCircle(Caster->GetWorld(), Base + FVector(0.f, 0.f, i * 60.f), 60.f + i * 25.f, 24, FColor(200, 240, 255), false, 0.8f, 0, 2.f,
				FVector::ForwardVector, FVector::RightVector, false);
		}
	}
}

void USoulTravelSpell::StartTravel(ACharacter* Caster, const FVector& Target, float Duration, const FVector& ExitVelocity)
{
	UWorld* World = Caster->GetWorld();
	World->GetTimerManager().ClearTimer(TravelTimer);

	Traveller = Caster;
	TravelStart = Caster->GetActorLocation();
	TravelEnd = Target;
	TravelDuration = FMath::Max(0.05f, Duration);
	TravelExitVelocity = ExitVelocity;
	TravelStartTime = World->GetTimeSeconds();
	TravelHit.Reset();

	UCharacterMovementComponent* Move = Caster->GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->SetMovementMode(MOVE_Flying);

	const FVector Flat = FVector(Target.X - TravelStart.X, Target.Y - TravelStart.Y, 0.f);
	if (!Flat.IsNearlyZero())
	{
		Caster->SetActorRotation(Flat.Rotation());
	}

	World->GetTimerManager().SetTimer(TravelTimer, FTimerDelegate::CreateUObject(this, &USoulTravelSpell::StepTravel), 1.f / 90.f, true);

	if (bDrawDebug)
	{
		DrawDebugLine(World, TravelStart, Target, FColor(200, 240, 255), false, 0.5f, 0, 3.f);
	}
}

void USoulTravelSpell::StepTravel()
{
	ACharacter* Caster = Traveller.Get();
	if (!Caster)
	{
		GetWorld()->GetTimerManager().ClearTimer(TravelTimer);
		return;
	}

	const float Alpha = FMath::Clamp(static_cast<float>((Caster->GetWorld()->GetTimeSeconds() - TravelStartTime) / TravelDuration), 0.f, 1.f);
	// Быстрый старт и мягкая остановка.
	const float Eased = 1.f - FMath::Square(1.f - Alpha);
	const FVector Desired = FMath::Lerp(TravelStart, TravelEnd, Eased);

	FHitResult Hit;
	Caster->SetActorLocation(Desired, true, &Hit);
	Caster->GetCharacterMovement()->Velocity = FVector::ZeroVector;

	if (PassDamage > 0.f)
	{
		FCollisionObjectQueryParams Types(ECC_Pawn);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(SoulTravel), false, Caster);
		TArray<FOverlapResult> Overlaps;
		Caster->GetWorld()->OverlapMultiByObjectType(Overlaps, Caster->GetActorLocation(), FQuat::Identity, Types, FCollisionShape::MakeSphere(120.f), Params);
		const FVector Dir = (TravelEnd - TravelStart).GetSafeNormal2D();
		for (const FOverlapResult& Overlap : Overlaps)
		{
			AActor* Target = Overlap.GetActor();
			if (Target && !TravelHit.Contains(Target))
			{
				TravelHit.Add(Target);
				DealDamage(Caster, Target, PassDamage, Target->GetActorLocation(), Dir * 600.f + FVector(0.f, 0.f, 250.f));
			}
		}
	}

	if (Hit.bBlockingHit || Alpha >= 1.f)
	{
		FinishTravel(Hit.bBlockingHit);
	}
}

void USoulTravelSpell::FinishTravel(bool bBlocked)
{
	GetWorld()->GetTimerManager().ClearTimer(TravelTimer);
	ACharacter* Caster = Traveller.Get();
	if (!Caster || IsCasterTraversing(Caster))
	{
		return;
	}
	UCharacterMovementComponent* Move = Caster->GetCharacterMovement();
	if (Move->MovementMode == MOVE_Flying)
	{
		Move->SetMovementMode(MOVE_Falling);
	}
	Move->Velocity = bBlocked ? FVector(0.f, 0.f, FMath::Max(0.f, TravelExitVelocity.Z)) : TravelExitVelocity;
}

USpell_AirDash::USpell_AirDash()
{
}

void USpell_AirDash::ExecuteSpell(ACharacter* Caster)
{
	// По направлению движения, если игрок его держит, иначе — куда смотрит камера.
	FVector Dir = Caster->GetLastMovementInputVector().GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = CameraFlatForward(Caster);
	}
	const FVector Target = Caster->GetActorLocation() + Dir * Distance + FVector(0.f, 0.f, 20.f);
	StartTravel(Caster, Target, Duration, Dir * 500.f);
}

USpell_Pull::USpell_Pull()
{
}

void USpell_Pull::ExecuteSpell(ACharacter* Caster)
{
	FVector Start, End;
	if (!GetAim(Caster, Range, Start, End))
	{
		return;
	}
	UWorld* World = Caster->GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SoulPull), false, Caster);

	// Сначала ищем врага по линии прицела (широкий луч, чтобы легче попасть).
	FHitResult PawnHit;
	if (World->SweepSingleByObjectType(PawnHit, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(45.f), Params))
	{
		if (ACharacter* Target = Cast<ACharacter>(PawnHit.GetActor()))
		{
			// Стена ближе врага закрывает его.
			FHitResult Block;
			const bool bBlocked = World->LineTraceSingleByObjectType(Block, Start, PawnHit.ImpactPoint, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
			if (!bBlocked)
			{
				const FVector ToCaster = Caster->GetActorLocation() - Target->GetActorLocation();
				const float Dist = ToCaster.Size2D();
				// Врага подтягивает на расстояние удара.
				const float Speed = FMath::Min(PullSpeed, Dist * 2.2f);
				Target->LaunchCharacter(ToCaster.GetSafeNormal2D() * Speed + FVector(0.f, 0.f, 350.f), true, true);
				if (bDrawDebug)
				{
					DrawDebugLine(World, Start, Target->GetActorLocation(), FColor(200, 240, 255), false, 0.5f, 0, 3.f);
				}
				return;
			}
		}
	}

	// Иначе — героя к стене или уступу.
	FHitResult WorldHit;
	if (World->LineTraceSingleByChannel(WorldHit, Start, End, ECC_Visibility, Params) && WorldHit.Distance > 200.f)
	{
		const float Radius = 60.f;
		FVector Target = WorldHit.ImpactPoint + WorldHit.ImpactNormal * Radius;
		if (WorldHit.ImpactNormal.Z > 0.7f)
		{
			Target.Z += 100.f; // попали в пол или крышу уступа — приземлиться на неё
		}
		const float Duration = FVector::Distance(Caster->GetActorLocation(), Target) / TravelSpeed;
		// В конце небольшой подлёт вверх, чтобы успеть зацепиться за уступ (пробел).
		StartTravel(Caster, Target, Duration, FVector(0.f, 0.f, 250.f));
	}
}

USpell_Flight::USpell_Flight()
{
}

void USpell_Flight::ExecuteSpell(ACharacter* Caster)
{
	UWorld* World = Caster->GetWorld();
	UCharacterMovementComponent* Move = Caster->GetCharacterMovement();

	if (!Flyer.IsValid())
	{
		SavedMaxFlySpeed = Move->MaxFlySpeed;
		SavedBrakingFlying = Move->BrakingDecelerationFlying;
	}
	Flyer = Caster;

	Move->MaxFlySpeed = FlySpeed;
	Move->BrakingDecelerationFlying = 1200.f;
	Move->SetMovementMode(MOVE_Flying);
	Move->Velocity.Z = LiftSpeed;

	World->GetTimerManager().SetTimer(FlightTimer, FTimerDelegate::CreateUObject(this, &USpell_Flight::EndFlight), FlightTime, false);
}

void USpell_Flight::EndFlight()
{
	ACharacter* Caster = Flyer.Get();
	Flyer.Reset();
	if (!Caster)
	{
		return;
	}
	UCharacterMovementComponent* Move = Caster->GetCharacterMovement();
	Move->MaxFlySpeed = SavedMaxFlySpeed;
	Move->BrakingDecelerationFlying = SavedBrakingFlying;
	if (Move->MovementMode == MOVE_Flying && !IsCasterTraversing(Caster))
	{
		Move->SetMovementMode(MOVE_Falling);
	}
}
