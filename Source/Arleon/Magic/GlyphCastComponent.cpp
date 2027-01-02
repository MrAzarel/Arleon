// Arleon — начертание рун: ввод, замедление времени, проверка по книге, жест, слом и срыв.

#include "GlyphCastComponent.h"
#include "SoulAttributeSet.h"
#include "Spells/SoulSpellAbility.h"
#include "Arleon.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Camera/CameraComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"

UGlyphCastComponent::UGlyphCastComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	// Временные жесты из бесплатных наборов Quaternius (CC0), перенесены на Manny.
	GestureAnimations.Add(TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Animations/Arleon/A_Gesture_01.A_Gesture_01"))));
	GestureAnimations.Add(TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Animations/Arleon/A_Gesture_03.A_Gesture_03"))));
	GestureAnimations.Add(TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Animations/Arleon/A_Gesture_02.A_Gesture_02"))));
	BrokenAnimation = TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Animations/Arleon/A_SpellBroken.A_SpellBroken")));
}

void UGlyphCastComponent::BeginPlay()
{
	Super::BeginPlay();
	BuildBook();

	if (CameraBoom)
	{
		CameraBoom->TargetArmLength = DefaultArmLength;
	}
}

void UGlyphCastComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (State == EGlyphCastState::Inputting)
	{
		RestoreTime();
	}
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------
// Книга заклинаний

void UGlyphCastComponent::BuildBook()
{
	Book.Reset();

	if (SpellBook)
	{
		SpellBook->ForeachRow<FSoulSpellRow>(TEXT("GlyphCastComponent"), [this](const FName& Key, const FSoulSpellRow& Row)
		{
			FSpellEntry Entry;
			Entry.DisplayName = Row.DisplayName;
			Entry.Description = Row.Description;
			Entry.Ability = Row.Ability;
			Entry.Cost = Row.SoulCost > 0 ? Row.SoulCost : ArleonGlyphs::DefaultCostForLength(ArleonGlyphs::KeyLength(Key));
			Book.Add(Key, Entry);
		});
		return;
	}

	// Встроенная книга, пока в редакторе не создана Data Table. Числа — из дизайн-документа.
	auto Add = [this](const TCHAR* Key, const TCHAR* Name, TSubclassOf<UGameplayAbility> Ability, const TCHAR* Description)
	{
		FSpellEntry Entry;
		Entry.DisplayName = FText::FromString(Name);
		Entry.Description = FText::FromString(Description);
		Entry.Ability = Ability;
		Entry.Cost = ArleonGlyphs::DefaultCostForLength(ArleonGlyphs::KeyLength(FName(Key)));
		Book.Add(FName(Key), Entry);
	};
	Add(TEXT("1"),     TEXT("Искра души"),    USpell_SoulSpark::StaticClass(),
		TEXT("Сгусток душевной энергии летит туда, куда смотрит камера. 20 урона первой цели."));
	Add(TEXT("2"),     TEXT("Толчок"),        USpell_Push::StaticClass(),
		TEXT("Волна силы перед героем: конус 4 м, слабый урон, врагов отбрасывает."));
	Add(TEXT("1-2"),   TEXT("Копьё души"),    USpell_SoulSpear::StaticClass(),
		TEXT("Пробивающий снаряд: 45 урона всем врагам на линии до первой стены."));
	Add(TEXT("2-1"),   TEXT("Ударная волна"), USpell_ShockWave::StaticClass(),
		TEXT("Кольцо 5 м вокруг героя: урон и отбрасывание всех, кто рядом."));
	Add(TEXT("3-2"),   TEXT("Вихрь"),         USpell_Whirlwind::StaticClass(),
		TEXT("Вихрь подбрасывает героя на 4 м вверх и отталкивает врагов рядом. Подходит, чтобы запрыгнуть на высокий уступ."));
	Add(TEXT("3-1"),   TEXT("Рывок"),         USpell_AirDash::StaticClass(),
		TEXT("Бросок по ветру на 8 м: туда, куда держишь движение, иначе — куда смотрит камера. Работает в прыжке и в Полёте."));
	Add(TEXT("3-3-2"), TEXT("Полёт"),         USpell_Flight::StaticClass(),
		TEXT("2 секунды парения: герой не падает и летит туда, куда ведёшь. Пробел — немного вверх. Повторный каст в полёте добавляет ещё 2 секунды, Рывок в полёте тоже работает."));
	Add(TEXT("2-3-1"), TEXT("Притяжение"),    USpell_Pull::StaticClass(),
		TEXT("Нить воздуха по прицелу до 20 м. Врага тянет к герою, а если попасть в стену или уступ, герой сам летит к этой точке."));
}

void UGlyphCastComponent::GetSpellList(TArray<FSoulSpellInfo>& OutSpells) const
{
	OutSpells.Reset();
	for (const TPair<FName, FSpellEntry>& Pair : Book)
	{
		FSoulSpellInfo Info;
		Info.Key = Pair.Key;
		Info.DisplayName = Pair.Value.DisplayName;
		Info.Description = Pair.Value.Description;
		Info.Cost = Pair.Value.Cost;
		Info.bAvailable = true;
		for (const EGlyph Glyph : ArleonGlyphs::ParseSpellKey(Pair.Key))
		{
			Info.bAvailable &= UnlockedGlyphs.Contains(Glyph);
		}
		OutSpells.Add(Info);
	}
	// Сначала короткие связки, внутри — по ключу.
	OutSpells.StableSort([](const FSoulSpellInfo& A, const FSoulSpellInfo& B)
	{
		const int32 LenA = ArleonGlyphs::KeyLength(A.Key);
		const int32 LenB = ArleonGlyphs::KeyLength(B.Key);
		return LenA != LenB ? LenA < LenB : A.Key.ToString() < B.Key.ToString();
	});
}

const UGlyphCastComponent::FSpellEntry* UGlyphCastComponent::FindSpell(FName Key) const
{
	return Book.Find(Key);
}

FString UGlyphCastComponent::GetFavoriteSpellLabel(int32 SlotIndex) const
{
	if (!FavoriteSpells.IsValidIndex(SlotIndex) || FavoriteSpells[SlotIndex].IsNone())
	{
		return FString();
	}
	const FSpellEntry* Entry = FindSpell(FavoriteSpells[SlotIndex]);
	return Entry ? Entry->DisplayName.ToString() : FavoriteSpells[SlotIndex].ToString();
}

int32 UGlyphCastComponent::GetSpellCost(FName SpellKey) const
{
	const FSpellEntry* Entry = FindSpell(SpellKey);
	return Entry ? Entry->Cost : -1;
}

void UGlyphCastComponent::GrantSpellAbilities(UAbilitySystemComponent* ASC)
{
	if (!ASC)
	{
		return;
	}
	if (Book.IsEmpty())
	{
		BuildBook();
	}

	TSet<UClass*> Granted;
	for (const TPair<FName, FSpellEntry>& Pair : Book)
	{
		UClass* AbilityClass = Pair.Value.Ability.Get();
		if (AbilityClass && !Granted.Contains(AbilityClass) && !ASC->FindAbilitySpecFromClass(AbilityClass))
		{
			ASC->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1));
			Granted.Add(AbilityClass);
		}
	}
}

