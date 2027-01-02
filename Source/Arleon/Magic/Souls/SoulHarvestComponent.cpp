// Arleon — сбор и отпускание душ.

#include "SoulHarvestComponent.h"
#include "SoulActor.h"
#include "SoulPlant.h"
#include "KarmaSubsystem.h"
#include "../GlyphCastComponent.h"
#include "../SoulAttributeSet.h"
#include "Arleon.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"

USoulHarvestComponent::USoulHarvestComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	// Из бесплатного набора Quaternius (CC0), перенесены на Manny.
	HarvestAnimation = TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Animations/Arleon/A_SoulHarvest.A_SoulHarvest")));
	ReleaseAnimation = TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Animations/Arleon/A_SoulRelease.A_SoulRelease")));
}

// ---------------------------------------------------------------------------
// Ввод: F и V с удержанием

void USoulHarvestComponent::SetupInput(UEnhancedInputComponent* Input, APlayerController* PlayerController)
{
	if (!Input)
	{
		return;
	}

	if (!MappingContext)
	{
		MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Souls"));

		HarvestAction = NewObject<UInputAction>(this, TEXT("IA_HarvestSoul"));
		HarvestAction->ValueType = EInputActionValueType::Boolean;
		MappingContext->MapKey(HarvestAction, EKeys::F);
		MappingContext->MapKey(HarvestAction, EKeys::Gamepad_FaceButton_Left); // X

		ReleaseAction = NewObject<UInputAction>(this, TEXT("IA_ReleaseSoul"));
		ReleaseAction->ValueType = EInputActionValueType::Boolean;
		MappingContext->MapKey(ReleaseAction, EKeys::V);
		MappingContext->MapKey(ReleaseAction, EKeys::Gamepad_FaceButton_Top); // Y
	}

	Input->BindActionInstanceLambda(HarvestAction, ETriggerEvent::Started, [this](const FInputActionInstance&) { BeginHold(EHold::Harvest); });
	Input->BindActionInstanceLambda(HarvestAction, ETriggerEvent::Completed, [this](const FInputActionInstance&) { EndHold(EHold::Harvest); });
	Input->BindActionInstanceLambda(ReleaseAction, ETriggerEvent::Started, [this](const FInputActionInstance&) { BeginHold(EHold::Release); });
	Input->BindActionInstanceLambda(ReleaseAction, ETriggerEvent::Completed, [this](const FInputActionInstance&) { EndHold(EHold::Release); });

	if (PlayerController)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(MappingContext, 10);
		}
	}
}

bool USoulHarvestComponent::CanInteract() const
{
	const UGlyphCastComponent* GlyphCast = GetOwner() ? GetOwner()->FindComponentByClass<UGlyphCastComponent>() : nullptr;
	return !GlyphCast || GlyphCast->GetState() == EGlyphCastState::Idle;
}

void USoulHarvestComponent::BeginHold(EHold Kind)
{
	if (Hold != EHold::None || !CanInteract())
	{
		return;
	}

	ASoulActor* Soul = FindNearestSoul();
	HoldTree = nullptr;

	if (Kind == EHold::Release)
	{
		if (!Soul)
		{
			return;
		}
		HoldSoul = Soul;
		HoldRequired = SoulHoldTime;
	}
	else if (Soul)
	{
		if (GetSouls() >= GetMaxSouls())
		{
			UE_LOG(LogArleon, Log, TEXT("Фляга полна"));
			return;
		}
		HoldSoul = Soul;
		HoldRequired = SoulHoldTime;
	}
	else if (ASoulPlant* Tree = FindNearestTree())
	{
		// У ствола дерева: дольше, зато 6 душ.
		HoldSoul = nullptr;
		HoldTree = Tree;
		HoldRequired = TreeHoldTime;
	}
	else
	{
		// Рядом нет души существа: волна сбора с растений, если они есть.
		bool bAnyPlant = false;
		const FVector Center = GetOwner()->GetActorLocation();
		for (TActorIterator<ASoulPlant> It(GetWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsTree() && FVector::Dist2D(It->GetActorLocation(), Center) <= PlantWaveRadius)
			{
				bAnyPlant = true;
				break;
			}
		}
		if (!bAnyPlant)
		{
			return;
		}
		HoldSoul = nullptr;
		HoldTree = nullptr;
		HoldRequired = PlantHoldTime;
	}

	Hold = Kind;
	HoldElapsed = 0.f;
	bHoldIsSoul = HoldSoul.IsValid();
	PlayAnimation(Kind == EHold::Harvest ? HarvestAnimation : ReleaseAnimation, HoldRequired);
}

