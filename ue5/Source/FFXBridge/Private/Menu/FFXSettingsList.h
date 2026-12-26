#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Menu/FFXSettingRow.h"
#include "FFXSettingsList.generated.h"

class UScrollBox;

// Bot: The settings menu's rows under their headings, scrolling, which unfold from the top as FFX's lists do.
UCLASS()
class UFFXSettingsList : public UUserWidget
{
    GENERATED_BODY()

public:
    // Bot: Room for the first row's number disc, which stands above its row.
    static constexpr float AboveRows = 4.0f;
    static inline const FVector2D Size{1734.0, AboveRows + 9 * UFFXSettingRow::Pitch};

    void Clear();
    void AddRow(UFFXSettingRow& Row);
    void AddHeading(const FText& Heading, float Scale);

    // Bot: Over the columns of the key rows below it.
    void AddColumnHeadings(TConstArrayView<FText> Columns);

    void Unfold();

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
    void Add(UWidget& Row);
    void ShowUnfolded(float Unfolded);

    // Bot: Rows are its own children: it moves focus between its children only, passing over nested ones.
    UPROPERTY()
    TObjectPtr<UScrollBox> Rows;

    // Bot: Unset once the rows have unfolded.
    TOptional<double> UnfoldStart;
};
