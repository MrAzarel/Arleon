// Arleon — карма героя: шкала от −100 до +100, как в Fable.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KarmaSubsystem.generated.h"

/** Кто отдал душу: от этого зависят число душ и карма (таблица «Фляга душ» в дизайн-документе). */
UENUM(BlueprintType)
enum class ESoulCreatureKind : uint8
{
	SmallBeast UMETA(DisplayName = "Мелкий зверь"), // 8 душ, карма −2
	Monster    UMETA(DisplayName = "Чудовище"),     // 20–35 душ, карма −1
	Human      UMETA(DisplayName = "Человек"),      // 30 душ, карма −5
	Boss       UMETA(DisplayName = "Босс")          // задаётся вручную (квест)
};

namespace ArleonKarma
{
	/** Стартовые значения из дизайн-документа. Отпустить душу — карма растёт на столько же. */
	inline int32 DefaultSouls(ESoulCreatureKind Kind)
	{
		switch (Kind)
		{
		case ESoulCreatureKind::SmallBeast: return 8;
		case ESoulCreatureKind::Monster:    return 25;
		case ESoulCreatureKind::Human:      return 30;
		default:                            return 100;
		}
	}

	inline float DefaultKarmaCost(ESoulCreatureKind Kind)
	{
		switch (Kind)
		{
		case ESoulCreatureKind::SmallBeast: return 2.f;
		case ESoulCreatureKind::Monster:    return 1.f;
		case ESoulCreatureKind::Human:      return 5.f;
		default:                            return 10.f;
		}
	}

	inline const TCHAR* KindName(ESoulCreatureKind Kind)
	{
		switch (Kind)
		{
		case ESoulCreatureKind::SmallBeast: return TEXT("Мелкий зверь");
		case ESoulCreatureKind::Monster:    return TEXT("Чудовище");
		case ESoulCreatureKind::Human:      return TEXT("Человек");
		default:                            return TEXT("Босс");
		}
	}
}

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