void USoulHarvestComponent::EndHold(EHold Kind)
{
	if (Hold == Kind)
	{
		Hold = EHold::None; // отпустил клавишу раньше времени
		HoldSoul = nullptr;
		HoldTree = nullptr;
	}
}

void USoulHarvestComponent::NotifyOwnerHit()
{
	if (Hold != EHold::None)
	{
		UE_LOG(LogArleon, Log, TEXT("Удар прервал сбор души"));
		Hold = EHold::None;
		HoldSoul = nullptr;
		HoldTree = nullptr;
	}
}

// ---------------------------------------------------------------------------

void USoulHarvestComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (Hold != EHold::None)
	{
		// Душа ушла или герой отошёл — сбор срывается.
		if (bHoldIsSoul)
		{
			const ASoulActor* Soul = HoldSoul.Get();
			if (!Soul || !Soul->IsAvailable() || FVector::Dist(Soul->GetActorLocation(), GetOwner()->GetActorLocation()) > SoulReach * 1.3f)
			{
				Hold = EHold::None;
				HoldSoul = nullptr;
			}
		}

		if (Hold != EHold::None)
		{
			HoldElapsed += DeltaTime;
			if (HoldElapsed >= HoldRequired)
			{
				const EHold Done = Hold;
				Hold = EHold::None;
				if (Done == EHold::Harvest)
				{
					CompleteHarvest();
				}
				else
				{
					CompleteRelease();
				}
				HoldSoul = nullptr;
			}
		}
	}

	if (bShowDebugHUD)
	{
		DrawDebugHUD();
	}
}

void USoulHarvestComponent::CompleteHarvest()
{
	UKarmaSubsystem* Karma = UKarmaSubsystem::Get(this);

	if (bHoldIsSoul)
	{
		ASoulActor* Soul = HoldSoul.Get();
		if (!Soul)
		{
			return;
		}
		// Забранная душа не попадёт в Театр Душ и не переродится.
		AddSouls(Soul->SoulValue);
		if (Karma)
		{
			Karma->AddKarma(-Soul->KarmaCost, FString::Printf(TEXT("забрал душу: %s"), *Soul->SourceName.ToString()));
		}
		Soul->Absorb(GetOwner());
		OnSoulHarvested.Broadcast(Soul->SoulValue, -Soul->KarmaCost);
		return;
	}

	if (ASoulPlant* Tree = HoldTree.Get())
	{
		const int32 Souls = Tree->Harvest();
		HoldTree = nullptr;
		AddSouls(Souls);
		if (Tree->bCultivated)
		{
			if (Karma)
			{
				Karma->AddKarma(-CultivatedKarmaCost * 3.f, TEXT("засушил дерево в саду"));
			}
		}
		UE_LOG(LogArleon, Log, TEXT("Дерево: +%d душ"), Souls);
		OnSoulHarvested.Broadcast(Souls, Tree->bCultivated ? -CultivatedKarmaCost * 3.f : 0.f);
		return;
	}

	HarvestPlants();
}

