#pragma once

#include "CoreMinimal.h"
#include "PostProcess/FFXScreenFilter.h"

// Tracks the cover a fade filter puts over the frame.
class FFXBRIDGE_API FFXScreenFade
{
public:
    void Handle(const FFXScreenFilter& Filter);
    void Tick(float DeltaSeconds);

    FLinearColor Cover() const { return FLinearColor(Colour.R, Colour.G, Colour.B, Alpha); }

private:
    FLinearColor Colour = FLinearColor::Black;

    float Alpha = 0.0f;
    float FromAlpha = 0.0f;
    float ToAlpha = 0.0f;
    float Elapsed = 0.0f;
    float Duration = 0.0f;
};
