// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#include "ArleonCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Arleon.h"
#include "AbilitySystemComponent.h"
#include "Magic/SoulAttributeSet.h"
#include "Magic/GlyphCastComponent.h"
#include "Magic/GlyphRuneDisplayComponent.h"
#include "Magic/Souls/SoulHarvestComponent.h"
#include "Magic/Souls/KarmaSubsystem.h"
#include "Magic/Souls/SoulFlaskComponent.h"
#include "Combat/ArleonMeleeComponent.h"
#include "Combat/CombatCameraComponent.h"
#include "Movement/ArleonTraversalComponent.h"
#include "Magic/SpellBookComponent.h"
#include "Movement/SoulAirMotionComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "TimerManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"

AArleonCharacter::AArleonCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	// Шаблон боя ищет игрока по тегу Player (удары врагов, EQS).
	Tags.AddUnique(FName(TEXT("Player")));
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	// Камера из-за правого плеча: 2,5 м назад, 0,6 м вправо, около 1,7 м над землёй.
	// Расстояние ведёт CombatCameraComponent: в бою камера отъезжает на 3,8 м.
	CameraBoom->TargetArmLength = 250.0f;
	CameraBoom->SocketOffset = FVector(0.0f, 60.0f, 0.0f);
	CameraBoom->TargetOffset = FVector(0.0f, 0.0f, 75.0f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 12.0f;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Магия душ
	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	SoulAttributes = CreateDefaultSubobject<USoulAttributeSet>(TEXT("SoulAttributes"));
	GlyphCast = CreateDefaultSubobject<UGlyphCastComponent>(TEXT("GlyphCast"));
	GlyphCast->SetCamera(FollowCamera);

	RuneDisplay = CreateDefaultSubobject<UGlyphRuneDisplayComponent>(TEXT("RuneDisplay"));
	RuneDisplay->SetupAttachment(RootComponent);

	SoulHarvest = CreateDefaultSubobject<USoulHarvestComponent>(TEXT("SoulHarvest"));

	SoulFlask = CreateDefaultSubobject<USoulFlaskComponent>(TEXT("SoulFlask"));
	SoulFlask->SetupAttachment(GetMesh());

	Melee = CreateDefaultSubobject<UArleonMeleeComponent>(TEXT("Melee"));
	Traversal = CreateDefaultSubobject<UArleonTraversalComponent>(TEXT("Traversal"));
	SpellBook = CreateDefaultSubobject<USpellBookComponent>(TEXT("SpellBook"));
	AirMotion = CreateDefaultSubobject<USoulAirMotionComponent>(TEXT("AirMotion"));
	CombatCamera = CreateDefaultSubobject<UCombatCameraComponent>(TEXT("CombatCamera"));
	CombatCamera->SetCameraBoom(CameraBoom);

	// Перекат из бесплатного набора Quaternius (CC0), перенесён на Manny. Назад — процедурный кувырок.
	DodgeAnimation = TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Animations/Arleon/A_Roll_Fwd.A_Roll_Fwd")));

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

void AArleonCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		// Пробел: паркур, если рядом препятствие, иначе обычный прыжок
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AArleonCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AArleonCharacter::DoJumpEnd);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AArleonCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AArleonCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AArleonCharacter::Look);

		// Руны и избранное: клавиши создаются в самом компоненте
		APlayerController* PC = Cast<APlayerController>(GetController());
		GlyphCast->SetupInput(EnhancedInputComponent, PC);
		SoulHarvest->SetupInput(EnhancedInputComponent, PC);
		Melee->SetupInput(EnhancedInputComponent, PC);
		Traversal->SetupInput(EnhancedInputComponent, PC);
		SpellBook->SetupInput(EnhancedInputComponent, PC);

		// Уворот: Alt и B на геймпаде, тоже без ассетов
		if (!DodgeAction)
		{
			DodgeAction = NewObject<UInputAction>(this, TEXT("IA_Dodge"));
			DodgeAction->ValueType = EInputActionValueType::Boolean;
			DodgeMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Dodge"));
			DodgeMappingContext->MapKey(DodgeAction, EKeys::LeftAlt);
			DodgeMappingContext->MapKey(DodgeAction, EKeys::Gamepad_FaceButton_Right);

			// F1 — к старту, F2–F4 — в тестовые комнаты Lvl_Combat.
			const FKey RoomKeys[4] = { EKeys::F1, EKeys::F2, EKeys::F3, EKeys::F4 };
			for (int32 i = 0; i < 4; ++i)
			{
				UInputAction* Action = NewObject<UInputAction>(this, *FString::Printf(TEXT("IA_GoToRoom%d"), i));
				Action->ValueType = EInputActionValueType::Boolean;
				DodgeMappingContext->MapKey(Action, RoomKeys[i]);
				RoomActions.Add(Action);
			}
		}
		EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Started, this, &AArleonCharacter::Dodge);
		for (int32 i = 0; i < RoomActions.Num(); ++i)
		{
			EnhancedInputComponent->BindActionInstanceLambda(RoomActions[i].Get(), ETriggerEvent::Started, [this, i](const FInputActionInstance&) { GoToRoom(i); });
		}
		if (PC)
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
			{
				Subsystem->AddMappingContext(DodgeMappingContext, 10);
			}
		}
	}
	else
	{
		UE_LOG(LogArleon, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AArleonCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void AArleonCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AArleonCharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void AArleonCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AArleonCharacter::DoJumpStart()
{
	if (bIsDead || bIsDodging)
	{
		return;
	}
	// Перепрыгнуть, перелезть или вскарабкаться, если перед героем подходящее препятствие.
	if (Traversal->TryTraverse())
	{
		return;
	}
	Melee->StopBlock();
	Jump();
}

void AArleonCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}

// ---------------------------------------------------------------------------
// Магия душ

void AArleonCharacter::BeginPlay()
{
	Super::BeginPlay();

	AbilitySystem->InitAbilityActorInfo(this, this);
	GlyphCast->GrantSpellAbilities(AbilitySystem);

	MeshBaseRelativeTransform = GetMesh()->GetRelativeTransform();
}

void AArleonCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	AbilitySystem->InitAbilityActorInfo(this, this);
}

