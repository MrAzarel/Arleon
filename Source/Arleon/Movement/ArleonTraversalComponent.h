// Arleon — спринт и паркур: перепрыгивание на бегу, перелезание, подъём на уступ.
// Пробел решает сам: если рядом подходящее препятствие — паркур, иначе обычный прыжок.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Animation/AnimInstance.h"
#include "ArleonTraversalComponent.generated.h"

class ACharacter;
class UAnimSequenceBase;
class UCameraComponent;
class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;
class APlayerController;

UENUM(BlueprintType)
enum class EArleonTraversal : uint8
{
	None,
	Vault,      // перепрыгнуть на бегу низкое тонкое препятствие
	ClimbOver,  // перелезть с места через низкое тонкое препятствие
	Mantle,     // залезть наверх низкого широкого препятствия
	LedgeClimb  // вскарабкаться на высокий уступ
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTraversalStarted, EArleonTraversal, Type);

UCLASS(ClassGroup = (Arleon), meta = (BlueprintSpawnableComponent))
class UArleonTraversalComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UArleonTraversalComponent();

	void SetupInput(UEnhancedInputComponent* Input, APlayerController* PlayerController);

	/**
	 * Нажат пробел. Возвращает true, если начался паркур (тогда обычный прыжок не нужен).
	 * Перепрыгивание — на бегу (спринт). Перелезание и подъём — если стоять рядом
	 * и держать движение в сторону препятствия. В воздухе — зацеп за уступ.
	 */
	UFUNCTION(BlueprintCallable, Category = "Traversal")
	bool TryTraverse();

	UFUNCTION(BlueprintPure, Category = "Traversal")
	bool IsTraversing() const { return Current != EArleonTraversal::None; }

	UFUNCTION(BlueprintPure, Category = "Traversal")
	bool IsSprinting() const { return bSprinting; }

	/** Прервать паркур (например, при смерти). */
	void CancelTraversal();

	UPROPERTY(BlueprintAssignable, Category = "Traversal")
	FOnTraversalStarted OnTraversalStarted;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Спринт ----

	UPROPERTY(EditAnywhere, Category = "Traversal|Sprint")
	float SprintSpeed = 800.f;

	/** Скорость при блоке. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Sprint")
	float BlockWalkSpeed = 220.f;

	/** На сколько градусов шире поле зрения на бегу. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Sprint")
	float SprintFovBonus = 8.f;

	// ---- Паркур ----

	/** Ниже — это ступенька, паркур не нужен. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Parkour")
	float MinObstacleHeight = 35.f;

	/** Самое высокое препятствие, через которое можно перепрыгнуть или перелезть. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Parkour")
	float MaxVaultHeight = 130.f;

	/** Самый высокий уступ, на который можно вскарабкаться. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Parkour")
	float MaxLedgeHeight = 240.f;

	/** Препятствие тоньше — через него перепрыгивают, толще — на него залезают. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Parkour")
	float MaxVaultDepth = 150.f;

	/** На каком расстоянии ищем препятствие на бегу и стоя, см от края капсулы. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Parkour")
	float RunReach = 170.f;

	UPROPERTY(EditAnywhere, Category = "Traversal|Parkour")
	float StandReach = 70.f;

	/** Длительность движений, с. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Parkour")
	float VaultTime = 0.36f;

	UPROPERTY(EditAnywhere, Category = "Traversal|Parkour")
	float ClimbOverTime = 0.95f;

	UPROPERTY(EditAnywhere, Category = "Traversal|Parkour")
	float MantleTime = 0.7f;

	UPROPERTY(EditAnywhere, Category = "Traversal|Parkour")
	float LedgeClimbTime = 1.15f;

	/** Анимации (пусто или нет файла — движение без анимации). */
	UPROPERTY(EditAnywhere, Category = "Traversal|Animation")
	TSoftObjectPtr<UAnimSequenceBase> VaultAnimation;

	UPROPERTY(EditAnywhere, Category = "Traversal|Animation")
	TSoftObjectPtr<UAnimSequenceBase> ClimbOverAnimation;

	UPROPERTY(EditAnywhere, Category = "Traversal|Animation")
	TSoftObjectPtr<UAnimSequenceBase> MantleAnimation;

	UPROPERTY(EditAnywhere, Category = "Traversal|Animation")
	TSoftObjectPtr<UAnimSequenceBase> LedgeClimbAnimation;

	UPROPERTY(EditAnywhere, Category = "Traversal|Animation")
	FName AnimationSlotName = TEXT("DefaultSlot");

	/** Бег в спринте (повторяется). Пусто или нет файла — бег из Anim Blueprint. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Animation")
	TSoftObjectPtr<UAnimSequenceBase> SprintAnimation;

	/**
	 * Паркур только по неподвижным объектам. Выключено — можно лезть и на Movable-объекты
	 * (физические предметы, которые катаются и падают, не годятся в любом случае).
	 */
	UPROPERTY(EditAnywhere, Category = "Traversal|Parkour")
	bool bStaticObstaclesOnly = true;

	UPROPERTY(EditAnywhere, Category = "Traversal|Debug")
	bool bDrawDebug = false;

private:
	struct FObstacle
	{
		FVector WallPoint = FVector::ZeroVector;
		FVector FaceDir = FVector::ForwardVector; // от героя в стену, по горизонтали
		float Gap = 0.f;       // от края капсулы до стены
		float TopZ = 0.f;
		float Height = 0.f;    // над ногами героя
		float Depth = -1.f;    // толщина; < 0 — толстое (дальнего края нет)
		bool bTopFree = false; // наверху помещается герой
		FVector TopLocation = FVector::ZeroVector;
		bool bLandFree = false; // за препятствием есть где встать
		FVector LandLocation = FVector::ZeroVector;
		bool bOverFree = false; // над препятствием можно пролезть
	};

	bool ProbeObstacle(const FVector& Dir, float Reach, FObstacle& Out) const;
	bool IsSolidObstacle(const FHitResult& Hit) const;
	bool IsCapsuleFree(const FVector& Center, float HalfHeight) const;
	void StartTraversal(EArleonTraversal Type, const FObstacle& Obstacle, const TArray<FVector>& Points, const TArray<float>& Times, const FVector& ExitVelocity);
	void FinishTraversal();
	void UpdateSprint(float DeltaTime);
	void PlayAnimation(const TSoftObjectPtr<UAnimSequenceBase>& Animation, float Duration) const;
	FVector EvaluatePath(float Time) const;

	ACharacter* GetCharacter() const;

	EArleonTraversal Current = EArleonTraversal::None;
	TArray<FVector> PathPoints;
	TArray<float> PathTimes;      // время прихода в каждую точку
	TArray<FVector> PathTangents;
	float PathElapsed = 0.f;
	FVector PathExitVelocity = FVector::ZeroVector;

	TWeakObjectPtr<class UAnimMontage> SprintMontage;
	ERootMotionMode::Type SavedRootMotionMode = ERootMotionMode::RootMotionFromMontagesOnly;

	bool bSprintHeld = false;
	bool bSprinting = false;
	float BaseWalkSpeed = 500.f;
	float BaseFov = 90.f;
	bool bSavedOrientToMovement = true;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SprintAction;
};
