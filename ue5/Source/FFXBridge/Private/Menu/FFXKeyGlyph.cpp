#include "Menu/FFXKeyGlyph.h"

#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "Input/FFXKeyGlyphs.h"
#include "Input/FFXKeyNames.h"
#include "Styling/CoreStyle.h"

void UFFXKeyGlyph::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    Picture = WidgetTree->ConstructWidget<UImage>();
    Name = WidgetTree->ConstructWidget<UTextBlock>();
    Name->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 18));

    UHorizontalBox* Box = WidgetTree->ConstructWidget<UHorizontalBox>();
    for (UWidget* Each : TArray<UWidget*>{Picture, Name}) Box->AddChildToHorizontalBox(Each)->SetVerticalAlignment(VAlign_Center);
    WidgetTree->RootWidget = Box;

    if (UInputDeviceSubsystem* Devices = UInputDeviceSubsystem::Get())
    {
        Devices->OnInputHardwareDeviceChangedNative.AddWeakLambda(this, [this](FPlatformUserId, FInputDeviceId) { Refresh(); });
    }
    Refresh();
}

void UFFXKeyGlyph::SetKey(const FKey& InKey)
{
    if (Key == InKey) return;
    Key = InKey;
    Refresh();
}

void UFFXKeyGlyph::Refresh()
{
    UFFXKeyGlyphs* Glyphs = UGameInstance::GetSubsystem<UFFXKeyGlyphs>(GetGameInstance());
    const FSlateBrush* Brush = Key.IsValid() && Glyphs ? Glyphs->Find(Key) : nullptr;
    if (Brush) Picture->SetBrush(*Brush);
    Name->SetText(FFXKeyNames::NameOf(Key));

    SetVisibility(Key.IsValid() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    Picture->SetVisibility(Brush ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    Name->SetVisibility(Brush ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}
