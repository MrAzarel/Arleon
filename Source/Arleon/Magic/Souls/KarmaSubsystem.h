// Arleon — карма героя: шкала от −100 до +100, как в Fable.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KarmaSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnKarmaChanged, float, NewKarma, float, Delta);

UCLASS()
class UKarmaSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Karma")
	float GetKarma() const { return Karma; }

	/** Изменить карму. Reason — для лога. */
	UFUNCTION(BlueprintCallable, Category = "Karma")
	void AddKarma(float Delta, const FString& Reason);

	/** Порог тёмных рун (из дизайн-документа, предложение). */
	UFUNCTION(BlueprintPure, Category = "Karma")
	bool IsDarkPath() const { return Karma <= -50.f; }

	UFUNCTION(BlueprintPure, Category = "Karma")
	bool IsLightPath() const { return Karma >= 50.f; }

	UPROPERTY(BlueprintAssignable, Category = "Karma")
	FOnKarmaChanged OnKarmaChanged;

	static UKarmaSubsystem* Get(const UObject* WorldContext);

private:
	float Karma = 0.f;
};
