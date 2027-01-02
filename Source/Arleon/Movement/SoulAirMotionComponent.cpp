// Arleon — движение от заклинаний Воздуха.

#include "SoulAirMotionComponent.h"
#include "ArleonTraversalComponent.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

USoulAirMotionComponent::USoulAirMotionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	// После движения персонажа, чтобы наша позиция была последней в кадре.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

ACharacter* USoulAirMotionComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

bool USoulAirMotionComponent::IsTraversing() const
{
	const UArleonTraversalComponent* Traversal = GetOwner() ? GetOwner()->FindComponentByClass<UArleonTraversalComponent>() : nullptr;
	return Traversal && Traversal->IsTraversing();
}

void USoulAirMotionComponent::StartTravel(const FVector& Target, float Duration, const FVector& ExitVelocity)
{
	ACharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}
	bTravelling = true;
	PendingHover = 0.f; // Рывок отменяет зависание Вихря
	TravelStart = Character->GetActorLocation();
	TravelEnd = Target;
	TravelDuration = FMath::Max(0.05f, Duration);
	TravelElapsed = 0.f;
	TravelExitVelocity = ExitVelocity;

	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->SetMovementMode(MOVE_Flying);

	const FVector Flat(Target.X - TravelStart.X, Target.Y - TravelStart.Y, 0.f);
	if (!Flat.IsNearlyZero())
	{
		Character->SetActorRotation(Flat.Rotation());
	}
}

void USoulAirMotionComponent::HoverAtApex(float Duration)
{
	PendingHover = Duration;
	bHoverLeftGround = false;
}

void USoulAirMotionComponent::StartFlight(float Duration, float FlySpeed, float LiftSpeed)
{
	ACharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();

	PendingHover = 0.f;
	if (IsFlying())
	{
		FlightRemaining += Duration; // повторный каст продлевает полёт
		Move->MaxFlySpeed = FMath::Max(Move->MaxFlySpeed, FlySpeed);
		return;
	}

	SavedMaxFlySpeed = Move->MaxFlySpeed;
	SavedBrakingFlying = Move->BrakingDecelerationFlying;
	FlightRemaining = Duration;
	Move->MaxFlySpeed = FlySpeed;
	Move->BrakingDecelerationFlying = 1200.f;
	if (!bTravelling && !IsTraversing())
	{
		Move->SetMovementMode(MOVE_Flying);
		Move->Velocity.Z = LiftSpeed;
	}
}

void USoulAirMotionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ACharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();

	// Перенос по прямой.
	if (bTravelling)
	{
		TravelElapsed += DeltaTime;
		const float Alpha = FMath::Clamp(TravelElapsed / TravelDuration, 0.f, 1.f);
		const float Eased = 1.f - FMath::Square(1.f - Alpha); // быстрый старт, мягкая остановка
		FHitResult Hit;
		Character->SetActorLocation(FMath::Lerp(TravelStart, TravelEnd, Eased), true, &Hit);
		Move->Velocity = FVector::ZeroVector;
		if (Hit.bBlockingHit || Alpha >= 1.f)
		{
			FinishTravel(Hit.bBlockingHit);
		}
	}

	// Зависание Вихря в верхней точке.
	if (PendingHover > 0.f)
	{
		if (Move->IsFalling())
		{
			bHoverLeftGround = true;
			if (Move->Velocity.Z <= 0.f)
			{
				const float Duration = PendingHover;
				PendingHover = 0.f;
				StartFlight(Duration, 300.f, 0.f);
				Move->Velocity = FVector::ZeroVector;
			}
		}
		else if (bHoverLeftGround && Move->IsMovingOnGround())
		{
			PendingHover = 0.f; // приземлились раньше
		}
	}

	// Полёт.
	if (IsFlying())
	{
		FlightRemaining -= DeltaTime;
		if (FlightRemaining <= 0.f)
		{
			EndFlight();
		}
		else if (!bTravelling && !IsTraversing() && Move->MovementMode != MOVE_Flying)
		{
			// Паркур, Вихрь и другое могли сменить режим — полёт продолжается.
			Move->SetMovementMode(MOVE_Flying);
		}
	}
}

void USoulAirMotionComponent::FinishTravel(bool bBlocked)
{
	bTravelling = false;
	ACharacter* Character = GetCharacter();
	if (!Character || IsTraversing())
	{
		return;
	}
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	if (IsFlying())
	{
		// Рывок во время Полёта: летим дальше.
		Move->SetMovementMode(MOVE_Flying);
		Move->Velocity = bBlocked ? FVector::ZeroVector : TravelExitVelocity.GetClampedToMaxSize(Move->MaxFlySpeed);
		return;
	}
	Move->SetMovementMode(MOVE_Falling);
	Move->Velocity = bBlocked ? FVector(0.f, 0.f, FMath::Max(0.f, TravelExitVelocity.Z)) : TravelExitVelocity;
}

void USoulAirMotionComponent::EndFlight()
{
	FlightRemaining = 0.f;
	ACharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	Move->MaxFlySpeed = SavedMaxFlySpeed;
	Move->BrakingDecelerationFlying = SavedBrakingFlying;
	if (!bTravelling && !IsTraversing() && Move->MovementMode == MOVE_Flying)
	{
		Move->SetMovementMode(MOVE_Falling);
	}
}

void USoulAirMotionComponent::StopAll()
{
	bTravelling = false;
	if (IsFlying())
	{
		EndFlight();
	}
	else if (ACharacter* Character = GetCharacter())
	{
		UCharacterMovementComponent* Move = Character->GetCharacterMovement();
		if (Move->MovementMode == MOVE_Flying && !IsTraversing())
		{
			Move->SetMovementMode(MOVE_Falling);
		}
	}
}
