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
