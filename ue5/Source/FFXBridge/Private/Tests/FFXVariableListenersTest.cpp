#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "GameState/FFXSaveVariables.h"
#include "GameState/FFXVariableListeners.h"
#include "UObject/Package.h"

// Bot: A save variable is read as its type, and a listener hears of its own variable's changes alone.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFFXVariableListenersTest, "FFXBridge.GameState.VariableListeners",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFFXVariableListenersTest::RunTest(const FString& Parameters)
{
    TArray<uint8> Save = { 0xFF, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F };
    TestEqual(TEXT("UInt8"), FFXSaveVariables::Read(Save, 0, EFFXVariableType::UInt8), 0xFF);
    TestEqual(TEXT("Int8"), FFXSaveVariables::Read(Save, 0, EFFXVariableType::Int8), -1);
    TestEqual(TEXT("UInt16"), FFXSaveVariables::Read(Save, 0, EFFXVariableType::UInt16), 0xFEFF);
    TestEqual(TEXT("Int16"), FFXSaveVariables::Read(Save, 0, EFFXVariableType::Int16), -257);
    TestEqual(TEXT("Int32"), FFXSaveVariables::Read(Save, 4, EFFXVariableType::Int32), 0x3F800000);
    TestEqual(TEXT("float"), FFXSaveVariables::ReadFloat(Save, 4), 1.0f);

    FFFXVariableListeners Listeners;
    TArray<FString> Heard;
    FDelegateHandle Second;
    const UObject* Owner = GetTransientPackage();
    Listeners.Add(Save, 2, EFFXVariableType::UInt8, Owner, [&](int32 Value, int32 Previous)
    {
        Heard.Add(FString::Printf(TEXT("first %d from %d"), Value, Previous));
        Listeners.Remove(Second);
    });
    Second = Listeners.Add(Save, 2, EFFXVariableType::UInt8, Owner, [&](int32, int32) { Heard.Add(TEXT("second")); });

    Save[3] = 9;
    Listeners.Follow(Save, true);
    TestEqual(TEXT("another variable's change is not heard"), Heard.Num(), 0);

    Save[2] = 5;
    Listeners.Follow(Save, false);
    Listeners.Follow(Save, true);
    TestEqual(TEXT("a loaded game's change is not heard, then or later"), Heard.Num(), 0);

    Save[2] = 6;
    Listeners.Follow(Save, true);
    TestEqual(TEXT("one removed by a handler before it is no longer called"), FString::Join(Heard, TEXT("; ")), FString(TEXT("first 6 from 5")));
    return true;
}

#endif