// ---------------------------------------------------------------------------
// Ввод

void UGlyphCastComponent::SetupInput(UEnhancedInputComponent* Input, APlayerController* PlayerController)
{
	if (!Input)
	{
		return;
	}

	auto MakeAction = [this](const TCHAR* Name)
	{
		UInputAction* Action = NewObject<UInputAction>(this, FName(Name));
		Action->ValueType = EInputActionValueType::Boolean;
		return Action;
	};

	if (!GlyphMappingContext)
	{
		GlyphMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Glyphs"));

		ToggleAction = MakeAction(TEXT("IA_GlyphToggle"));
		GlyphMappingContext->MapKey(ToggleAction, EKeys::G);
		GlyphMappingContext->MapKey(ToggleAction, EKeys::Gamepad_LeftThumbstick); // L3, временно

		const FKey GlyphKeys[6] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six };
		for (int32 i = 0; i < 6; ++i)
		{
			UInputAction* Action = MakeAction(*FString::Printf(TEXT("IA_Glyph%d"), i + 1));
			GlyphMappingContext->MapKey(Action, GlyphKeys[i]);
			GlyphActions.Add(Action);
		}

		const FKey FavoriteKeys[3] = { EKeys::Q, EKeys::E, EKeys::R };
		for (int32 i = 0; i < 3; ++i)
		{
			UInputAction* Action = MakeAction(*FString::Printf(TEXT("IA_Favorite%d"), i + 1));
			GlyphMappingContext->MapKey(Action, FavoriteKeys[i]);
			FavoriteActions.Add(Action);
		}
	}

	Input->BindActionInstanceLambda(ToggleAction, ETriggerEvent::Started, [this](const FInputActionInstance&)
	{
		ToggleInput();
	});

	for (int32 i = 0; i < GlyphActions.Num(); ++i)
	{
		const EGlyph Glyph = static_cast<EGlyph>(i + 1);
		Input->BindActionInstanceLambda(GlyphActions[i], ETriggerEvent::Started, [this, Glyph](const FInputActionInstance&)
		{
			AddGlyph(Glyph);
		});
	}

	for (int32 i = 0; i < FavoriteActions.Num(); ++i)
	{
		Input->BindActionInstanceLambda(FavoriteActions[i], ETriggerEvent::Started, [this, i](const FInputActionInstance&)
		{
			CastFavorite(i);
		});
	}

	if (PlayerController)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(GlyphMappingContext, 10);
		}
	}
}

