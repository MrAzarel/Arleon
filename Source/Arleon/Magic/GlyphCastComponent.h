// Arleon — начертание рун: ввод, замедление времени, проверка по книге, жест, слом и срыв.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GlyphTypes.h"
#include "GlyphCastComponent.generated.h"

class UAbilitySystemComponent;
class UDataTable;
class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;
class USpringArmComponent;
class UCameraComponent;
class UAnimSequenceBase;
class APlayerController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnGlyphCastStateChanged, EGlyphCastState, NewState, EGlyphCastState, OldState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnGlyphAdded, EGlyph, Glyph, int32, Index);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSpellGestureStarted, FName, SpellKey, float, GestureDuration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSpellReleased, FName, SpellKey);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSpellBroken, FName, AttemptedKey);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnGestureGlyph, int32, Index, EGlyph, Glyph);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSpellInterrupted, FName, SpellKey, int32, SoulsBurned);

/**
 * Компонент начертания. Вешается на персонажа.
 *
 * Поток: G → ввод рун 1–6 в замедленном времени → G → жест в обычном времени → заклинание.
 * Нет такой связки или прошло 5 с → слом (души не тратятся).
 * Удар во время жеста → срыв (сгорает половина цены).
 *
 * Клавиши создаются прямо в C++ (свой Input Mapping Context), поэтому в редакторе
 * ничего настраивать не нужно. Book можно оставить пустым — тогда используется
 * встроенная книга с 4 стартовыми заклинаниями.
 */
