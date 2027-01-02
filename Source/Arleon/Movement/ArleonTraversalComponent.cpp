// Arleon — спринт и паркур.

#include "ArleonTraversalComponent.h"
#include "Combat/ArleonMeleeComponent.h"
#include "Magic/GlyphCastComponent.h"
#include "Arleon.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/PackageName.h"

namespace
{
	TSoftObjectPtr<UAnimSequenceBase> TraversalAnim(const TCHAR* Name)
	{
		return TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(FString::Printf(TEXT("/Game/Animations/Arleon/%s.%s"), Name, Name)));
	}
}

UArleonTraversalComponent::UArleonTraversalComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	// Если этих анимаций нет в проекте, движение работает без них.
	VaultAnimation = TraversalAnim(TEXT("A_Vault"));
	MantleAnimation = TraversalAnim(TEXT("A_Mantle"));
	// Своих анимаций перелезания и подъёма на высокий уступ в наборе нет: пока везде подъём на 1 м.
	ClimbOverAnimation = TraversalAnim(TEXT("A_Mantle"));
	LedgeClimbAnimation = TraversalAnim(TEXT("A_Mantle"));
	SprintAnimation = TraversalAnim(TEXT("A_Sprint"));
}

ACharacter* UArleonTraversalComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

void UArleonTraversalComponent::BeginPlay()
{
	Super::BeginPlay();
	if (ACharacter* Character = GetCharacter())
	{
		BaseWalkSpeed = Character->GetCharacterMovement()->MaxWalkSpeed;
		Camera = Character->FindComponentByClass<UCameraComponent>();
		if (Camera)
		{
			BaseFov = Camera->FieldOfView;
		}
	}
}

// ---------------------------------------------------------------------------
// Ввод

void UArleonTraversalComponent::SetupInput(UEnhancedInputComponent* Input, APlayerController* PlayerController)
{
	if (!Input)
	{
		return;
	}
	if (!MappingContext)
	{
		MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Traversal"));
		SprintAction = NewObject<UInputAction>(this, TEXT("IA_Sprint"));
		SprintAction->ValueType = EInputActionValueType::Boolean;
		MappingContext->MapKey(SprintAction, EKeys::LeftShift);
		MappingContext->MapKey(SprintAction, EKeys::Gamepad_LeftThumbstick);
	}
	Input->BindActionInstanceLambda(SprintAction, ETriggerEvent::Started, [this](const FInputActionInstance&) { bSprintHeld = true; });
	Input->BindActionInstanceLambda(SprintAction, ETriggerEvent::Completed, [this](const FInputActionInstance&) { bSprintHeld = false; });

	if (PlayerController)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(MappingContext, 10);
		}
	}
}

// ---------------------------------------------------------------------------
// Спринт

