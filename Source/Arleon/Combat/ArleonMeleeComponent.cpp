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
#include "Materials/MaterialInterface.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/PackageName.h"
#include "ReferenceSkeleton.h"
#include "Engine/SkinnedAsset.h"

namespace
{
	TSoftObjectPtr<UAnimSequenceBase> MeleeAnim(const TCHAR* Name)
	{
		return TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(FString::Printf(TEXT("/Game/Animations/Arleon/%s.%s"), Name, Name)));
	}

	bool MeleeAnimExists(const TSoftObjectPtr<UAnimSequenceBase>& Animation)
	{
		return !Animation.IsNull() && FPackageName::DoesPackageExist(Animation.ToSoftObjectPath().GetLongPackageName());
	}

	/** Удары руками из шаблона — если анимаций с топором ещё нет. */
	const TCHAR* UnarmedAttacks[3] = {
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"),
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02"),
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_03.MM_Attack_03"),
	};
}

UArleonMeleeComponent::UArleonMeleeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	// Удары мечом из набора Quaternius (CC0), перенесены на Manny. Нет файлов — удары руками из шаблона.
	AttackAnimations.Add(MeleeAnim(TEXT("A_Axe_Attack_01")));
	AttackAnimations.Add(MeleeAnim(TEXT("A_Axe_Attack_02")));
	AttackAnimations.Add(MeleeAnim(TEXT("A_Axe_Attack_03")));
	BlockIdleAnimation = MeleeAnim(TEXT("A_BlockIdle"));
	BlockHitAnimation = MeleeAnim(TEXT("A_BlockHit"));
	ParryAnimation = MeleeAnim(TEXT("A_Parry"));
}

void UArleonMeleeComponent::BeginPlay()
{
	Super::BeginPlay();
	BuildWeapon();
}

// ---------------------------------------------------------------------------
// Оружие

bool UArleonMeleeComponent::ComputeAutoGrip(FTransform& OutGrip) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	const USkinnedAsset* Asset = Mesh ? Mesh->GetSkinnedAsset() : nullptr;
	if (!Asset)
	{
		return false;
	}

	// Позиции костей в позе по умолчанию, в пространстве меша.
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	auto BoneCS = [&Ref](FName Bone, FTransform& Out)
	{
		int32 Index = Ref.FindBoneIndex(Bone);
		if (Index == INDEX_NONE)
		{
			return false;
		}
		FTransform T = FTransform::Identity;
		while (Index != INDEX_NONE)
		{
			T = T * Ref.GetRefBonePose()[Index];
			Index = Ref.GetParentIndex(Index);
		}
		Out = T;
		return true;
	};

	FTransform Hand, Index, Middle, Pinky, Thumb;
	if (!BoneCS(WeaponSocket, Hand) || !BoneCS(TEXT("index_01_r"), Index) || !BoneCS(TEXT("middle_01_r"), Middle)
		|| !BoneCS(TEXT("pinky_01_r"), Pinky) || !BoneCS(TEXT("thumb_01_r"), Thumb))
	{
		return false;
	}

	// В пространстве кисти: рукоять идёт от мизинца к указательному, лезвие смотрит по пальцам.
	const FVector PIndex = Hand.InverseTransformPosition(Index.GetLocation());
	const FVector PMiddle = Hand.InverseTransformPosition(Middle.GetLocation());
	const FVector PPinky = Hand.InverseTransformPosition(Pinky.GetLocation());
	const FVector PThumb = Hand.InverseTransformPosition(Thumb.GetLocation());

	const FVector Up = (PIndex - PPinky).GetSafeNormal();
	FVector Forward = PMiddle - FVector::DotProduct(PMiddle, Up) * Up;
	Forward.Normalize();
	if (Up.IsNearlyZero() || Forward.IsNearlyZero())
	{
		return false;
	}

	// Рукоять лежит в кулаке: у основания пальцев, чуть в сторону ладони (туда, где большой палец).
	FVector Palm = FVector::CrossProduct(Up, Forward);
	const FVector Base = (PIndex + PPinky) * 0.5f;
	if (FVector::DotProduct(Palm, PThumb - Base) < 0.f)
	{
		Palm = -Palm;
	}
	const FVector Grip = Base + Palm * 3.f - Forward * 1.f;

	OutGrip = FTransform(FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat(), Grip);
	return true;
}

