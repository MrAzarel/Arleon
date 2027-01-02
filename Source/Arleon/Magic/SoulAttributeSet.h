// Arleon — атрибуты героя: здоровье и души во фляге.

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "SoulAttributeSet.generated.h"

#define ARLEON_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

UCLASS()
class USoulAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	USoulAttributeSet();

	UPROPERTY(BlueprintReadOnly, Category = "Health")
	FGameplayAttributeData Health;
	ARLEON_ATTRIBUTE_ACCESSORS(USoulAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, Category = "Health")
	FGameplayAttributeData MaxHealth;
	ARLEON_ATTRIBUTE_ACCESSORS(USoulAttributeSet, MaxHealth)

	/** Души во фляге. Сами не восполняются. */
	UPROPERTY(BlueprintReadOnly, Category = "Souls")
	FGameplayAttributeData Souls;
	ARLEON_ATTRIBUTE_ACCESSORS(USoulAttributeSet, Souls)

	/** Емкость фляги: 100 на старте, до 200 к концу игры. */
	UPROPERTY(BlueprintReadOnly, Category = "Souls")
	FGameplayAttributeData MaxSouls;
	ARLEON_ATTRIBUTE_ACCESSORS(USoulAttributeSet, MaxSouls)

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;

private:
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;
};