void UArleonTraversalComponent::UpdateSprint(float DeltaTime)
{
	ACharacter* Character = GetCharacter();
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();

	const UArleonMeleeComponent* Melee = Character->FindComponentByClass<UArleonMeleeComponent>();
	const bool bBlocking = Melee && Melee->IsBlocking();
	const UGlyphCastComponent* GlyphCast = Character->FindComponentByClass<UGlyphCastComponent>();
	const bool bCasting = GlyphCast && GlyphCast->GetState() != EGlyphCastState::Idle;
	const bool bHasInput = !Character->GetLastMovementInputVector().IsNearlyZero(0.1f);

	bSprinting = bSprintHeld && bHasInput && !bBlocking && !bCasting && !IsTraversing() && Move->IsMovingOnGround();

	// Уворот и другие системы могут менять скорость сами: трогаем только на земле.
	if (Move->MovementMode == MOVE_Walking || Move->MovementMode == MOVE_NavWalking)
	{
		const float Target = bBlocking ? BlockWalkSpeed : bSprinting ? SprintSpeed : BaseWalkSpeed;
		Move->MaxWalkSpeed = FMath::FInterpTo(Move->MaxWalkSpeed, Target, DeltaTime, 8.f);
	}

	// Анимация спринта поверх Anim Blueprint, пока бежим быстрее обычного.
	UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance();
	const bool bRunFast = bSprinting && Move->Velocity.Size2D() > BaseWalkSpeed + 80.f;
	if (AnimInstance)
	{
		UAnimMontage* Playing = SprintMontage.Get();
		const bool bPlaying = Playing && AnimInstance->Montage_IsPlaying(Playing);
		if (bRunFast && !bPlaying && !AnimInstance->IsAnyMontagePlaying()
			&& !SprintAnimation.IsNull() && FPackageName::DoesPackageExist(SprintAnimation.ToSoftObjectPath().GetLongPackageName()))
		{
			if (UAnimSequenceBase* Anim = SprintAnimation.LoadSynchronous())
			{
				SprintMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, AnimationSlotName, 0.2f, 0.25f, 1.f, 10000);
			}
		}
		else if (!bRunFast && bPlaying)
		{
			AnimInstance->Montage_Stop(0.25f, Playing);
			SprintMontage.Reset();
		}
	}

	if (Camera)
	{
		const float Speed2D = Move->Velocity.Size2D();
		const float RunAlpha = FMath::Clamp((Speed2D - BaseWalkSpeed) / FMath::Max(1.f, SprintSpeed - BaseWalkSpeed), 0.f, 1.f);
		Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, BaseFov + SprintFovBonus * RunAlpha, DeltaTime, 6.f));
	}
}

// ---------------------------------------------------------------------------
// Поиск препятствия

bool UArleonTraversalComponent::IsSolidObstacle(const FHitResult& Hit) const
{
	const UPrimitiveComponent* Component = Hit.GetComponent();
	if (!Component || Cast<APawn>(Hit.GetActor()))
	{
		return false;
	}
	// То, что может свободно двигаться (физика, подвижные предметы), для паркура не годится.
	if (Component->IsSimulatingPhysics() || Component->GetAttachmentRoot()->IsSimulatingPhysics())
	{
		return false;
	}
	if (bStaticObstaclesOnly && Component->Mobility == EComponentMobility::Movable)
	{
		return false;
	}
	return true;
}

bool UArleonTraversalComponent::IsCapsuleFree(const FVector& Center, float HalfHeight) const
{
	const ACharacter* Character = GetCharacter();
	const float Radius = Character->GetCapsuleComponent()->GetScaledCapsuleRadius();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ArleonTraversalFree), false, Character);
	const bool bBlocked = GetWorld()->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeCapsule(Radius - 2.f, FMath::Max(Radius, HalfHeight - 2.f)), Params);
	if (bDrawDebug)
	{
		DrawDebugCapsule(GetWorld(), Center, HalfHeight, Radius, FQuat::Identity, bBlocked ? FColor::Red : FColor::Green, false, 2.f);
	}
	return !bBlocked;
}

