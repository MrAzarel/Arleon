// Arleon — ближний бой.

#include "ArleonMeleeComponent.h"
#include "Magic/GlyphCastComponent.h"
#include "CombatDamageable.h"
#include "Arleon.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

UArleonMeleeComponent::UArleonMeleeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	// Удары руками из шаблона Third Person — пока нет анимаций с топором.
	AttackAnimations.Add(TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"))));
	AttackAnimations.Add(TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02"))));
	AttackAnimations.Add(TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_03.MM_Attack_03"))));
}

void UArleonMeleeComponent::BeginPlay()
{
	Super::BeginPlay();
	BuildWeapon();
}

// ---------------------------------------------------------------------------
// Оружие

void UArleonMeleeComponent::BuildWeapon()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->GetMesh())
	{
		return;
	}

	WeaponRoot = NewObject<USceneComponent>(Character, TEXT("WeaponRoot"));
	WeaponRoot->SetupAttachment(Character->GetMesh(), WeaponSocket);
	WeaponRoot->RegisterComponent();
	WeaponRoot->SetRelativeTransform(WeaponOffset);

	auto AddPart = [this, Character](const TCHAR* Name, UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation, const FVector& Scale, const FLinearColor& Color)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Character, Name);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetupAttachment(WeaponRoot);
		Part->RegisterComponent();
		Part->SetRelativeLocationAndRotation(Location, Rotation);
		Part->SetRelativeScale3D(Scale);
		if (UMaterialInstanceDynamic* Material = Part->CreateDynamicMaterialInstance(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), Color);
		}
		return Part;
	};

	if (UStaticMesh* Custom = WeaponMesh.LoadSynchronous())
	{
		AddPart(TEXT("Weapon"), Custom, FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector, FLinearColor::White);
		return;
	}

	// Заглушка: рунный топор отца. Рукоять вдоль оси Z кости руки, лезвие сверху.
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!Cylinder || !Cube)
	{
		return;
	}
	AddPart(TEXT("AxeHandle"), Cylinder, FVector(0.f, 0.f, 18.f), FRotator::ZeroRotator, FVector(0.035f, 0.035f, 0.6f), FLinearColor(0.25f, 0.15f, 0.07f));
	AddPart(TEXT("AxeBlade"), Cube, FVector(9.f, 0.f, 44.f), FRotator::ZeroRotator, FVector(0.16f, 0.02f, 0.14f), FLinearColor(0.45f, 0.47f, 0.5f));
	AddPart(TEXT("AxeRune"), Cube, FVector(12.f, 0.f, 44.f), FRotator::ZeroRotator, FVector(0.05f, 0.025f, 0.05f), FLinearColor(0.4f, 0.75f, 1.f));
}

// ---------------------------------------------------------------------------
// Ввод

void UArleonMeleeComponent::SetupInput(UEnhancedInputComponent* Input, APlayerController* PlayerController)
{
	if (!Input)
	{
		return;
	}
	if (!MappingContext)
	{
		MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Melee"));
		AttackAction = NewObject<UInputAction>(this, TEXT("IA_MeleeAttack"));
		AttackAction->ValueType = EInputActionValueType::Boolean;
		MappingContext->MapKey(AttackAction, EKeys::LeftMouseButton);
		MappingContext->MapKey(AttackAction, EKeys::Gamepad_RightTrigger);
	}
	Input->BindActionInstanceLambda(AttackAction, ETriggerEvent::Started, [this](const FInputActionInstance&) { Attack(); });

	if (PlayerController)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(MappingContext, 10);
		}
	}
}

// ---------------------------------------------------------------------------
// Удары

void UArleonMeleeComponent::Attack()
{
	// Во время начертания рун руки заняты.
	if (const UGlyphCastComponent* GlyphCast = GetOwner()->FindComponentByClass<UGlyphCastComponent>())
	{
		if (GlyphCast->GetState() != EGlyphCastState::Idle)
		{
			return;
		}
	}

	if (!bAttacking)
	{
		StartSwing(0);
		return;
	}

	// Заказ следующего удара комбо.
	if (Elapsed >= AttackDuration * ComboInputFrom && ComboIndex + 1 < FMath::Max(AttackAnimations.Num(), 3))
	{
		bComboQueued = true;
	}
}

void UArleonMeleeComponent::CancelAttack()
{
	if (!bAttacking)
	{
		return;
	}
	bAttacking = false;
	bComboQueued = false;
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance())
		{
			AnimInstance->StopSlotAnimation(0.15f, AnimationSlotName);
		}
	}
}

void UArleonMeleeComponent::StartSwing(int32 Index)
{
	bAttacking = true;
	bHitDone = false;
	bComboQueued = false;
	ComboIndex = Index;
	Elapsed = 0.f;

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	// Разворачиваемся туда, куда смотрит камера.
	if (const AController* Controller = Character->GetController())
	{
		Character->SetActorRotation(FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f));
	}

	if (AttackAnimations.Num() > 0)
	{
		if (UAnimSequenceBase* Anim = AttackAnimations[Index % AttackAnimations.Num()].LoadSynchronous())
		{
			if (UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance())
			{
				const float Rate = FMath::Clamp(Anim->GetPlayLength() / FMath::Max(AttackDuration, 0.1f), 0.5f, 3.f);
				AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, AnimationSlotName, 0.08f, 0.15f, Rate);
			}
		}
	}
}

void UArleonMeleeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bAttacking)
	{
		return;
	}

	Elapsed += DeltaTime;
	if (!bHitDone && Elapsed >= AttackDuration * HitMoment)
	{
		bHitDone = true;
		DoHitTrace();
	}

	if (Elapsed >= AttackDuration)
	{
		if (bComboQueued)
		{
			StartSwing(ComboIndex + 1);
		}
		else
		{
			bAttacking = false;
		}
	}
}

void UArleonMeleeComponent::DoHitTrace()
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	const FVector Forward = Owner->GetActorForwardVector();
	const FVector Start = Owner->GetActorLocation() + Forward * 40.f;
	const FVector End = Owner->GetActorLocation() + Forward * Reach;

	FCollisionObjectQueryParams Types;
	Types.AddObjectTypesToQuery(ECC_Pawn);
	Types.AddObjectTypesToQuery(ECC_PhysicsBody);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ArleonMelee), false, Owner);

	TArray<FHitResult> Hits;
	World->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Types, FCollisionShape::MakeSphere(SweepRadius), Params);

	const bool bFinisher = ComboIndex >= 2;
	const float HitDamage = Damage * (bFinisher ? FinisherDamageMultiplier : 1.f);
	TSet<AActor*> Damaged;

	for (const FHitResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (!Target || Damaged.Contains(Target))
		{
			continue;
		}
		Damaged.Add(Target);

		const FVector Impulse = Forward * KnockbackImpulse * (bFinisher ? 2.f : 1.f) + FVector::UpVector * 100.f;
		if (ICombatDamageable* Damageable = Cast<ICombatDamageable>(Target))
		{
			Damageable->ApplyDamage(HitDamage, Owner, Hit.ImpactPoint, Impulse);
		}
		else
		{
			UGameplayStatics::ApplyDamage(Target, HitDamage, Owner->GetInstigatorController(), Owner, nullptr);
		}
		OnHit.Broadcast(Target, HitDamage);
	}

	if (bDrawDebug)
	{
		DrawDebugCapsule(World, (Start + End) * 0.5f, (Reach - 40.f) * 0.5f + SweepRadius, SweepRadius,
			FRotationMatrix::MakeFromZ(Forward).ToQuat(), Damaged.Num() > 0 ? FColor::Red : FColor::Yellow, false, 0.4f);
	}
}
