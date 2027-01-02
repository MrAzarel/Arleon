// Arleon — дверь: рядом с ней F (X на геймпаде) открывает и закрывает створку.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ArleonDoor.generated.h"

class APawn;
class APlayerController;
class UInputAction;
class UInputMappingContext;
class USceneComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnArleonDoorMoved, bool, bOpened);

/** Точка актёра — ось петель: створка вращается вокруг неё. */
UCLASS()
class AArleonDoor : public AActor
{
	GENERATED_BODY()

public:
	AArleonDoor();

	UFUNCTION(BlueprintCallable, Category = "Door")
	void Open();

	UFUNCTION(BlueprintCallable, Category = "Door")
	void Close();

	UFUNCTION(BlueprintCallable, Category = "Door")
	void Toggle();

	/** Открыта или открывается. */
	UFUNCTION(BlueprintPure, Category = "Door")
	bool IsOpen() const { return bWantsOpen; }

	/** Задать модель створки; её начало координат должно быть на петлях. */
	UFUNCTION(BlueprintCallable, Category = "Door")
	void SetLeafMesh(UStaticMesh* NewMesh);

	/** Створка дошла до конца: true — открылась, false — закрылась. */
	UPROPERTY(BlueprintAssignable, Category = "Door")
	FOnArleonDoorMoved OnDoorMoved;

	/** Поворот открытой створки, градусы. Знак задаёт сторону. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door")
	float OpenAngle = -90.f;

	/** Время открывания и закрывания, с. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door", meta = (ClampMin = "0.05"))
	float MoveTime = 1.1f;

	/** С какого расстояния до середины створки её можно открыть, см. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door")
	float Reach = 190.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door")
	bool bStartOpen = false;

	/** Заперта: F не действует, Open и Close из кода и Blueprint работают. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door")
	bool bLocked = false;

	/** Звуки, пока пустые. */
	UPROPERTY(EditAnywhere, Category = "Door|Sound")
	TObjectPtr<USoundBase> OpenSound;

	UPROPERTY(EditAnywhere, Category = "Door|Sound")
	TObjectPtr<USoundBase> CloseSound;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "Door")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, Category = "Door")
	TObjectPtr<UStaticMeshComponent> Leaf;

private:
	void StartMove(bool bOpen);
	void UpdateLeaf(float DeltaSeconds);
	void UpdateFocus();
	void SetFocus(APlayerController* NewPlayer);
	bool CanUse(const APawn* Pawn) const;
	bool IsPawnInsideLeaf() const;
	/** Пока створка движется или герой стоит в ней, она его не толкает. */
	void SetLeafSolid(bool bSolid);

	/** Положение створки: 0 закрыта, 1 открыта. */
	float Alpha = 0.f;
	bool bWantsOpen = false;
	bool bMoving = false;
	bool bLeafSolid = true;

	/** Игрок, у которого F сейчас относится к этой двери. */
	TWeakObjectPtr<APlayerController> FocusedPlayer;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> UseAction;
};