void UGlyphCastComponent::ToggleInput()
{
	if (State == EGlyphCastState::Idle)
	{
		BeginInput();
	}
	else if (State == EGlyphCastState::Inputting)
	{
		FinishInput();
	}
}

void UGlyphCastComponent::AddGlyph(EGlyph Glyph)
{
	if (State != EGlyphCastState::Inputting)
	{
		return;
	}

	if (!IsGlyphUnlocked(Glyph))
	{
		UE_LOG(LogArleon, Log, TEXT("Руна %d ещё не открыта"), static_cast<int32>(Glyph));
		return;
	}

	if (Sequence.Num() >= MaxSequenceLength)
	{
		// Пятая руна — такой связки точно нет.
		Sequence.Add(Glyph);
		BreakSpell();
		return;
	}

	Sequence.Add(Glyph);
	OnGlyphAdded.Broadcast(Glyph, Sequence.Num() - 1);
}

void UGlyphCastComponent::CastFavorite(int32 SlotIndex)
{
	if (State != EGlyphCastState::Idle || GetWorld()->GetRealTimeSeconds() < CooldownEndRealTime)
	{
		return;
	}
	if (SlotIndex < 0 || SlotIndex >= UnlockedFavoriteSlots || !FavoriteSpells.IsValidIndex(SlotIndex))
	{
		return; // слот ещё не открыт
	}

	const FName Key = FavoriteSpells[SlotIndex];
	if (Key.IsNone())
	{
		return; // пустой слот: назначь заклинание в книге (B)
	}
	const FSpellEntry* Entry = FindSpell(Key);
	if (!Entry)
	{
		UE_LOG(LogArleon, Warning, TEXT("В слоте избранного %d лежит неизвестное заклинание '%s'"), SlotIndex, *Key.ToString());
		return;
	}
	if (GetSouls() < Entry->Cost)
	{
		UE_LOG(LogArleon, Log, TEXT("Не хватает душ на '%s'"), *Key.ToString());
		return;
	}

	Sequence.Reset();
	StartGesture(Key, FavoriteGestureTimePerGlyph);
}

void UGlyphCastComponent::CancelInput()
{
	if (State != EGlyphCastState::Inputting)
	{
		return;
	}
	RestoreTime();
	Sequence.Reset();
	CooldownEndRealTime = GetWorld()->GetRealTimeSeconds() + 0.3;
	SetState(EGlyphCastState::Idle);
}

void UGlyphCastComponent::SetFavoriteSpell(int32 SlotIndex, FName SpellKey)
{
	if (SlotIndex < 0 || SlotIndex > 2)
	{
		return;
	}
	if (FavoriteSpells.Num() <= SlotIndex)
	{
		FavoriteSpells.SetNum(SlotIndex + 1);
	}
	FavoriteSpells[SlotIndex] = SpellKey;
}