ASoulPlant* USoulHarvestComponent::FindNearestTree() const
{
	ASoulPlant* Best = nullptr;
	float BestDist = TreeReach;
	const FVector Location = GetOwner()->GetActorLocation();
	for (TActorIterator<ASoulPlant> It(GetWorld()); It; ++It)
	{
		if (!It->IsTree() || !It->IsAlive())
		{
			continue;
		}
		const float Dist = FVector::Dist2D(It->GetActorLocation(), Location);
		if (Dist <= BestDist)
		{
			BestDist = Dist;
			Best = *It;
		}
	}
	return Best;
}

int32 USoulHarvestComponent::HarvestPlants()
{
	const FVector Center = GetOwner()->GetActorLocation();
	int32 Total = 0;
	int32 Cultivated = 0;

	for (TActorIterator<ASoulPlant> It(GetWorld()); It; ++It)
	{
		if (It->IsAlive() && !It->IsTree() && FVector::Dist2D(It->GetActorLocation(), Center) <= PlantWaveRadius)
		{
			if (It->bCultivated)
			{
				++Cultivated;
			}
			Total += It->Harvest();
		}
	}

	AddSouls(Total);
	const float KarmaDelta = -CultivatedKarmaCost * Cultivated;
	if (Cultivated > 0)
	{
		if (UKarmaSubsystem* Karma = UKarmaSubsystem::Get(this))
		{
			Karma->AddKarma(KarmaDelta, TEXT("собрал души с засеянного поля"));
		}
	}

	// Волна сбора, пока без Niagara.
	DrawDebugCircle(GetWorld(), Center - FVector(0.f, 0.f, 85.f), PlantWaveRadius, 64, FColor(120, 200, 255), false, 0.8f, 0, 3.f,
		FVector::ForwardVector, FVector::RightVector, false);

	UE_LOG(LogArleon, Log, TEXT("Волна сбора: +%d душ"), Total);
	OnSoulHarvested.Broadcast(Total, KarmaDelta);
	return Total;
}

void USoulHarvestComponent::CompleteRelease()
{
	ASoulActor* Soul = HoldSoul.Get();
	if (!Soul)
	{
		return;
	}
	// Отпущенная душа уходит в Театр Душ: карма растёт на столько же, на сколько упала бы.
	if (UKarmaSubsystem* Karma = UKarmaSubsystem::Get(this))
	{
		Karma->AddKarma(Soul->KarmaCost, FString::Printf(TEXT("отпустил душу: %s"), *Soul->SourceName.ToString()));
	}
	Soul->Release();
	OnSoulReleased.Broadcast(Soul->KarmaCost);
}

// ---------------------------------------------------------------------------

ASoulActor* USoulHarvestComponent::FindNearestSoul() const
{
	ASoulActor* Best = nullptr;
	float BestDist = SoulReach;
	const FVector Location = GetOwner()->GetActorLocation();
	for (TActorIterator<ASoulActor> It(GetWorld()); It; ++It)
	{
		if (!It->IsAvailable())
		{
			continue;
		}
		const float Dist = FVector::Dist(It->GetActorLocation(), Location);
		if (Dist <= BestDist)
		{
			BestDist = Dist;
			Best = *It;
		}
	}
	return Best;
}

float USoulHarvestComponent::GetHarvestProgress() const
{
	return Hold == EHold::Harvest ? FMath::Clamp(HoldElapsed / FMath::Max(HoldRequired, KINDA_SMALL_NUMBER), 0.f, 1.f) : -1.f;
}

float USoulHarvestComponent::GetReleaseProgress() const
{
	return Hold == EHold::Release ? FMath::Clamp(HoldElapsed / FMath::Max(HoldRequired, KINDA_SMALL_NUMBER), 0.f, 1.f) : -1.f;
}

void USoulHarvestComponent::AddSouls(int32 Amount) const
{
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
	{
		const float Current = ASC->GetNumericAttributeBase(USoulAttributeSet::GetSoulsAttribute());
		ASC->SetNumericAttributeBase(USoulAttributeSet::GetSoulsAttribute(), FMath::Min(Current + Amount, GetMaxSouls()));
	}
}

