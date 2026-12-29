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

	/** Начертание рун: G, руны 1–6, избранное Q/E/R */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UGlyphCastComponent> GlyphCast;

	/** Руны в воздухе перед героем */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UGlyphRuneDisplayComponent> RuneDisplay;
	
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

	/** Уворот: рывок в сторону движения или назад, если стоим. По умолчанию Alt и B на геймпаде. */
	UFUNCTION(BlueprintCallable, Category="Dodge")
	void Dodge();

	UFUNCTION(BlueprintPure, Category="Dodge")
	bool IsDodging() const { return bIsDodging; }

protected:

	bool bIsDead = false;

	// ---- Уворот ----

	/** Скорость рывка, см/с. */
	UPROPERTY(EditAnywhere, Category="Dodge")
	float DodgeSpeed = 1300.f;

	/** Сколько длится рывок (в это время трение отключено). */
	UPROPERTY(EditAnywhere, Category="Dodge")
	float DodgeDuration = 0.35f;

	/** Неуязвимость с начала рывка. */
	UPROPERTY(EditAnywhere, Category="Dodge")
	float DodgeInvulnerableTime = 0.3f;

	UPROPERTY(EditAnywhere, Category="Dodge")
	float DodgeCooldown = 0.7f;

	/** Анимация-заглушка из шаблона Platforming. */
	UPROPERTY(EditAnywhere, Category="Dodge")
	TSoftObjectPtr<UAnimSequenceBase> DodgeAnimation;

	bool bIsDodging = false;
	double DodgeStartTime = -100.0;
	float SavedGroundFriction = 8.f;
	float SavedBrakingDeceleration = 2000.f;
	FTimerHandle DodgeTimer;

	void EndDodge();

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DodgeAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> DodgeMappingContext;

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

