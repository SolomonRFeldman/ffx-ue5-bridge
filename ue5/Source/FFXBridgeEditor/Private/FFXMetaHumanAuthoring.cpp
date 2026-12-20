#include "FFXMetaHumanAuthoring.h"

#include "FFXMetaHumanFolders.h"
#include "FFXMetaHumanSkeleton.h"
#include "Features/IModularFeatures.h"
#include "Framework/Notifications/NotificationManager.h"
#include "MetaHumanCharacter.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Widgets/Notifications/SNotificationList.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXMetaHumanAuthoring)

namespace
{
    // Bot: Creator remembers a tool's settings by the character's name, so another mod's character of that name would build into
    // this one's folders. Each character keeps its own anyway.
    void ForgetBuildFolders()
    {
        const UClass* Assembly = FindObjectChecked<UClass>(nullptr, TEXT("/Script/MetaHumanCharacterEditor.MetaHumanCharacterEditorPipelineToolProperties"));
        for (const TCHAR* Folder : { TEXT("RootDirectory"), TEXT("CommonDirectory") })
        {
            FindFProperty<FProperty>(Assembly, Folder)->SetMetaData(TEXT("TransientToolProperty"), TEXT("true"));
        }
    }
}

void UFFXMetaHumanAuthoring::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    ForgetBuildFolders();
    Skeleton = MakeShared<FFFXMetaHumanSkeleton>();
    IModularFeatures::Get().RegisterModularFeature(IMetaHumanCharacterBuildExtender::FeatureName, Skeleton.Get());
    Opening = Collection.InitializeDependency<UAssetEditorSubsystem>()->OnAssetEditorRequestedOpen().AddUObject(this, &UFFXMetaHumanAuthoring::OnOpening);
}

void UFFXMetaHumanAuthoring::Deinitialize()
{
    IModularFeatures::Get().UnregisterModularFeature(IMetaHumanCharacterBuildExtender::FeatureName, Skeleton.Get());
    if (UAssetEditorSubsystem* Editors = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()) Editors->OnAssetEditorRequestedOpen().Remove(Opening);
    Super::Deinitialize();
}

void UFFXMetaHumanAuthoring::OnOpening(UObject* Asset) const
{
    UMetaHumanCharacter* Character = Cast<UMetaHumanCharacter>(Asset);
    if (!Character || FFXMetaHumanFolders::UseOwnMod(*Character)) return;

    FNotificationInfo Info(INVTEXT("This MetaHuman isn't in a mod"));
    Info.SubText = INVTEXT("Assembling it copies Epic's files into the project's Content. Move it into your mod's folder first.");
    Info.ExpireDuration = 12.0f;
    FSlateNotificationManager::Get().AddNotification(Info);
}