bool UArleonTraversalComponent::ProbeObstacle(const FVector& Dir, float Reach, FObstacle& Out) const
{
	const ACharacter* Character = GetCharacter();
	UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector Center = Character->GetActorLocation();
	const FVector Feet = Center - FVector(0.f, 0.f, HalfHeight);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ArleonTraversal), false, Character);

	// 1. Стена перед героем: лучи на высоте колен, пояса и груди, берём ближайшую.
	FHitResult Wall;
	bool bFound = false;
	for (const float H : { 50.f, 95.f, 140.f })
	{
		FHitResult Hit;
		const FVector Start = Feet + FVector(0.f, 0.f, H);
		const FVector End = Start + Dir * (Radius + Reach);
		if (World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(8.f), Params)
			&& FMath::Abs(Hit.ImpactNormal.Z) < 0.4f && IsSolidObstacle(Hit))
		{
			if (!bFound || Hit.Distance < Wall.Distance)
			{
				Wall = Hit;
				bFound = true;
			}
		}
	}
	if (!bFound)
	{
		return false;
	}

	Out.FaceDir = (-FVector(Wall.ImpactNormal.X, Wall.ImpactNormal.Y, 0.f)).GetSafeNormal();
	if (FVector::DotProduct(Out.FaceDir, Dir) < 0.5f)
	{
		return false; // идём вдоль стены, а не в неё
	}
	Out.WallPoint = FVector(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, Feet.Z);
	Out.Gap = FMath::Max(0.f, FVector::Dist2D(Center, Wall.ImpactPoint) - Radius);

	// 2. Верх препятствия: луч сверху вниз сразу за краем.
	const FVector TopProbe = Out.WallPoint + Out.FaceDir * 20.f;
	FHitResult Top;
	const FVector TopStart = TopProbe + FVector(0.f, 0.f, MaxLedgeHeight + 30.f);
	if (!World->SweepSingleByChannel(Top, TopStart, TopProbe + FVector(0.f, 0.f, 5.f), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(6.f), Params)
		|| Top.bStartPenetrating || Top.ImpactNormal.Z < 0.7f || !IsSolidObstacle(Top))
	{
		return false; // слишком высоко или верх кривой
	}
	Out.TopZ = Top.ImpactPoint.Z;
	Out.Height = Out.TopZ - Feet.Z;
	if (Out.Height < MinObstacleHeight || Out.Height > MaxLedgeHeight)
	{
		return false;
	}

	// 3. Толщина: ищем дальний край.
	Out.Depth = -1.f;
	for (float D = 35.f; D <= MaxVaultDepth + 1.f; D += 15.f)
	{
		const FVector P = Out.WallPoint + Out.FaceDir * D;
		FHitResult Down;
		const bool bHit = World->LineTraceSingleByChannel(Down, FVector(P.X, P.Y, Out.TopZ + 30.f), FVector(P.X, P.Y, Out.TopZ - 60.f), ECC_Visibility, Params);
		if (bHit && Down.bStartPenetrating)
		{
			break; // дальше препятствие выше — считаем его толстым
		}
		if (!bHit)
		{
			Out.Depth = D;
			break;
		}
	}

	// 4. Где встать наверху.
	Out.TopLocation = Out.WallPoint + Out.FaceDir * (Radius + 12.f);
	Out.TopLocation.Z = Out.TopZ + HalfHeight + 3.f;
	if (Out.Depth > 0.f && Out.Depth < Radius * 2.f + 12.f)
	{
		Out.bTopFree = false; // на тонкой стенке не встать
	}
	else
	{
		Out.bTopFree = IsCapsuleFree(Out.TopLocation, HalfHeight);
	}

	// 5. Где приземлиться за тонким препятствием.
	if (Out.Depth > 0.f)
	{
		FVector Land = Out.WallPoint + Out.FaceDir * (Out.Depth + Radius + 35.f);
		FHitResult Ground;
		if (World->LineTraceSingleByChannel(Ground, FVector(Land.X, Land.Y, Out.TopZ + 20.f), FVector(Land.X, Land.Y, Feet.Z - 300.f), ECC_Visibility, Params)
			&& !Ground.bStartPenetrating && Ground.ImpactNormal.Z > 0.7f)
		{
			Out.LandLocation = FVector(Land.X, Land.Y, Ground.ImpactPoint.Z + HalfHeight + 3.f);
			Out.bLandFree = IsCapsuleFree(Out.LandLocation, HalfHeight);
		}

		// Над препятствием, согнувшись: капсула пониже.
		const FVector Over = FVector(0.f, 0.f, Out.TopZ + Radius + 30.f) + FVector(Out.WallPoint.X, Out.WallPoint.Y, 0.f) + Out.FaceDir * (Out.Depth * 0.5f);
		Out.bOverFree = IsCapsuleFree(Over, Radius + 20.f);
	}

	if (bDrawDebug)
	{
		DrawDebugSphere(World, Wall.ImpactPoint, 10.f, 8, FColor::Yellow, false, 2.f);
		DrawDebugSphere(World, Top.ImpactPoint, 10.f, 8, FColor::Cyan, false, 2.f);
		UE_LOG(LogArleon, Log, TEXT("Паркур: высота %.0f, толщина %.0f, зазор %.0f, верх %d, приземление %d, над %d"),
			Out.Height, Out.Depth, Out.Gap, Out.bTopFree, Out.bLandFree, Out.bOverFree);
	}
	return true;
}

