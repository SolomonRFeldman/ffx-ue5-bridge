#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"

// Bot: Takes every key and mouse button while a key binding waits for its key: an input preprocessor registered first
// sees input before CommonUI's action router and every widget. A key counts on release, and only when it was also
// pressed while capturing, so the press that started listening isn't taken.
class FFXKeyCapture : public IInputProcessor
{
public:
    explicit FFXKeyCapture(TFunction<void(const FKey&)> InOnKey) : OnKey(MoveTemp(InOnKey)) {}

    virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

    virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
    {
        if (!InKeyEvent.IsRepeat()) Pressed.Add(InKeyEvent.GetKey());
        return true;
    }

    virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
    {
        if (Pressed.Remove(InKeyEvent.GetKey()) > 0) OnKey(InKeyEvent.GetKey());
        return true;
    }

    virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override { return true; }
    virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override { return true; }
    virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override { return true; }
    virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override { return true; }

    virtual const TCHAR* GetDebugName() const override { return TEXT("FFXKeyCapture"); }

private:
    TFunction<void(const FKey&)> OnKey;
    TSet<FKey> Pressed;
};
