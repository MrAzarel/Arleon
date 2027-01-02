// Arleon — базовые способности-заклинания магии душ.
// Каждое заклинание книги — отдельный класс-наследник. Числа можно править
// в Blueprint-наследнике (Class Defaults), не трогая C++.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "SoulSpellAbility.generated.h"

class ACharacter;

/**
 * База для всех заклинаний душ.
 * Души списывает UGlyphCastComponent до активации, поэтому здесь нет Cost GE.
 */
UCLASS(Abstract)
class USoulSpellAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	USoulSpellAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** Сам эффект заклинания. Вызывается один раз при активации. */
	virtual void ExecuteSpell(ACharacter* Caster) {}

	/** Событие для Blueprint: звуки, Niagara и т. п. Вызывается после ExecuteSpell. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Spell")
	void OnSpellExecuted(ACharacter* Caster);

	/** Точка прицела: луч из камеры, потом из груди героя в эту точку. */
	bool GetAim(const ACharacter* Caster, float Range, FVector& OutStart, FVector& OutEnd) const;

	/** Урон по цели: через ICombatDamageable из шаблона, иначе через обычный ApplyDamage. */
	void DealDamage(ACharacter* Caster, AActor* Target, float Damage, const FVector& HitLocation, const FVector& Impulse) const;

	/** Рисовать отладочные линии и сферы (пока нет эффектов). */
	UPROPERTY(EditDefaultsOnly, Category = "Spell|Debug")
	bool bDrawDebug = true;
};

/** Снаряд-луч: Искра души, Копьё души. */
UCLASS(Abstract)
class USoulBoltSpell : public USoulSpellAbility
{
	GENERATED_BODY()

protected:
	virtual void ExecuteSpell(ACharacter* Caster) override;

	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float Damage = 20.f;

	/** Дальность в см. */
	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float Range = 3000.f;

	/** Пробивает всех врагов на линии до стены. */
	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	bool bPiercing = false;

	/** Отбрасывание при попадании (см/с). */
	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float KnockbackImpulse = 150.f;
};

/** Удар по области вокруг героя: Толчок (конус), Ударная волна (кольцо). */
UCLASS(Abstract)
class USoulBlastSpell : public USoulSpellAbility
{
	GENERATED_BODY()

protected:
	virtual void ExecuteSpell(ACharacter* Caster) override;

	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float Damage = 10.f;

	/** Радиус в см. */
	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float Radius = 400.f;

	/** Половина угла конуса в градусах. 180 = круг вокруг героя. */
	UPROPERTY(EditDefaultsOnly, Category = "Spell", meta = (ClampMin = "1", ClampMax = "180"))
	float ConeHalfAngle = 45.f;

	/** Сила отбрасывания от героя (см/с). */
	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float KnockbackImpulse = 900.f;

	/** Подброс вверх (см/с). */
	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float LiftImpulse = 300.f;
};

// ---- Стартовые заклинания (связки — из книги заклинаний) ----

/** 1 — Искра души: сгусток по прицелу, 20 урона. */
UCLASS()
class USpell_SoulSpark : public USoulBoltSpell
{
	GENERATED_BODY()
public:
	USpell_SoulSpark();
};

/** 1 → 2 — Копьё души: пробивающий снаряд, 45 урона. */
UCLASS()
class USpell_SoulSpear : public USoulBoltSpell
{
	GENERATED_BODY()
public:
	USpell_SoulSpear();
};

/** 2 — Толчок: конус 4 м, отбрасывает. */
UCLASS()
class USpell_Push : public USoulBlastSpell
{
	GENERATED_BODY()
public:
	USpell_Push();
};

/** 2 → 1 — Ударная волна: кольцо 5 м, урон и отбрасывание. */
UCLASS()
class USpell_ShockWave : public USoulBlastSpell
{
	GENERATED_BODY()
public:
	USpell_ShockWave();
};

// ---- Руна воздуха (3) ----

/** 3 → 2 — Вихрь: подбрасывает героя на 4 м и отталкивает врагов рядом. */
UCLASS()
class USpell_Whirlwind : public USoulBlastSpell
{
	GENERATED_BODY()
public:
	USpell_Whirlwind();
protected:
	virtual void ExecuteSpell(ACharacter* Caster) override;

	/** Высота подброса, см. */
	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float LaunchHeight = 400.f;
};

/**
 * База для заклинаний, которые быстро переносят героя по прямой (Рывок, Притяжение к стене).
 * Движение идёт по таймеру со sweep, поэтому герой останавливается о стену.
 */
UCLASS(Abstract)
class USoulTravelSpell : public USoulSpellAbility
{
	GENERATED_BODY()

protected:
	void StartTravel(ACharacter* Caster, const FVector& Target, float Duration, const FVector& ExitVelocity);

	/** Ранит и отталкивает врагов, через которых пролетает герой (0 — не трогать). */
	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float PassDamage = 0.f;

private:
	void StepTravel();
	void FinishTravel(bool bBlocked);

	TWeakObjectPtr<ACharacter> Traveller;
	FVector TravelStart = FVector::ZeroVector;
	FVector TravelEnd = FVector::ZeroVector;
	FVector TravelExitVelocity = FVector::ZeroVector;
	float TravelDuration = 0.f;
	double TravelStartTime = 0.0;
	FTimerHandle TravelTimer;
	TSet<TWeakObjectPtr<AActor>> TravelHit;
};

/** 3 → 1 — Рывок: бросок на 8 м по направлению камеры. */
UCLASS()
class USpell_AirDash : public USoulTravelSpell
{
	GENERATED_BODY()
public:
	USpell_AirDash();
protected:
	virtual void ExecuteSpell(ACharacter* Caster) override;

	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float Distance = 800.f;

	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float Duration = 0.28f;
};

/** 2 → 3 → 1 — Притяжение: врага тянет к герою, героя — к стене или уступу. */
UCLASS()
class USpell_Pull : public USoulTravelSpell
{
	GENERATED_BODY()
public:
	USpell_Pull();
protected:
	virtual void ExecuteSpell(ACharacter* Caster) override;

	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float Range = 2000.f;

	/** Скорость, с которой врага тянет к герою, см/с. */
	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float PullSpeed = 1500.f;

	/** Скорость полёта героя к точке, см/с. */
	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float TravelSpeed = 2200.f;
};

/** 3 → 3 → 2 — Полёт: 3 с парения, управление как при ходьбе. */
UCLASS()
class USpell_Flight : public USoulSpellAbility
{
	GENERATED_BODY()
public:
	USpell_Flight();
protected:
	virtual void ExecuteSpell(ACharacter* Caster) override;

	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float FlightTime = 3.f;

	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float FlySpeed = 650.f;

	/** Начальный подъём, см/с. */
	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	float LiftSpeed = 350.f;

private:
	void EndFlight();

	TWeakObjectPtr<ACharacter> Flyer;
	FTimerHandle FlightTimer;
	float SavedMaxFlySpeed = 0.f;
	float SavedBrakingFlying = 0.f;
};