// ---------------------------------------------------------------------------
// Решение по пробелу

bool UArleonTraversalComponent::TryTraverse()
{
	ACharacter* Character = GetCharacter();
	if (!Character)
	{
		return false;
	}
	if (IsTraversing())
	{
		return true; // уже лезем: пробел ничего не делает
	}

	UCharacterMovementComponent* Move = Character->GetCharacterMovement();

	// Во время заклинания Полёт пробел поднимает выше.
	if (Move->MovementMode == MOVE_Flying)
	{
		Move->Velocity.Z = FMath::Max(Move->Velocity.Z, 0.f) + 300.f;
		return true;
	}

	if (const UGlyphCastComponent* GlyphCast = Character->FindComponentByClass<UGlyphCastComponent>())
	{
		if (GlyphCast->GetState() != EGlyphCastState::Idle)
		{
			return false;
		}
	}

	const FVector Velocity2D = FVector(Move->Velocity.X, Move->Velocity.Y, 0.f);
	const FVector Input = Character->GetLastMovementInputVector().GetSafeNormal2D();
	const bool bOnGround = Move->IsMovingOnGround();
	const bool bRunning = bOnGround && bSprinting && Velocity2D.Size() > SprintSpeed * 0.65f;

	FVector Dir;
	if (bRunning)
	{
		Dir = Velocity2D.GetSafeNormal();
	}
	else if (!Input.IsNearlyZero())
	{
		Dir = Input; // стоя — только если держим движение в сторону препятствия
	}
	else
	{
		return false;
	}

	FObstacle Ob;
	if (!ProbeObstacle(Dir, bRunning ? RunReach : StandReach + (bOnGround ? 0.f : 30.f), Ob))
	{
		return false;
	}

	const float Radius = Character->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Start = Character->GetActorLocation();
	const bool bLow = Ob.Height <= MaxVaultHeight;
	const bool bThin = Ob.Depth > 0.f;

	// Точка у стены на текущей высоте: туда сначала подходим.
	const FVector AtWall = FVector(Ob.WallPoint.X, Ob.WallPoint.Y, Start.Z) - Ob.FaceDir * (Radius + 4.f);
	const float Approach = FMath::Max(0.f, Ob.Gap - 4.f);

	TArray<FVector> Points;
	TArray<float> Times;
	Points.Add(Start);
	Times.Add(0.f);

	auto AddPoint = [&Points, &Times](const FVector& P, float Dt)
	{
		Points.Add(P);
		Times.Add(Times.Last() + Dt);
	};

	const FVector MidOver = FVector(Ob.WallPoint.X, Ob.WallPoint.Y, 0.f) + Ob.FaceDir * (Ob.Depth * 0.5f);

	// --- На бегу: перепрыгнуть ---
	if (bRunning && bLow && bThin && Ob.bLandFree && Ob.bOverFree)
	{
		const float Speed = FMath::Max(Velocity2D.Size(), 700.f);
		if (Approach > 20.f)
		{
			AddPoint(AtWall - Ob.FaceDir * 25.f + FVector(0.f, 0.f, 10.f), Approach / Speed);
		}
		AddPoint(FVector(MidOver.X, MidOver.Y, Ob.TopZ + HalfHeight * 0.55f), VaultTime * 0.45f);
		AddPoint(Ob.LandLocation, VaultTime * 0.55f);
		StartTraversal(EArleonTraversal::Vault, Ob, Points, Times, Ob.FaceDir * Speed * 0.85f);
		return true;
	}

	// --- Стоя или в прыжке рядом со стеной ---
	const bool bClose = Ob.Gap <= (bRunning ? RunReach : StandReach + (bOnGround ? 0.f : 30.f));
	if (!bClose)
	{
		return false;
	}

	if (bLow && bOnGround)
	{
		if (bThin && Ob.bLandFree && Ob.bOverFree)
		{
			const float Scale = FMath::Clamp(Ob.Height / MaxVaultHeight, 0.6f, 1.f);
			if (Approach > 5.f)
			{
				AddPoint(AtWall, Approach / 300.f);
			}
			AddPoint(FVector(AtWall.X, AtWall.Y, Ob.TopZ + HalfHeight * 0.6f), ClimbOverTime * 0.35f * Scale);
			AddPoint(FVector(MidOver.X, MidOver.Y, Ob.TopZ + HalfHeight * 0.6f), ClimbOverTime * 0.3f);
			AddPoint(Ob.LandLocation, ClimbOverTime * 0.35f * Scale);
			StartTraversal(EArleonTraversal::ClimbOver, Ob, Points, Times, FVector::ZeroVector);
			return true;
		}
		if (Ob.bTopFree)
		{
			if (Approach > 5.f)
			{
				AddPoint(AtWall, Approach / 300.f);
			}
			AddPoint(FVector(AtWall.X, AtWall.Y, Ob.TopZ + HalfHeight * 0.45f), MantleTime * 0.5f);
			AddPoint(Ob.TopLocation, MantleTime * 0.5f);
			StartTraversal(EArleonTraversal::Mantle, Ob, Points, Times, FVector::ZeroVector);
			return true;
		}
		return false;
	}

	// --- Высокий уступ (или зацеп в прыжке) ---
	if (Ob.bTopFree)
	{
		if (Approach > 5.f)
		{
			AddPoint(AtWall, Approach / 350.f);
		}
		const float HangZ = Ob.TopZ - HalfHeight * 0.35f;
		if (Start.Z < HangZ - 20.f)
		{
			AddPoint(FVector(AtWall.X, AtWall.Y, HangZ), LedgeClimbTime * 0.35f);
		}
		AddPoint(FVector(AtWall.X, AtWall.Y, Ob.TopZ + HalfHeight * 0.5f), LedgeClimbTime * 0.4f);
		AddPoint(Ob.TopLocation, LedgeClimbTime * 0.25f);
		StartTraversal(bLow ? EArleonTraversal::Mantle : EArleonTraversal::LedgeClimb, Ob, Points, Times, FVector::ZeroVector);
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------------
// Движение по пути

void UArleonTraversalComponent::StartTraversal(EArleonTraversal Type, const FObstacle& Obstacle, const TArray<FVector>& Points, const TArray<float>& Times, const FVector& ExitVelocity)
{
	ACharacter* Character = GetCharacter();
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();

	// Прерываем удар и блок: руки заняты.
	if (UArleonMeleeComponent* Melee = Character->FindComponentByClass<UArleonMeleeComponent>())
	{
		Melee->CancelAttack();
		Melee->StopBlock();
	}

	Current = Type;
	PathPoints = Points;
	PathTimes = Times;
	PathElapsed = 0.f;
	PathExitVelocity = ExitVelocity;

	// Касательные Catmull-Rom (в см/с), на концах — текущая скорость и скорость выхода.
	const int32 Num = PathPoints.Num();
	PathTangents.SetNum(Num);
	for (int32 i = 0; i < Num; ++i)
	{
		if (i == 0)
		{
			PathTangents[i] = Type == EArleonTraversal::Vault ? FVector(Move->Velocity.X, Move->Velocity.Y, 0.f) : FVector::ZeroVector;
		}
		else if (i == Num - 1)
		{
			PathTangents[i] = ExitVelocity;
		}
		else
		{
			PathTangents[i] = (PathPoints[i + 1] - PathPoints[i - 1]) / FMath::Max(0.01f, PathTimes[i + 1] - PathTimes[i - 1]);
		}
	}

	bSavedOrientToMovement = Move->bOrientRotationToMovement;
	Move->bOrientRotationToMovement = false;
	Move->StopMovementImmediately();
	Move->SetMovementMode(MOVE_Flying);
	Character->SetActorRotation(Obstacle.FaceDir.Rotation());

	// Путь ведём сами: движение корня из анимаций (клипы _RM) не применяем.
	if (UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance())
	{
		if (UAnimMontage* Playing = SprintMontage.Get())
		{
			AnimInstance->Montage_Stop(0.1f, Playing);
			SprintMontage.Reset();
		}
		SavedRootMotionMode = AnimInstance->RootMotionMode;
		AnimInstance->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
	}

	const float Duration = PathTimes.Last();
	switch (Type)
	{
	case EArleonTraversal::Vault:      PlayAnimation(VaultAnimation, Duration); break;
	case EArleonTraversal::ClimbOver:  PlayAnimation(ClimbOverAnimation, Duration); break;
	case EArleonTraversal::Mantle:     PlayAnimation(MantleAnimation, Duration); break;
	case EArleonTraversal::LedgeClimb: PlayAnimation(LedgeClimbAnimation, Duration); break;
	default: break;
	}

	OnTraversalStarted.Broadcast(Type);
}

FVector UArleonTraversalComponent::EvaluatePath(float Time) const
{
	const int32 Num = PathPoints.Num();
	if (Num == 0)
	{
		return FVector::ZeroVector;
	}
	if (Time >= PathTimes.Last())
	{
		return PathPoints.Last();
	}
	for (int32 i = 0; i < Num - 1; ++i)
	{
		if (Time <= PathTimes[i + 1])
		{
			const float SegTime = FMath::Max(0.001f, PathTimes[i + 1] - PathTimes[i]);
			const float A = FMath::Clamp((Time - PathTimes[i]) / SegTime, 0.f, 1.f);
			return FMath::CubicInterp(PathPoints[i], PathTangents[i] * SegTime, PathPoints[i + 1], PathTangents[i + 1] * SegTime, A);
		}
	}
	return PathPoints.Last();
}

void UArleonTraversalComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ACharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}

	UpdateSprint(DeltaTime);

	if (!IsTraversing())
	{
		return;
	}

	PathElapsed += DeltaTime;
	Character->SetActorLocation(EvaluatePath(PathElapsed), false, nullptr, ETeleportType::None);
	Character->GetCharacterMovement()->Velocity = FVector::ZeroVector;

	if (PathElapsed >= PathTimes.Last())
	{
		FinishTraversal();
	}
}