UCLASS(ClassGroup = (Arleon), meta = (BlueprintSpawnableComponent))
class UGlyphCastComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGlyphCastComponent();

	/** Вызывается из SetupPlayerInputComponent персонажа: создаёт клавиши и привязывает их. */
	void SetupInput(UEnhancedInputComponent* Input, APlayerController* PlayerController);

	/** Камера, которую нужно приближать во время ввода. */
	void SetCameraBoom(USpringArmComponent* Boom) { CameraBoom = Boom; }

	/** Камера, на которую накладывается эффект замедления (обесцвечивание, виньетка). */
	void SetCamera(UCameraComponent* InCamera) { Camera = InCamera; }

	/** Выдать персонажу все способности из книги. Вызывать после InitAbilityActorInfo. */
	void GrantSpellAbilities(UAbilitySystemComponent* ASC);

	// ---- Действия игрока ----

	UFUNCTION(BlueprintCallable, Category = "Glyphs")
	void ToggleInput();

	UFUNCTION(BlueprintCallable, Category = "Glyphs")
	void AddGlyph(EGlyph Glyph);

	/** Избранное заклинание по слоту 0..2 (Q/E/R). */
	UFUNCTION(BlueprintCallable, Category = "Glyphs")
	void CastFavorite(int32 SlotIndex);

	/** Отменить ввод без слома (например, уворотом). */
	UFUNCTION(BlueprintCallable, Category = "Glyphs")
	void CancelInput();

	/** Удар по герою: во время жеста — срыв, во время ввода — слом. */
	UFUNCTION(BlueprintCallable, Category = "Glyphs")
	void NotifyCasterHit();

	// ---- Состояние ----

	UFUNCTION(BlueprintPure, Category = "Glyphs")
	EGlyphCastState GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "Glyphs")
	const TArray<EGlyph>& GetCurrentSequence() const { return Sequence; }

	/** Руны заклинания, которое сейчас показывается жестом. */
	UFUNCTION(BlueprintPure, Category = "Glyphs")
	const TArray<EGlyph>& GetGestureSequence() const { return GestureSequence; }

	/** Сколько реальных секунд замедления осталось (только в фазе ввода). */
	UFUNCTION(BlueprintPure, Category = "Glyphs")
	float GetInputTimeRemaining() const;

	UFUNCTION(BlueprintPure, Category = "Glyphs")
	bool IsGlyphUnlocked(EGlyph Glyph) const { return UnlockedGlyphs.Contains(Glyph); }

	UFUNCTION(BlueprintCallable, Category = "Glyphs")
	void UnlockGlyph(EGlyph Glyph) { UnlockedGlyphs.AddUnique(Glyph); }

	UFUNCTION(BlueprintCallable, Category = "Glyphs")
	void SetUnlockedFavoriteSlots(int32 Count) { UnlockedFavoriteSlots = FMath::Clamp(Count, 0, 3); }

	/** Положить заклинание в слот избранного (0..2). В игре — только из Гримуара вне боя. */
	UFUNCTION(BlueprintCallable, Category = "Glyphs")
	void SetFavoriteSpell(int32 SlotIndex, FName SpellKey);

	/** Открыт ли слот избранного 0..2. */
	UFUNCTION(BlueprintPure, Category = "Glyphs")
	bool IsFavoriteSlotOpen(int32 SlotIndex) const { return SlotIndex >= 0 && SlotIndex < UnlockedFavoriteSlots; }

	/** Короткая подпись заклинания в слоте избранного. */
	UFUNCTION(BlueprintPure, Category = "Glyphs")
	FString GetFavoriteSpellLabel(int32 SlotIndex) const;

	/** Цена заклинания по ключу или -1, если такого нет в книге. */
	UFUNCTION(BlueprintPure, Category = "Glyphs")
	int32 GetSpellCost(FName SpellKey) const;

	/** Все заклинания книги по порядку: для книги заклинаний на B. */
	void GetSpellList(TArray<FSoulSpellInfo>& OutSpells) const;

	/** Ключ заклинания в слоте избранного (None — пусто). */
	FName GetFavoriteSpell(int32 SlotIndex) const { return FavoriteSpells.IsValidIndex(SlotIndex) ? FavoriteSpells[SlotIndex] : NAME_None; }

	int32 GetUnlockedFavoriteSlots() const { return UnlockedFavoriteSlots; }

	// ---- События для анимации и интерфейса ----

	UPROPERTY(BlueprintAssignable, Category = "Glyphs")
	FOnGlyphCastStateChanged OnStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Glyphs")
	FOnGlyphAdded OnGlyphAdded;

	UPROPERTY(BlueprintAssignable, Category = "Glyphs")
	FOnSpellGestureStarted OnGestureStarted;

	/** Герой начал показывать руну Index жестом. */
	UPROPERTY(BlueprintAssignable, Category = "Glyphs")
	FOnGestureGlyph OnGestureGlyph;

	UPROPERTY(BlueprintAssignable, Category = "Glyphs")
	FOnSpellReleased OnSpellReleased;

	UPROPERTY(BlueprintAssignable, Category = "Glyphs")
	FOnSpellBroken OnSpellBroken;

	UPROPERTY(BlueprintAssignable, Category = "Glyphs")
	FOnSpellInterrupted OnSpellInterrupted;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Настройки (значения из дизайн-документа) ----

	/** Книга заклинаний: Data Table со строками FSoulSpellRow. Пусто — встроенная книга. */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Book")
	TObjectPtr<UDataTable> SpellBook;

	/** Руны, доступные сейчас. В начале игры — Энергия и Сила. */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Progress")
	TArray<EGlyph> UnlockedGlyphs = { EGlyph::Energy, EGlyph::Force, EGlyph::Air };

	/** Ключи заклинаний в слотах избранного (Q, E, R). */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Progress")
	TArray<FName> FavoriteSpells = { FName(TEXT("1")), FName(TEXT("3-2")), FName(TEXT("3-1")) };

	/** Сколько слотов избранного открыто: 1 в начале, 3 в конце. */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Progress", meta = (ClampMin = "0", ClampMax = "3"))
	int32 UnlockedFavoriteSlots = 3;

	UPROPERTY(EditAnywhere, Category = "Glyphs|Timing")
	float InputTimeDilation = 0.12f;

	/** Длительность замедления в реальных секундах. */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Timing")
	float MaxInputRealTime = 5.f;

	UPROPERTY(EditAnywhere, Category = "Glyphs|Timing")
	int32 MaxSequenceLength = 4;

	/** Жест одной руны в обычном времени. */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Timing")
	float GestureTimePerGlyph = 0.35f;

	/** Жест одной руны у избранного заклинания. */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Timing")
	float FavoriteGestureTimePerGlyph = 0.2f;

	/** Сколько герой открыт после слома. */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Timing")
	float BrokenStunTime = 1.2f;

	/** Пауза после выпуска заклинания, прежде чем можно колдовать снова. Короткая, чтобы связывать заклинания (Вихрь → Рывок). */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Timing")
	float ReinputCooldown = 0.25f;

	/** Пауза после слома заклинания (после оглушения). */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Timing")
	float BrokenCooldown = 1.5f;

	/** Доля цены, которая сгорает при срыве. */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Timing")
	float InterruptBurnFraction = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Glyphs|Camera")
	float DefaultArmLength = 380.f;

	UPROPERTY(EditAnywhere, Category = "Glyphs|Camera")
	float InputArmLength = 300.f;

	UPROPERTY(EditAnywhere, Category = "Glyphs|Camera")
	float CameraInterpSpeed = 6.f;

	// ---- Эффект замедления на экране ----

	/** Насыщенность в начале ввода (1 = обычная). К концу таймера падает до SaturationAtTimeout. */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Screen Effect")
	float SaturationAtStart = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Glyphs|Screen Effect")
	float SaturationAtTimeout = 0.1f;

	UPROPERTY(EditAnywhere, Category = "Glyphs|Screen Effect")
	float VignetteAtStart = 0.9f;

	UPROPERTY(EditAnywhere, Category = "Glyphs|Screen Effect")
	float VignetteAtTimeout = 1.6f;

	/** Хроматическая аберрация по краям. */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Screen Effect")
	float FringeIntensity = 2.5f;

	/** Холодный оттенок кадра во время ввода. */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Screen Effect")
	FLinearColor InputTint = FLinearColor(0.85f, 0.95f, 1.15f, 1.f);

	UPROPERTY(EditAnywhere, Category = "Glyphs|Screen Effect")
	float ScreenEffectInterpSpeed = 8.f;

	// ---- Анимации-заглушки (из шаблона, пока нет своих жестов) ----

	/** Анимации жеста, по очереди на каждую руну. Играются в DefaultSlot. */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Animation")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> GestureAnimations;

	/** Слот, в котором играются жесты. Поставь "UpperBody", когда в ABP появится слот верхней части тела. */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Animation")
	FName GestureSlotName = TEXT("DefaultSlot");

	/** Анимация слома: герой отшатывается. */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Animation")
	TSoftObjectPtr<UAnimSequenceBase> BrokenAnimation;

	/** Отладочный текст на экране (руны, таймер, души). */
	UPROPERTY(EditAnywhere, Category = "Glyphs|Debug")
	bool bShowDebugHUD = true;

