// Arleon — книга заклинаний (B): список связок с описаниями и назначение в избранное 1/2/3.
// Пока книга открыта, игра стоит на паузе. Рисует её AArleonHUD.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GlyphTypes.h"
#include "SpellBookComponent.generated.h"

class UGlyphCastComponent;
class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;
class APlayerController;

UCLASS(ClassGroup = (Arleon), meta = (BlueprintSpawnableComponent))
class USpellBookComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USpellBookComponent();

	void SetupInput(UEnhancedInputComponent* Input, APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Spell Book")
	void Toggle();

	UFUNCTION(BlueprintCallable, Category = "Spell Book")
	void Open();

	UFUNCTION(BlueprintCallable, Category = "Spell Book")
	void Close();

	UFUNCTION(BlueprintPure, Category = "Spell Book")
	bool IsOpen() const { return bOpen; }

	/** Назначить выбранное заклинание в слот избранного 0..2 (клавиши 1, 2, 3). */
	UFUNCTION(BlueprintCallable, Category = "Spell Book")
	void AssignSelectedToSlot(int32 SlotIndex);

	/** Убрать выбранное заклинание из избранного. */
	UFUNCTION(BlueprintCallable, Category = "Spell Book")
	void ClearSelectedFromFavorites();

	void MoveSelection(int32 Delta);

	const TArray<FSoulSpellInfo>& GetSpells() const { return Spells; }
	int32 GetSelectedIndex() const { return Selected; }

	/** Короткая подсказка после действия («Вихрь → E»), и когда она появилась (реальное время). */
	const FString& GetFeedback() const { return Feedback; }
	double GetFeedbackTime() const { return FeedbackTime; }

	UGlyphCastComponent* GetGlyphCast() const;

private:
	void Refresh();
	void SetFeedback(const FString& Text);

	bool bOpen = false;
	int32 Selected = 0;
	TArray<FSoulSpellInfo> Spells;
	FString Feedback;
	double FeedbackTime = -100.0;

	UPROPERTY(Transient)
	TObjectPtr<APlayerController> CachedController;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> ToggleContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> BookContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ToggleAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> UpAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DownAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ClearAction;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> SlotActions;
};