void AArleonCharacter::ApplyDamage(float Damage, AActor* DamageCauser, const FVector& DamageLocation, const FVector& DamageImpulse)
{
	if (bIsDead || Damage <= 0.f)
	{
		return;
	}

	// Удар по герою начинает бой, даже если он увернулся или закрылся.
	if (DamageCauser && DamageCauser != this && DamageCauser->IsA<APawn>())
	{
		CombatCamera->NotifyCombat();
	}

	// Неуязвимость в начале уворота.
	if (bIsDodging && GetWorld()->GetTimeSeconds() - DodgeStartTime < DodgeInvulnerableTime)
	{
		return;
	}

	// Блок топором: удар спереди не проходит, в начале блока — парирование.
	if (Melee->TryBlockHit(DamageCauser, Damage) && Damage <= 0.f)
	{
		return;
	}

	// Удар во время жеста срывает заклинание, во время ввода — ломает.
	GlyphCast->NotifyCasterHit();
	SoulHarvest->NotifyOwnerHit();
	Melee->CancelAttack();

	const float Health = AbilitySystem->GetNumericAttributeBase(USoulAttributeSet::GetHealthAttribute());
	AbilitySystem->SetNumericAttributeBase(USoulAttributeSet::GetHealthAttribute(), FMath::Max(0.f, Health - Damage));
	GetCharacterMovement()->AddImpulse(DamageImpulse, true);

	if (AbilitySystem->GetNumericAttribute(USoulAttributeSet::GetHealthAttribute()) <= 0.f)
	{
		HandleDeath();
	}
}

void AArleonCharacter::HandleDeath()
{
	if (bIsDead)
	{
		return;
	}
	bIsDead = true;
	UE_LOG(LogArleon, Log, TEXT("Герой погиб"));
	Traversal->CancelTraversal();
	AirMotion->StopAll();
	Melee->StopBlock();
	SpellBook->Close();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		DisableInput(PC);
	}
	GetCharacterMovement()->DisableMovement();
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);
}

void AArleonCharacter::ApplyHealing(float Healing, AActor* Healer)
{
	const float Health = AbilitySystem->GetNumericAttributeBase(USoulAttributeSet::GetHealthAttribute());
	AbilitySystem->SetNumericAttributeBase(USoulAttributeSet::GetHealthAttribute(), Health + Healing);
}

void AArleonCharacter::AddSouls(int32 Amount)
{
	const float Souls = AbilitySystem->GetNumericAttributeBase(USoulAttributeSet::GetSoulsAttribute());
	AbilitySystem->SetNumericAttributeBase(USoulAttributeSet::GetSoulsAttribute(), Souls + Amount);
}

void AArleonCharacter::SpawnPlants(int32 Count, int32 bCultivated)
{
	SoulHarvest->SpawnTestPlants(Count > 0 ? FMath::Min(Count, 64) : 12, 250.f, bCultivated != 0);
}

void AArleonCharacter::AddKarma(float Delta)
{
	if (UKarmaSubsystem* Karma = UKarmaSubsystem::Get(this))
	{
		Karma->AddKarma(Delta, TEXT("чит"));
	}
}

void AArleonCharacter::GoToRoom(int32 Index)
{
	// Точки задаёт скрипт Tools/BuildCombatRooms.py: TargetPoint с тегами ArleonRoomSpawn и Room<N>.
	AActor* Target = nullptr;
	const FName RoomTag(*FString::Printf(TEXT("Room%d"), Index));
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (Index == 0 ? It->IsA<APlayerStart>() : (It->ActorHasTag(TEXT("ArleonRoomSpawn")) && It->ActorHasTag(RoomTag)))
		{
			Target = *It;
			break;
		}
	}
	if (!Target)
	{
		UE_LOG(LogArleon, Warning, TEXT("Комната %d не найдена на уровне"), Index);
		return;
	}
	Traversal->CancelTraversal();
	AirMotion->StopAll();
	GetCharacterMovement()->StopMovementImmediately();
	TeleportTo(Target->GetActorLocation() + FVector(0.f, 0.f, 10.f), Target->GetActorRotation());
	if (AController* PC = GetController())
	{
		PC->SetControlRotation(FRotator(-10.f, Target->GetActorRotation().Yaw, 0.f));
	}
}