private:
	struct FSpellEntry
	{
		FText DisplayName;
		FText Description;
		TSubclassOf<class UGameplayAbility> Ability;
		int32 Cost = 0;
	};

	const FSpellEntry* FindSpell(FName Key) const;
	void BuildBook();
	void SetState(EGlyphCastState NewState);
	void BeginInput();
	void FinishInput();
	void StartGesture(FName Key, float TimePerGlyph);
	void ReleaseSpell();
	void BreakSpell();
	void RestoreTime();
	void UpdateCamera();
	void UpdateScreenEffect();
	void UpdateGesture(float DeltaTime);
	void PlayOwnerAnimation(const TSoftObjectPtr<UAnimSequenceBase>& Animation, float Duration) const;
	void DrawDebugHUD() const;

	UAbilitySystemComponent* GetASC() const;
	float GetSouls() const;
	void SpendSouls(float Amount);

	TMap<FName, FSpellEntry> Book;

	EGlyphCastState State = EGlyphCastState::Idle;
	TArray<EGlyph> Sequence;
	FName PendingSpell;

	double InputStartRealTime = 0.0;
	float PhaseTimeRemaining = 0.f;   // жест или слом, в игровом времени
	double CooldownEndRealTime = 0.0;

	TArray<EGlyph> GestureSequence;
	float ActiveTimePerGlyph = 0.f;
	float GestureElapsed = 0.f;
	int32 GestureIndex = INDEX_NONE;

	float ScreenEffectAlpha = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> GlyphMappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ToggleAction;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> GlyphActions;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> FavoriteActions;
};
