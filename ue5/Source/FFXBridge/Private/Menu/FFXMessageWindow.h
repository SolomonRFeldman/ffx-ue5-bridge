#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FFXMessageWindow.generated.h"

class FFXMenuPainter;
class UCanvasPanel;

// Bot: One line in FFX's window, over the lowest prompts in the bottom right corner. It wipes open as FFX's windows do over
// the field, and closes by itself.
UCLASS()
class UFFXMessageWindow : public UUserWidget
{
    GENERATED_BODY()

public:
    void PlaceIn(UCanvasPanel& Page);

    // Bot: In place of the message it still shows.
    void Show(const FText& InMessage);

protected:
    virtual void NativeOnInitialized() override;

private:
    float Opened() const;
    void Draw(FFXMenuPainter& Painter);

    FString Message;

    // Bot: Set as it is first drawn, so a frame that took long, as saving a picture does, doesn't skip its opening.
    TOptional<double> ShownAt;
};