void UGlyphCastComponent::NotifyCasterHit()
{
	if (State == EGlyphCastState::Gesturing)
	{
		// Срыв: сгорает половина цены.
		const FSpellEntry* Entry = FindSpell(PendingSpell);
		const int32 Burned = Entry ? FMath::RoundToInt(Entry->Cost * InterruptBurnFraction) : 0;
		SpendSouls(Burned);
		OnSpellInterrupted.Broadcast(PendingSpell, Burned);
		UE_LOG(LogArleon, Log, TEXT("Срыв '%s': сгорело %d душ"), *PendingSpell.ToString(), Burned);

		PendingSpell = NAME_None;
		Sequence.Reset();
		GestureSequence.Reset();
		CooldownEndRealTime = GetWorld()->GetRealTimeSeconds() + ReinputCooldown;
		SetState(EGlyphCastState::Idle);
	}
	else if (State == EGlyphCastState::Inputting)
	{
		BreakSpell();
	}
}

// ---------------------------------------------------------------------------
// Фазы

void UGlyphCastComponent::BeginInput()
{
	if (GetWorld()->GetRealTimeSeconds() < CooldownEndRealTime)
	{
		return;
	}

	Sequence.Reset();
	PendingSpell = NAME_None;
	InputStartRealTime = GetWorld()->GetRealTimeSeconds();
	UGameplayStatics::SetGlobalTimeDilation(this, InputTimeDilation);
	SetState(EGlyphCastState::Inputting);
}

void UGlyphCastComponent::FinishInput()
{
	if (Sequence.IsEmpty())
	{
		// Пустой ввод — просто отмена, без слома.
		RestoreTime();
		CooldownEndRealTime = GetWorld()->GetRealTimeSeconds() + 0.3;
		SetState(EGlyphCastState::Idle);
		return;
	}

	const FName Key = ArleonGlyphs::MakeSpellKey(Sequence);
	const FSpellEntry* Entry = FindSpell(Key);
	if (!Entry || GetSouls() < Entry->Cost)
	{
		BreakSpell();
		return;
	}

	RestoreTime();
	StartGesture(Key, GestureTimePerGlyph);
}

void UGlyphCastComponent::StartGesture(FName Key, float TimePerGlyph)
{
	PendingSpell = Key;
	GestureSequence = ArleonGlyphs::ParseSpellKey(Key);
	ActiveTimePerGlyph = TimePerGlyph;
	GestureElapsed = 0.f;
	GestureIndex = INDEX_NONE;
	PhaseTimeRemaining = TimePerGlyph * GestureSequence.Num();
	SetState(EGlyphCastState::Gesturing);
	OnGestureStarted.Broadcast(Key, PhaseTimeRemaining);
	UpdateGesture(0.f); // сразу показать первую руну
}

void UGlyphCastComponent::UpdateGesture(float DeltaTime)
{
	GestureElapsed += DeltaTime;
	const int32 NewIndex = FMath::Min(FMath::FloorToInt(GestureElapsed / FMath::Max(ActiveTimePerGlyph, KINDA_SMALL_NUMBER)), GestureSequence.Num() - 1);
	if (NewIndex != GestureIndex && GestureSequence.IsValidIndex(NewIndex))
	{
		GestureIndex = NewIndex;
		OnGestureGlyph.Broadcast(GestureIndex, GestureSequence[GestureIndex]);

		if (GestureAnimations.Num() > 0)
		{
			PlayOwnerAnimation(GestureAnimations[GestureIndex % GestureAnimations.Num()], ActiveTimePerGlyph);
		}
	}
}

void UGlyphCastComponent::PlayOwnerAnimation(const TSoftObjectPtr<UAnimSequenceBase>& Animation, float Duration) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UAnimInstance* AnimInstance = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	UAnimSequenceBase* AnimSequence = Animation.LoadSynchronous();
	if (!AnimInstance || !AnimSequence)
	{
		return;
	}

	// Ускоряем анимацию, чтобы она уложилась во время жеста, но не быстрее ×3.
	const float Length = AnimSequence->GetPlayLength();
	const float Rate = Duration > 0.f ? FMath::Clamp(Length / Duration, 1.f, 3.f) : 1.f;
	AnimInstance->PlaySlotAnimationAsDynamicMontage(AnimSequence, GestureSlotName, 0.08f, 0.15f, Rate);
}

