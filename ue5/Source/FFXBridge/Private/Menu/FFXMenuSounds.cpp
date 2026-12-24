#include "Menu/FFXMenuSounds.h"

#include "Audio/FFXSoundBank.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "GameLaunch/FFXDataArchive.h"
#include "GameLaunch/FFXInstall.h"
#include "GameLaunch/FFXInstallLocator.h"
#include "Kismet/GameplayStatics.h"
#include "Settings/FFXGameUserSettings.h"
#include "Sound/SoundWavePCMBuffer.h"

namespace
{
    constexpr TCHAR CommonSoundBank[] = TEXT("ffx_data/gamedata/ps3data/sound_pc/sfx/us/0000_bank00.fsb");

    // Bot: FFX's numbers for them, in EFFXMenuSound's order. Its menus play one for a cursor that moves and a choice that is made.
    constexpr const TCHAR* SoundNames[] = {TEXT("1"), TEXT("1"), TEXT("3"), TEXT("4")};
}

void UFFXMenuSounds::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Sounds.SetNum(UE_ARRAY_COUNT(SoundNames));

    const TUniquePtr<FFXDataArchive> Archive = FFXDataArchive::Open(FFXInstallLocator::Locate().DataArchive());
    if (!Archive) return;
    const TOptional<FFXSoundBank> Bank = FFXSoundBank::Open(*Archive, CommonSoundBank);
    if (!Bank) return;
    for (int32 Index = 0; Index < Sounds.Num(); ++Index) Sounds[Index] = Bank->Read(SoundNames[Index]);
}

void UFFXMenuSounds::Play(const UUserWidget& Widget, EFFXMenuSound Sound)
{
    USoundWavePCMBuffer* Wave = UGameInstance::GetSubsystem<UFFXMenuSounds>(Widget.GetGameInstance())->Sounds[static_cast<int32>(Sound)];
    const int32 Volume = UFFXGameUserSettings::GetFFXGameUserSettings()->GetVolume(EFFXVolume::Sfx);
    if (Wave) UGameplayStatics::PlaySound2D(&Widget, Wave, Volume / static_cast<float>(UFFXGameUserSettings::FullVolume));
}