void AArleonCharacter::UnlockAllGlyphs()
{
	for (int32 i = 1; i <= 6; ++i)
	{
		GlyphCast->UnlockGlyph(static_cast<EGlyph>(i));
	}
	GlyphCast->SetUnlockedFavoriteSlots(3);
}

// ---------------------------------------------------------------------------
// Перекат

void AArleonCharacter::Dodge()
{
	if (bIsDead || bIsDodging || !GetCharacterMovement()->IsMovingOnGround())
	{
		return;
	}
	if (GetWorld()->GetTimeSeconds() - DodgeEndTime < DodgeRecovery)
	{
		return;
	}

	// Во время жеста или слома перекатиться нельзя, а ввод рун перекат отменяет.
	const EGlyphCastState CastState = GlyphCast->GetState();
	if (CastState == EGlyphCastState::Gesturing || CastState == EGlyphCastState::Broken)
	{
		return;
	}
	if (Traversal->IsTraversing())
	{
		return;
	}
	GlyphCast->CancelInput();
	Melee->CancelAttack();
	Melee->StopBlock();

	// Направление: куда жмёт игрок, иначе назад от камеры.
	DodgeDirection = GetLastMovementInputVector().GetSafeNormal2D();
	bDodgeBackward = DodgeDirection.IsNearlyZero();
	if (bDodgeBackward)
	{
		const float Yaw = GetController() ? GetController()->GetControlRotation().Yaw : GetActorRotation().Yaw;
		DodgeDirection = -FRotator(0.f, Yaw, 0.f).Vector();
	}

	bIsDodging = true;
	DodgeElapsed = 0.f;
	DodgeStartTime = GetWorld()->GetTimeSeconds();

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	SavedGroundFriction = Movement->GroundFriction;
	SavedBrakingDeceleration = Movement->BrakingDecelerationWalking;
	Movement->GroundFriction = 0.f;
	Movement->BrakingDecelerationWalking = 0.f;
	Movement->bOrientRotationToMovement = false;

	// Кувырок вперёд — лицом по направлению, назад — лицом к камере.
	SetActorRotation(bDodgeBackward ? (-DodgeDirection).Rotation() : DodgeDirection.Rotation());

	UAnimSequenceBase* Anim = (bDodgeBackward ? DodgeBackAnimation : DodgeAnimation).LoadSynchronous();
	bDodgeProcedural = !Anim && bProceduralRoll;
	if (Anim)
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			// Укладываем сам кувырок во время переката; хвост со стойкой срежет EndDodge.
			const float RollLength = DodgeAnimationRollLength > 0.f ? FMath::Min(DodgeAnimationRollLength, Anim->GetPlayLength()) : Anim->GetPlayLength();
			const float Rate = FMath::Max(0.1f, RollLength / DodgeDuration);
			AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, TEXT("DefaultSlot"), 0.05f, 0.2f, Rate);
		}
	}
}

void AArleonCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bIsDodging)
	{
		return;
	}

	DodgeElapsed += DeltaSeconds;
	const float Duration = FMath::Max(DodgeDuration, KINDA_SMALL_NUMBER);
	const float X = FMath::Clamp(DodgeElapsed / Duration, 0.f, 1.f);

	// Путь s(x) = D * (1 - (1 - x)^n): быстрый старт, плавное торможение, ровно D за время переката.
	// Скорость — производная пути.
	const float N = DodgeEaseExponent;
	const float Speed = DodgeDistance * N * FMath::Pow(1.f - X, N - 1.f) / Duration;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->Velocity = FVector(DodgeDirection.X * Speed, DodgeDirection.Y * Speed, Movement->Velocity.Z);

	if (bDodgeProcedural)
	{
		// Временный кувырок: меш поворачивается на 360° вокруг центра капсулы.
		const float Angle = 360.f * FMath::InterpEaseInOut(0.f, 1.f, X, 2.f) * (bDodgeBackward ? 1.f : -1.f);
		const FTransform Roll(FRotator(Angle, 0.f, 0.f));
		GetMesh()->SetRelativeTransform(MeshBaseRelativeTransform * Roll);
	}

	if (X >= 1.f)
	{
		EndDodge();
	}
}

void AArleonCharacter::EndDodge()
{
	bIsDodging = false;
	DodgeEndTime = GetWorld()->GetTimeSeconds();

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->GroundFriction = SavedGroundFriction;
	Movement->BrakingDecelerationWalking = SavedBrakingDeceleration;
	Movement->bOrientRotationToMovement = true;
	Movement->Velocity = FVector(0.f, 0.f, Movement->Velocity.Z);

	if (bDodgeProcedural)
	{
		GetMesh()->SetRelativeTransform(MeshBaseRelativeTransform);
	}
	else if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->StopSlotAnimation(0.2f, TEXT("DefaultSlot"));
	}
}