void UGlyphCastComponent::ReleaseSpell()
{
	const FName Key = PendingSpell;
	PendingSpell = NAME_None;
	Sequence.Reset();
	GestureSequence.Reset();
	CooldownEndRealTime = GetWorld()->GetRealTimeSeconds() + ReinputCooldown;
	SetState(EGlyphCastState::Idle);

	const FSpellEntry* Entry = FindSpell(Key);
	UAbilitySystemComponent* ASC = GetASC();
	if (!Entry || !ASC || !Entry->Ability)
	{
		return;
	}

	if (ASC->TryActivateAbilityByClass(Entry->Ability))
	{
		SpendSouls(Entry->Cost);
		OnSpellReleased.Broadcast(Key);
		UE_LOG(LogArleon, Log, TEXT("Заклинание '%s' (%s), -%d душ"), *Entry->DisplayName.ToString(), *Key.ToString(), Entry->Cost);
	}
	else
	{
		UE_LOG(LogArleon, Warning, TEXT("Способность для '%s' не активировалась. Выдана ли она персонажу?"), *Key.ToString());
	}
}

void UGlyphCastComponent::BreakSpell()
{
	const FName Attempted = ArleonGlyphs::MakeSpellKey(Sequence);
	RestoreTime();
	PendingSpell = NAME_None;
	PhaseTimeRemaining = BrokenStunTime;
	SetState(EGlyphCastState::Broken);
	OnSpellBroken.Broadcast(Attempted);
	PlayOwnerAnimation(BrokenAnimation, BrokenStunTime);
	UE_LOG(LogArleon, Log, TEXT("Слом заклинания: '%s'"), *Attempted.ToString());
}

void UGlyphCastComponent::RestoreTime()
{
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
}

void UGlyphCastComponent::SetState(EGlyphCastState NewState)
{
	if (State == NewState)
	{
		return;
	}
	const EGlyphCastState Old = State;
	State = NewState;
	OnStateChanged.Broadcast(NewState, Old);
}

float UGlyphCastComponent::GetInputTimeRemaining() const
{
	if (State != EGlyphCastState::Inputting)
	{
		return 0.f;
	}
	return FMath::Max(0.f, MaxInputRealTime - static_cast<float>(GetWorld()->GetRealTimeSeconds() - InputStartRealTime));
}

// ---------------------------------------------------------------------------

void UGlyphCastComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	switch (State)
	{
	case EGlyphCastState::Inputting:
		if (GetInputTimeRemaining() <= 0.f)
		{
			BreakSpell();
		}
		break;

	case EGlyphCastState::Gesturing:
		UpdateGesture(DeltaTime);
		PhaseTimeRemaining -= DeltaTime;
		if (PhaseTimeRemaining <= 0.f)
		{
			ReleaseSpell();
		}
		break;

	case EGlyphCastState::Broken:
		PhaseTimeRemaining -= DeltaTime;
		if (PhaseTimeRemaining <= 0.f)
		{
			Sequence.Reset();
			CooldownEndRealTime = GetWorld()->GetRealTimeSeconds() + ReinputCooldown;
			SetState(EGlyphCastState::Idle);
		}
		break;

	default:
		break;
	}

	UpdateCamera();
	UpdateScreenEffect();

	if (bShowDebugHUD)
	{
		DrawDebugHUD();
	}
}

void UGlyphCastComponent::UpdateCamera()
{
	if (!CameraBoom)
	{
		return;
	}
	// Реальное время кадра: камера движется плавно и в замедлении.
	const float RealDelta = static_cast<float>(FApp::GetDeltaTime());
	const float Target = State == EGlyphCastState::Inputting ? InputArmLength : DefaultArmLength;
	CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, Target, RealDelta, CameraInterpSpeed);
}

