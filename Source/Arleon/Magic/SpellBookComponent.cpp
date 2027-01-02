// Arleon — книга заклинаний.

#include "SpellBookComponent.h"
#include "GlyphCastComponent.h"

#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	UInputAction* MakeBookAction(UObject* Outer, const TCHAR* Name)
	{
		UInputAction* Action = NewObject<UInputAction>(Outer, Name);
		Action->ValueType = EInputActionValueType::Boolean;
		Action->bTriggerWhenPaused = true; // книга работает на паузе
		return Action;
	}
}

USpellBookComponent::USpellBookComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UGlyphCastComponent* USpellBookComponent::GetGlyphCast() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UGlyphCastComponent>() : nullptr;
}

void USpellBookComponent::SetupInput(UEnhancedInputComponent* Input, APlayerController* PlayerController)
{
	if (!Input)
	{
		return;
	}
	CachedController = PlayerController;

	if (!ToggleContext)
	{
		ToggleContext = NewObject<UInputMappingContext>(this, TEXT("IMC_SpellBookToggle"));
		ToggleAction = MakeBookAction(this, TEXT("IA_SpellBook"));
		ToggleContext->MapKey(ToggleAction, EKeys::B);
		ToggleContext->MapKey(ToggleAction, EKeys::Gamepad_Special_Left);

		BookContext = NewObject<UInputMappingContext>(this, TEXT("IMC_SpellBook"));
		UpAction = MakeBookAction(this, TEXT("IA_SpellBookUp"));
		DownAction = MakeBookAction(this, TEXT("IA_SpellBookDown"));
		ClearAction = MakeBookAction(this, TEXT("IA_SpellBookClear"));
		for (const FKey& Key : { EKeys::W, EKeys::Up, EKeys::MouseScrollUp, EKeys::Gamepad_DPad_Up })
		{
			BookContext->MapKey(UpAction, Key);
		}
		for (const FKey& Key : { EKeys::S, EKeys::Down, EKeys::MouseScrollDown, EKeys::Gamepad_DPad_Down })
		{
			BookContext->MapKey(DownAction, Key);
		}
		BookContext->MapKey(ClearAction, EKeys::X);
		BookContext->MapKey(ClearAction, EKeys::Delete);
		BookContext->MapKey(ClearAction, EKeys::Gamepad_FaceButton_Top);

		const FKey SlotKeys[3] = { EKeys::One, EKeys::Two, EKeys::Three };
		const FKey PadKeys[3] = { EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right };
		for (int32 i = 0; i < 3; ++i)
		{
			UInputAction* Action = MakeBookAction(this, *FString::Printf(TEXT("IA_SpellBookSlot%d"), i + 1));
			BookContext->MapKey(Action, SlotKeys[i]);
			BookContext->MapKey(Action, PadKeys[i]);
			SlotActions.Add(Action);
		}
	}

	Input->BindActionInstanceLambda(ToggleAction, ETriggerEvent::Started, [this](const FInputActionInstance&) { Toggle(); });
	Input->BindActionInstanceLambda(UpAction, ETriggerEvent::Started, [this](const FInputActionInstance&) { MoveSelection(-1); });
	Input->BindActionInstanceLambda(DownAction, ETriggerEvent::Started, [this](const FInputActionInstance&) { MoveSelection(1); });
	Input->BindActionInstanceLambda(ClearAction, ETriggerEvent::Started, [this](const FInputActionInstance&) { ClearSelectedFromFavorites(); });
	for (int32 i = 0; i < SlotActions.Num(); ++i)
	{
		Input->BindActionInstanceLambda(SlotActions[i].Get(), ETriggerEvent::Started, [this, i](const FInputActionInstance&) { AssignSelectedToSlot(i); });
	}

	if (PlayerController)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(ToggleContext, 10);
		}
	}
}

void USpellBookComponent::Toggle()
{
	bOpen ? Close() : Open();
}

void USpellBookComponent::Open()
{
	UGlyphCastComponent* GlyphCast = GetGlyphCast();
	if (bOpen || !GlyphCast || GlyphCast->GetState() != EGlyphCastState::Idle)
	{
		return; // во время начертания книгу не открыть
	}

	Refresh();
	Selected = FMath::Clamp(Selected, 0, FMath::Max(0, Spells.Num() - 1));
	bOpen = true;
	UGameplayStatics::SetGamePaused(this, true);

	if (CachedController)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(CachedController->GetLocalPlayer()))
		{
			// Выше всех: 1/2/3 и W/S внутри книги не доходят до игры.
			Subsystem->AddMappingContext(BookContext, 100);
		}
	}
}

void USpellBookComponent::Close()
{
	if (!bOpen)
	{
		return;
	}
	bOpen = false;
	UGameplayStatics::SetGamePaused(this, false);
	if (CachedController)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(CachedController->GetLocalPlayer()))
		{
			Subsystem->RemoveMappingContext(BookContext);
		}
	}
}

void USpellBookComponent::Refresh()
{
	if (const UGlyphCastComponent* GlyphCast = GetGlyphCast())
	{
		GlyphCast->GetSpellList(Spells);
	}
}

void USpellBookComponent::MoveSelection(int32 Delta)
{
	if (!bOpen || Spells.Num() == 0)
	{
		return;
	}
	Selected = (Selected + Delta + Spells.Num()) % Spells.Num();
}

void USpellBookComponent::SetFeedback(const FString& Text)
{
	Feedback = Text;
	FeedbackTime = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
}

void USpellBookComponent::AssignSelectedToSlot(int32 SlotIndex)
{
	UGlyphCastComponent* GlyphCast = GetGlyphCast();
	if (!bOpen || !GlyphCast || !Spells.IsValidIndex(Selected))
	{
		return;
	}
	const TCHAR* Keys[3] = { TEXT("1"), TEXT("2"), TEXT("3") };
	if (!GlyphCast->IsFavoriteSlotOpen(SlotIndex))
	{
		SetFeedback(FString::Printf(TEXT("Слот %s ещё закрыт"), Keys[FMath::Clamp(SlotIndex, 0, 2)]));
		return;
	}
	const FSoulSpellInfo& Spell = Spells[Selected];
	if (!Spell.bAvailable)
	{
		SetFeedback(FString::Printf(TEXT("«%s»: ещё не открыты все руны"), *Spell.DisplayName.ToString()));
		return;
	}

	// Одно заклинание — в одном слоте: из старого слота убираем.
	for (int32 i = 0; i < 3; ++i)
	{
		if (i != SlotIndex && GlyphCast->GetFavoriteSpell(i) == Spell.Key)
		{
			GlyphCast->SetFavoriteSpell(i, NAME_None);
		}
	}
	GlyphCast->SetFavoriteSpell(SlotIndex, Spell.Key);
	SetFeedback(FString::Printf(TEXT("%s → %s"), *Spell.DisplayName.ToString(), Keys[SlotIndex]));
}

void USpellBookComponent::ClearSelectedFromFavorites()
{
	UGlyphCastComponent* GlyphCast = GetGlyphCast();
	if (!bOpen || !GlyphCast || !Spells.IsValidIndex(Selected))
	{
		return;
	}
	for (int32 i = 0; i < 3; ++i)
	{
		if (GlyphCast->GetFavoriteSpell(i) == Spells[Selected].Key)
		{
			GlyphCast->SetFavoriteSpell(i, NAME_None);
			SetFeedback(FString::Printf(TEXT("%s убрано из избранного"), *Spells[Selected].DisplayName.ToString()));
		}
	}
}