void UArleonTraversalComponent::FinishTraversal()
{
	ACharacter* Character = GetCharacter();
	Current = EArleonTraversal::None;
	if (!Character)
	{
		return;
	}
	if (UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance())
	{
		AnimInstance->SetRootMotionMode(SavedRootMotionMode);
	}
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	Move->bOrientRotationToMovement = bSavedOrientToMovement;
	Move->SetMovementMode(MOVE_Falling); // сам найдёт пол и перейдёт в ходьбу
	Move->Velocity = PathExitVelocity;
}

void UArleonTraversalComponent::CancelTraversal()
{
	if (!IsTraversing())
	{
		return;
	}
	PathExitVelocity = FVector::ZeroVector;
	FinishTraversal();
	if (ACharacter* Character = GetCharacter())
	{
		if (UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance())
		{
			AnimInstance->StopSlotAnimation(0.15f, AnimationSlotName);
		}
	}
}

void UArleonTraversalComponent::PlayAnimation(const TSoftObjectPtr<UAnimSequenceBase>& Animation, float Duration) const
{
	if (Animation.IsNull() || !FPackageName::DoesPackageExist(Animation.ToSoftObjectPath().GetLongPackageName()))
	{
		return;
	}
	UAnimSequenceBase* AnimSequence = Animation.LoadSynchronous();
	const ACharacter* Character = GetCharacter();
	UAnimInstance* AnimInstance = Character ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimSequence || !AnimInstance)
	{
		return;
	}
	const float Rate = FMath::Clamp(AnimSequence->GetPlayLength() / FMath::Max(Duration, 0.1f), 0.5f, 3.f);
	AnimInstance->PlaySlotAnimationAsDynamicMontage(AnimSequence, AnimationSlotName, 0.1f, 0.2f, Rate);
}