float USoulHarvestComponent::GetSouls() const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	return ASC ? ASC->GetNumericAttribute(USoulAttributeSet::GetSoulsAttribute()) : 0.f;
}

float USoulHarvestComponent::GetMaxSouls() const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	return ASC ? ASC->GetNumericAttribute(USoulAttributeSet::GetMaxSoulsAttribute()) : 100.f;
}

void USoulHarvestComponent::PlayAnimation(const TSoftObjectPtr<UAnimSequenceBase>& Animation, float Duration) const
{
	if (Animation.IsNull())
	{
		return;
	}
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UAnimInstance* AnimInstance = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (UAnimSequenceBase* Anim = Animation.LoadSynchronous())
	{
		if (AnimInstance)
		{
			// Ускоряем, чтобы движение уложилось во время удержания, но не быстрее ×3.
			const float Rate = Duration > 0.f ? FMath::Clamp(Anim->GetPlayLength() / Duration, 1.f, 3.f) : 1.f;
			AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, AnimationSlotName, 0.1f, 0.2f, Rate);
		}
	}
}

void USoulHarvestComponent::SpawnTestPlants(int32 Count, float Radius, bool bCultivated)
{
	const FVector Center = GetOwner()->GetActorLocation();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (int32 i = 0; i < Count; ++i)
	{
		const float Angle = 2.f * PI * i / FMath::Max(Count, 1);
		const FVector Offset(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);

		// Ставим на землю: луч вниз.
		FHitResult Hit;
		const FVector Start = Center + Offset + FVector(0.f, 0.f, 200.f);
		const FVector End = Start - FVector(0.f, 0.f, 1000.f);
		FCollisionQueryParams Query(SCENE_QUERY_STAT(SpawnPlant), false, GetOwner());
		const FVector Ground = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Query) ? Hit.ImpactPoint : Center + Offset - FVector(0.f, 0.f, 90.f);

		if (ASoulPlant* Plant = GetWorld()->SpawnActor<ASoulPlant>(ASoulPlant::StaticClass(), Ground, FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Params))
		{
			Plant->bCultivated = bCultivated;
			Plant->SoulValue = FMath::RandRange(1, 2);
		}
	}
}

void USoulHarvestComponent::DrawDebugHUD() const
{
	if (!GEngine)
	{
		return;
	}

	const UKarmaSubsystem* Karma = UKarmaSubsystem::Get(this);
	FString Line = FString::Printf(TEXT("Карма: %+.0f"), Karma ? Karma->GetKarma() : 0.f);

	if (Hold != EHold::None)
	{
		const float Progress = FMath::Clamp(HoldElapsed / FMath::Max(HoldRequired, KINDA_SMALL_NUMBER), 0.f, 1.f);
		const int32 Filled = FMath::RoundToInt(Progress * 10.f);
		Line += FString::Printf(TEXT("   %s [%s%s]"), Hold == EHold::Harvest ? TEXT("Сбор") : TEXT("Отпускание"),
			*FString::ChrN(Filled, TEXT('#')), *FString::ChrN(10 - Filled, TEXT('.')));
	}
	else if (!FindNearestSoul() && FindNearestTree())
	{
		Line += TEXT("\nДерево: [F] удерживать 1,5 с — 6 душ, дерево засохнет");
	}
	else if (const ASoulActor* Soul = FindNearestSoul())
	{
		Line += FString::Printf(TEXT("\n%s: душа (%d), уйдёт через %.0f с.  [F] забрать (карма -%.0f)   [V] отпустить (карма +%.0f)"),
			*Soul->SourceName.ToString(), Soul->SoulValue, Soul->GetTimeLeft(), Soul->KarmaCost, Soul->KarmaCost);
	}

	GEngine->AddOnScreenDebugMessage(static_cast<uint64>(reinterpret_cast<UPTRINT>(this)), 0.f, FColor(255, 230, 160), Line);
}
