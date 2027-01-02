// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "AbilitySystemInterface.h"
#include "CombatDamageable.h"
#include "ArleonCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UAbilitySystemComponent;
class USoulAttributeSet;
class UGlyphCastComponent;
class UGlyphRuneDisplayComponent;
class USoulHarvestComponent;
class USoulFlaskComponent;
class UArleonMeleeComponent;
class UArleonTraversalComponent;
class USpellBookComponent;
class USoulAirMotionComponent;
class UCombatCameraComponent;
class UInputMappingContext;
class UAnimSequenceBase;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class AArleonCharacter : public ACharacter, public IAbilitySystemInterface, public ICombatDamageable
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;

	/** Gameplay Ability System: заклинания и атрибуты */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	/** Здоровье и души во фляге */
	UPROPERTY()
	TObjectPtr<USoulAttributeSet> SoulAttributes;

	/** Начертание рун: G, руны 1–6, вне ввода 1/2/3 — избранное */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UGlyphCastComponent> GlyphCast;

	/** Руны в воздухе перед героем */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UGlyphRuneDisplayComponent> RuneDisplay;

	/** Сбор (F) и отпускание (V) душ */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USoulHarvestComponent> SoulHarvest;

	/** Фляга душ на поясе */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USoulFlaskComponent> SoulFlask;

	/** Ближний бой: топор, ЛКМ */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UArleonMeleeComponent> Melee;

	/** Спринт (Shift) и паркур (пробел) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UArleonTraversalComponent> Traversal;

	/** Книга заклинаний (B) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpellBookComponent> SpellBook;

	/** Рывок, Притяжение и Полёт */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USoulAirMotionComponent> AirMotion;

	/** Камера: близко за плечом, в бою дальше */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCombatCameraComponent> CombatCamera;
	
protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

public:

	/** Constructor */
	AArleonCharacter();	

protected:

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	virtual void BeginPlay() override;
	virtual void PossessedBy(AController* NewController) override;

public:

	// ~IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override { return AbilitySystem; }

	// ~ICombatDamageable: враги из шаблона Combat бьют героя через этот интерфейс
	virtual void ApplyDamage(float Damage, AActor* DamageCauser, const FVector& DamageLocation, const FVector& DamageImpulse) override;
	virtual void HandleDeath() override;
	virtual void ApplyHealing(float Healing, AActor* Healer) override;
	virtual void NotifyDanger(const FVector& DangerLocation, AActor* DangerSource) override {}

	/** Чит для прототипа: в консоли (~) набрать AddSouls 50 */
	UFUNCTION(Exec)
	void AddSouls(int32 Amount);

	/** Чит для прототипа: открыть все 6 рун и 3 слота избранного */
	UFUNCTION(Exec)
	void UnlockAllGlyphs();

	FORCEINLINE UGlyphCastComponent* GetGlyphCast() const { return GlyphCast; }

	/** Чит: кольцо травы с душами вокруг героя. SpawnPlants 12 — дикая, SpawnPlants 12 1 — засеянная. */
	UFUNCTION(Exec)
	void SpawnPlants(int32 Count = 12, int32 bCultivated = 0);

	/** Чит: изменить карму, например AddKarma -60. */
	UFUNCTION(Exec)
	void AddKarma(float Delta);

	/** Телепорт в тестовую комнату Lvl_Combat: 0 — старт, 1–3 — комнаты (F1–F4). */
	UFUNCTION(Exec)
	void GoToRoom(int32 Index);

	/** Перекат в духе Ведьмака 3: ~4 м, резкий старт и замедление в конце. Alt и B на геймпаде. */
	UFUNCTION(BlueprintCallable, Category="Dodge")
	void Dodge();

	UFUNCTION(BlueprintPure, Category="Dodge")
	bool IsDodging() const { return bIsDodging; }

	virtual void Tick(float DeltaSeconds) override;

protected:

	bool bIsDead = false;

	// ---- Перекат ----

	/** Дистанция переката, см. */
	UPROPERTY(EditAnywhere, Category="Dodge")
	float DodgeDistance = 380.f;

	/** Длительность переката, с. */
	UPROPERTY(EditAnywhere, Category="Dodge")
	float DodgeDuration = 0.7f;

	/** Насколько резкий старт: 1 — равномерно, 2–3 — быстро в начале и плавное торможение. */
	UPROPERTY(EditAnywhere, Category="Dodge", meta=(ClampMin="1", ClampMax="4"))
	float DodgeEaseExponent = 2.f;

	/** Неуязвимость с начала переката. */
	UPROPERTY(EditAnywhere, Category="Dodge")
	float DodgeInvulnerableTime = 0.45f;

	/** Пауза после окончания переката до следующего. */
	UPROPERTY(EditAnywhere, Category="Dodge")
	float DodgeRecovery = 0.25f;

	/** Анимация переката вперёд. Пусто — процедурный кувырок меша. */
	UPROPERTY(EditAnywhere, Category="Dodge")
	TSoftObjectPtr<UAnimSequenceBase> DodgeAnimation;

	/** Анимация переката назад. Пусто — процедурный кувырок назад. */
	UPROPERTY(EditAnywhere, Category="Dodge")
	TSoftObjectPtr<UAnimSequenceBase> DodgeBackAnimation;

	/** Сколько секунд анимации занимает сам кувырок (хвост со стойкой обрезается). 0 — вся длина. */
	UPROPERTY(EditAnywhere, Category="Dodge")
	float DodgeAnimationRollLength = 1.0f;

	/** Процедурный кувырок, если для направления нет анимации. */
	UPROPERTY(EditAnywhere, Category="Dodge")
	bool bProceduralRoll = true;

	bool bIsDodging = false;
	bool bDodgeBackward = false;
	bool bDodgeProcedural = false;
	FVector DodgeDirection = FVector::ForwardVector;
	float DodgeElapsed = 0.f;
	double DodgeStartTime = -100.0;
	double DodgeEndTime = -100.0;
	float SavedGroundFriction = 8.f;
	float SavedBrakingDeceleration = 2000.f;
	FTransform MeshBaseRelativeTransform;

	void EndDodge();

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DodgeAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> DodgeMappingContext;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> RoomActions;

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};

