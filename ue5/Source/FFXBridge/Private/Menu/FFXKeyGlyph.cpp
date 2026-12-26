#include "Menu/FFXKeyGlyph.h"

#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Engine/GameInstance.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "Input/FFXKeyGlyphs.h"
#include "Input/FFXKeyNames.h"
#include "Menu/FFXText.h"

void UFFXKeyGlyph::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    Picture = WidgetTree->ConstructWidget<UImage>();
    Name = UFFXText::Make(*this);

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

void UFFXKeyGlyph::SetHeight(float InHeight)
{
    Height = InHeight;
    Refresh();
}

void UFFXKeyGlyph::SetNameGap(float Gap)
{
    CastChecked<UHorizontalBoxSlot>(Name->Slot)->SetPadding(FMargin(0.0f, 0.0f, Gap, 0.0f));
}

void UFFXKeyGlyph::Refresh()
{
    UFFXKeyGlyphs* Glyphs = UGameInstance::GetSubsystem<UFFXKeyGlyphs>(GetGameInstance());
    const FSlateBrush* Brush = Key.IsValid() && Glyphs ? Glyphs->Find(Key) : nullptr;
    if (Brush)
    {
        FSlateBrush Sized = *Brush;
        Sized.ImageSize = Brush->ImageSize * Height / UFFXKeyGlyphs::Height;
        Picture->SetBrush(Sized);
    }
    Name->SetText(FFXKeyNames::NameOf(Key));

    SetVisibility(Key.IsValid() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    Picture->SetVisibility(Brush ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    Name->SetVisibility(Brush ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}