void UArleonMeleeComponent::BuildWeapon()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->GetMesh())
	{
		return;
	}

	FTransform Grip = FTransform::Identity;
	if (bAutoGrip && !ComputeAutoGrip(Grip))
	{
		UE_LOG(LogArleon, Warning, TEXT("Топор: не нашёл кости пальцев, крепится к %s без автоматического хвата"), *WeaponSocket.ToString());
	}

	WeaponRoot = NewObject<USceneComponent>(Character, TEXT("WeaponRoot"));
	WeaponRoot->SetupAttachment(Character->GetMesh(), WeaponSocket);
	WeaponRoot->RegisterComponent();
	WeaponRoot->SetRelativeTransform(WeaponOffset * Grip);

	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Magic/M_RuneGlow.M_RuneGlow"));

	auto AddPart = [this, Character, Glow](const TCHAR* Name, UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation, const FVector& Scale, const FLinearColor& Color, bool bGlow)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Character, Name);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCastShadow(!bGlow);
		Part->SetupAttachment(WeaponRoot);
		Part->RegisterComponent();
		Part->SetRelativeLocationAndRotation(Location, Rotation);
		Part->SetRelativeScale3D(Scale);
		if (bGlow && Glow)
		{
			Part->SetMaterial(0, Glow);
		}
		if (UMaterialInstanceDynamic* Material = Part->CreateDynamicMaterialInstance(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), Color);
			if (bGlow)
			{
				Material->SetScalarParameterValue(TEXT("Intensity"), 6.f);
			}
		}
		return Part;
	};

	if (UStaticMesh* Custom = WeaponMesh.LoadSynchronous())
	{
		AddPart(TEXT("Weapon"), Custom, FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector, FLinearColor::White, false);
		return;
	}

	// Рунный топор отца из простых фигур. Оси: Z — вдоль рукояти вверх (к большому пальцу),
	// X — куда смотрит лезвие, начало координат — место хвата. Размеры в см.
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!Cylinder || !Cube || !Sphere)
	{
		return;
	}

	const FLinearColor Wood(0.22f, 0.12f, 0.05f);
	const FLinearColor Leather(0.08f, 0.05f, 0.03f);
	const FLinearColor Iron(0.18f, 0.18f, 0.19f);
	const FLinearColor Steel(0.55f, 0.57f, 0.6f);
	const FLinearColor Rune(0.35f, 0.75f, 1.f);
	const FRotator Flat(0.f, 0.f, 90.f); // цилиндр плашмя: диск в плоскости XZ

	// Рукоять 70 см: от хвата 12 см вниз, 58 вверх.
	AddPart(TEXT("AxeHandle"), Cylinder, FVector(0.f, 0.f, 23.f), FRotator::ZeroRotator, FVector(0.032f, 0.032f, 0.70f), Wood, false);
	AddPart(TEXT("AxeGrip"), Cylinder, FVector(0.f, 0.f, 1.f), FRotator::ZeroRotator, FVector(0.04f, 0.04f, 0.18f), Leather, false);
	AddPart(TEXT("AxePommel"), Sphere, FVector(0.f, 0.f, -12.f), FRotator::ZeroRotator, FVector(0.05f), Iron, false);
	AddPart(TEXT("AxeCollar"), Cylinder, FVector(0.f, 0.f, 48.f), FRotator::ZeroRotator, FVector(0.045f, 0.045f, 0.14f), Iron, false);

	// Голова: щека, бородатое полукруглое лезвие, обух.
	AddPart(TEXT("AxeCheek"), Cube, FVector(7.f, 0.f, 50.f), FRotator::ZeroRotator, FVector(0.12f, 0.02f, 0.08f), Iron, false);
	AddPart(TEXT("AxeBit"), Cylinder, FVector(15.f, 0.f, 48.f), Flat, FVector(0.2f, 0.2f, 0.012f), Steel, false);
	AddPart(TEXT("AxeEdge"), Cylinder, FVector(16.f, 0.f, 48.f), Flat, FVector(0.2f, 0.2f, 0.006f), FLinearColor(0.8f, 0.82f, 0.85f), false);
	AddPart(TEXT("AxePoll"), Cube, FVector(-3.5f, 0.f, 50.f), FRotator::ZeroRotator, FVector(0.05f, 0.035f, 0.06f), Iron, false);

	// Светящиеся руны на обеих сторонах щеки и на рукояти.
	for (const float Side : { 1.f, -1.f })
	{
		AddPart(Side > 0.f ? TEXT("AxeRuneA") : TEXT("AxeRuneC"), Cube, FVector(6.f, 1.1f * Side, 50.f), FRotator::ZeroRotator, FVector(0.008f, 0.004f, 0.06f), Rune, true);
		AddPart(Side > 0.f ? TEXT("AxeRuneB") : TEXT("AxeRuneD"), Cube, FVector(10.f, 1.1f * Side, 50.f), FRotator(45.f, 0.f, 0.f), FVector(0.03f, 0.004f, 0.03f), Rune, true);
	}
	AddPart(TEXT("AxeRuneHandle"), Cube, FVector(1.7f, 0.f, 30.f), FRotator::ZeroRotator, FVector(0.006f, 0.01f, 0.08f), Rune, true);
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

		BlockAction = NewObject<UInputAction>(this, TEXT("IA_MeleeBlock"));
		BlockAction->ValueType = EInputActionValueType::Boolean;
		MappingContext->MapKey(BlockAction, EKeys::RightMouseButton);
		MappingContext->MapKey(BlockAction, EKeys::Gamepad_LeftTrigger);
	}
	Input->BindActionInstanceLambda(AttackAction, ETriggerEvent::Started, [this](const FInputActionInstance&) { Attack(); });
	Input->BindActionInstanceLambda(BlockAction, ETriggerEvent::Started, [this](const FInputActionInstance&) { StartBlock(); });
	Input->BindActionInstanceLambda(BlockAction, ETriggerEvent::Completed, [this](const FInputActionInstance&) { StopBlock(); });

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

	if (bBlocking)
	{
		return; // из блока не бьём: отпусти ПКМ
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

	const bool bHaveAxeAnim = AttackAnimations.Num() > 0 && MeleeAnimExists(AttackAnimations[Index % AttackAnimations.Num()]);
	const TSoftObjectPtr<UAnimSequenceBase> Anim = bHaveAxeAnim
		? AttackAnimations[Index % AttackAnimations.Num()]
		: TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(UnarmedAttacks[Index % 3]));
	PlayAnim(Anim, AttackDuration);
}

void UArleonMeleeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bBlocking)
	{
		ACharacter* Character = Cast<ACharacter>(GetOwner());
		if (Character && Character->GetController())
		{
			const FRotator Target(0.f, Character->GetController()->GetControlRotation().Yaw, 0.f);
			Character->SetActorRotation(FMath::RInterpTo(Character->GetActorRotation(), Target, DeltaTime, 12.f));
		}
		if (BlockReactionRemaining > 0.f)
		{
			BlockReactionRemaining -= DeltaTime;
			if (BlockReactionRemaining <= 0.f)
			{
				PlayAnim(BlockIdleAnimation, 0.f, 1000); // обратно в позу блока
			}
		}
	}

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

// ---------------------------------------------------------------------------
// Анимации

bool UArleonMeleeComponent::PlayAnim(const TSoftObjectPtr<UAnimSequenceBase>& Animation, float Duration, int32 LoopCount) const
{
	if (!MeleeAnimExists(Animation))
	{
		return false;
	}
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UAnimInstance* AnimInstance = Character ? Character->GetMesh()->GetAnimInstance() : nullptr;
	UAnimSequenceBase* Anim = Animation.LoadSynchronous();
	if (!AnimInstance || !Anim)
	{
		return false;
	}
	const float Rate = Duration > 0.f ? FMath::Clamp(Anim->GetPlayLength() / Duration, 0.5f, 3.f) : 1.f;
	AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, AnimationSlotName, 0.1f, 0.15f, Rate, LoopCount);
	return true;
}

void UArleonMeleeComponent::StopAnim(float BlendOut) const
{
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance())
		{
			AnimInstance->StopSlotAnimation(BlendOut, AnimationSlotName);
		}
	}
}

// ---------------------------------------------------------------------------
// Блок

void UArleonMeleeComponent::StartBlock()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || bBlocking)
	{
		return;
	}
	if (const UGlyphCastComponent* GlyphCast = Character->FindComponentByClass<UGlyphCastComponent>())
	{
		if (GlyphCast->GetState() != EGlyphCastState::Idle)
		{
			return;
		}
	}
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	if (!Move->IsMovingOnGround())
	{
		return;
	}

	CancelAttack();
	bBlocking = true;
	BlockStartTime = GetWorld()->GetTimeSeconds();
	BlockReactionRemaining = 0.f;

	// В блоке герой стоит лицом туда, куда смотрит камера, и ходит боком.
	bSavedOrientToMovement = Move->bOrientRotationToMovement;
	Move->bOrientRotationToMovement = false;

	PlayAnim(BlockIdleAnimation, 0.f, 1000);
}

void UArleonMeleeComponent::StopBlock()
{
	if (!bBlocking)
	{
		return;
	}
	bBlocking = false;
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Character->GetCharacterMovement()->bOrientRotationToMovement = bSavedOrientToMovement;
	}
	StopAnim(0.2f);
}

bool UArleonMeleeComponent::TryBlockHit(AActor* Attacker, float& InOutDamage)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!bBlocking || !Character || !Attacker)
	{
		return false;
	}

	// Удар сзади или сбоку блок не держит.
	const FVector ToAttacker = (Attacker->GetActorLocation() - Character->GetActorLocation()).GetSafeNormal2D();
	if (FVector::DotProduct(Character->GetActorForwardVector(), ToAttacker) < FMath::Cos(FMath::DegreesToRadians(BlockHalfAngle)))
	{
		return false;
	}

	const bool bParry = GetWorld()->GetTimeSeconds() - BlockStartTime <= ParryWindow;
	if (bParry)
	{
		InOutDamage = 0.f;
		// Враг отлетает и теряет удар.
		if (ACharacter* AttackerCharacter = Cast<ACharacter>(Attacker))
		{
			if (UAnimInstance* AttackerAnim = AttackerCharacter->GetMesh()->GetAnimInstance())
			{
				AttackerAnim->Montage_Stop(0.1f);
			}
			AttackerCharacter->LaunchCharacter(ToAttacker * ParryKnockback + FVector(0.f, 0.f, 200.f), true, true);
		}
		PlayAnim(ParryAnimation, 0.45f);
	}
	else
	{
		InOutDamage *= BlockDamageFraction;
		Character->LaunchCharacter(-ToAttacker * BlockPushback, true, false);
		PlayAnim(BlockHitAnimation, 0.4f);
	}
	BlockReactionRemaining = bParry ? 0.45f : 0.4f;

	OnBlocked.Broadcast(Attacker, bParry);
	return true;
}