void UGlyphCastComponent::UpdateScreenEffect()
{
	if (!Camera)
	{
		return;
	}

	const float RealDelta = static_cast<float>(FApp::GetDeltaTime());
	const float TargetAlpha = State == EGlyphCastState::Inputting ? 1.f : 0.f;
	ScreenEffectAlpha = FMath::FInterpTo(ScreenEffectAlpha, TargetAlpha, RealDelta, ScreenEffectInterpSpeed);

	FPostProcessSettings& PP = Camera->PostProcessSettings;
	if (ScreenEffectAlpha < 0.001f)
	{
		PP.bOverride_ColorSaturation = false;
		PP.bOverride_ColorGain = false;
		PP.bOverride_VignetteIntensity = false;
		PP.bOverride_SceneFringeIntensity = false;
		return;
	}

	// Чем меньше осталось времени, тем сильнее кадр теряет цвет и темнеет по краям.
	const float TimeFraction = State == EGlyphCastState::Inputting
		? 1.f - GetInputTimeRemaining() / FMath::Max(MaxInputRealTime, KINDA_SMALL_NUMBER)
		: 1.f;
	const float A = ScreenEffectAlpha;
	const float Saturation = FMath::Lerp(1.f, FMath::Lerp(SaturationAtStart, SaturationAtTimeout, TimeFraction), A);
	const float Vignette = FMath::Lerp(0.4f, FMath::Lerp(VignetteAtStart, VignetteAtTimeout, TimeFraction), A);
	const FLinearColor Tint = FMath::Lerp(FLinearColor::White, InputTint, A);

	PP.bOverride_ColorSaturation = true;
	PP.ColorSaturation = FVector4(Saturation, Saturation, Saturation, 1.f);
	PP.bOverride_ColorGain = true;
	PP.ColorGain = FVector4(Tint.R, Tint.G, Tint.B, 1.f);
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = Vignette;
	PP.bOverride_SceneFringeIntensity = true;
	PP.SceneFringeIntensity = FringeIntensity * A;
}

void UGlyphCastComponent::DrawDebugHUD() const
{
	if (!GEngine)
	{
		return;
	}

	static const TCHAR* GlyphNames[] = { TEXT("?"), TEXT("Энергия"), TEXT("Сила"), TEXT("Огонь"), TEXT("Вода"), TEXT("Воздух"), TEXT("Земля") };
	static const TCHAR* StateNames[] = { TEXT("готов"), TEXT("ввод"), TEXT("жест"), TEXT("слом") };

	FString Runes;
	for (EGlyph Glyph : Sequence)
	{
		Runes += FString::Printf(TEXT("[%s] "), GlyphNames[FMath::Clamp(static_cast<int32>(Glyph), 0, 6)]);
	}

	FString Line = FString::Printf(TEXT("Души: %d   Состояние: %s"), FMath::RoundToInt(GetSouls()), StateNames[static_cast<int32>(State)]);
	if (State == EGlyphCastState::Inputting)
	{
		Line += FString::Printf(TEXT("   Осталось: %.1f с"), GetInputTimeRemaining());
	}
	if (!Runes.IsEmpty())
	{
		Line += TEXT("\nРуны: ") + Runes;
	}
	if (State == EGlyphCastState::Gesturing && !PendingSpell.IsNone())
	{
		if (const FSpellEntry* Entry = FindSpell(PendingSpell))
		{
			Line += FString::Printf(TEXT("\nЖест: %s (%d душ)"), *Entry->DisplayName.ToString(), Entry->Cost);
		}
	}

	const FColor Color = State == EGlyphCastState::Broken ? FColor::Red
		: State == EGlyphCastState::Inputting ? FColor::Cyan
		: FColor::White;
	GEngine->AddOnScreenDebugMessage(static_cast<uint64>(reinterpret_cast<UPTRINT>(this)), 0.f, Color, Line);
}

// ---------------------------------------------------------------------------
// Души

UAbilitySystemComponent* UGlyphCastComponent::GetASC() const
{
	return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
}

float UGlyphCastComponent::GetSouls() const
{
	const UAbilitySystemComponent* ASC = GetASC();
	return ASC ? ASC->GetNumericAttribute(USoulAttributeSet::GetSoulsAttribute()) : 0.f;
}

void UGlyphCastComponent::SpendSouls(float Amount)
{
	if (UAbilitySystemComponent* ASC = GetASC())
	{
		const float Current = ASC->GetNumericAttributeBase(USoulAttributeSet::GetSoulsAttribute());
		ASC->SetNumericAttributeBase(USoulAttributeSet::GetSoulsAttribute(), FMath::Max(0.f, Current - Amount));
	}
}
