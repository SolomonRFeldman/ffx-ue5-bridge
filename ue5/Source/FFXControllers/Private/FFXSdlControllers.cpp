#include "FFXSdlControllers.h"

#include "FFXControllersLog.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"

THIRD_PARTY_INCLUDES_START
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_stdinc.h>
THIRD_PARTY_INCLUDES_END

namespace
{
    // Bot: Rumble outlives its last send only this long, so a hung game doesn't leave a controller shaking.
    constexpr uint32 RumbleMilliseconds = 1000;
    constexpr double RumbleResendSeconds = 0.5;

    FString LastError() { return UTF8_TO_TCHAR(SDL_GetError()); }
}

TUniquePtr<FFXSdlControllers> FFXSdlControllers::Start()
{
    // Bot: SDL3.dll is delay-loaded, and Windows doesn't look for it beside the project's modules in the editor.
    const FString Path = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Binaries/Win64/SDL3.dll")));
    void* Library = FPlatformProcess::GetDllHandle(*Path);
    if (!Library)
    {
        UE_LOG(LogFFXControllers, Error, TEXT("No controller works: %s couldn't be loaded."), *Path);
        return nullptr;
    }

    // Bot: UE5 decides what input an unfocused window gets. "auto" leaves a Bluetooth PlayStation controller in the
    // simple mode other programs read until it first rumbles.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_ENHANCED_REPORTS, "auto");
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
    {
        UE_LOG(LogFFXControllers, Error, TEXT("No controller works: SDL couldn't start: %s"), *LastError());
        FPlatformProcess::FreeDllHandle(Library);
        return nullptr;
    }

    // Bot: Polled instead; nothing empties SDL's event queue.
    SDL_SetGamepadEventsEnabled(false);
    SDL_SetJoystickEventsEnabled(false);
    return TUniquePtr<FFXSdlControllers>(new FFXSdlControllers(Library));
}

FFXSdlControllers::~FFXSdlControllers()
{
    Controllers.Empty();
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    FPlatformProcess::FreeDllHandle(Library);
}

void FFXSdlControllers::Poll()
{
    SDL_UpdateGamepads();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    CloseDisconnected();
    OpenConnected();

    Merged = FFXControllerState();
    for (const TPair<uint32, TUniquePtr<FFXSdlController>>& Each : Controllers)
    {
        if (Each.Value->Read()) Use(Each.Key);
        Merged.Merge(Each.Value->GetState());
    }

    const bool bRumbling = RumbleLarge > 0.0f || RumbleSmall > 0.0f;
    if (bRumbling && FPlatformTime::Seconds() - RumbleSentSeconds > RumbleResendSeconds) SendRumble();
}

void FFXSdlControllers::CloseDisconnected()
{
    for (auto It = Controllers.CreateIterator(); It; ++It)
    {
        if (It.Value()->IsConnected()) continue;
        UE_LOG(LogFFXControllers, Log, TEXT("%s disconnected"), *It.Value()->Name());
        It.RemoveCurrent();
    }
    if (!Controllers.Contains(LastUsed)) LastUsed = Controllers.IsEmpty() ? 0 : Controllers.CreateConstIterator().Key();
}

void FFXSdlControllers::OpenConnected()
{
    int Count = 0;
    SDL_JoystickID* Ids = SDL_GetGamepads(&Count);
    for (int Index = 0; Index < Count; ++Index)
    {
        const uint32 Id = Ids[Index];
        if (Controllers.Contains(Id) || Refused.Contains(Id)) continue;

        SDL_Gamepad* Gamepad = SDL_OpenGamepad(Id);
        if (!Gamepad)
        {
            UE_LOG(LogFFXControllers, Error, TEXT("%s couldn't be opened: %s"), UTF8_TO_TCHAR(SDL_GetGamepadNameForID(Id)), *LastError());
            Refused.Add(Id);
            continue;
        }

        const FFXSdlController& Opened = *Controllers.Add(Id, MakeUnique<FFXSdlController>(*Gamepad));
        UE_LOG(LogFFXControllers, Log, TEXT("%s connected (%04x:%04x, %s, %s)"), *Opened.Name(), SDL_GetGamepadVendor(Gamepad),
               SDL_GetGamepadProduct(Gamepad), *Opened.Model().ToString(), UTF8_TO_TCHAR(SDL_GetGamepadPath(Gamepad)));
        if (LastUsed == 0) LastUsed = Id;
    }
    SDL_free(Ids);
}

void FFXSdlControllers::Use(uint32 Id)
{
    if (LastUsed == Id) return;
    if (const TUniquePtr<FFXSdlController>* Before = Controllers.Find(LastUsed)) (*Before)->Rumble(0.0f, 0.0f, 0);
    LastUsed = Id;
    SendRumble();
}

FName FFXSdlControllers::GetModel() const
{
    const TUniquePtr<FFXSdlController>* Used = Controllers.Find(LastUsed);
    return Used ? (*Used)->Model() : NAME_None;
}

void FFXSdlControllers::SetRumble(float Large, float Small)
{
    if (Large == RumbleLarge && Small == RumbleSmall) return;
    RumbleLarge = Large;
    RumbleSmall = Small;
    SendRumble();
}

void FFXSdlControllers::SendRumble()
{
    RumbleSentSeconds = FPlatformTime::Seconds();
    if (const TUniquePtr<FFXSdlController>* Used = Controllers.Find(LastUsed)) (*Used)->Rumble(RumbleLarge, RumbleSmall, RumbleMilliseconds);
}
