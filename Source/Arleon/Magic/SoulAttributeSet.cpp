// Arleon — атрибуты героя: здоровье и души во фляге.

#include "SoulAttributeSet.h"

USoulAttributeSet::USoulAttributeSet()
{
	InitMaxHealth(100.f);
	InitHealth(100.f);
	InitMaxSouls(100.f);
	InitSouls(60.f); // стартовый запас для прототипа
}

void USoulAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void USoulAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void USoulAttributeSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetSoulsAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxSouls());
	}
}
