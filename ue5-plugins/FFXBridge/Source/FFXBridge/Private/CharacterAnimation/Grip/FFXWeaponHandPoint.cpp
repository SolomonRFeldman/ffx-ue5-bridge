#include "CharacterAnimation/Grip/FFXWeaponHandPoint.h"

#include "ActorReplacement/FFXGripStandard.h"
#include "ActorReplacement/FFXPalmFit.h"
#include "ActorReplacement/FFXPointSockets.h"
#include "CharacterAnimation/Grip/FFXGripBones.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

void FFXWeaponHandPoint::Offer(USkeletalMeshComponent& Mesh)
{
    AActor* Owner = Mesh.GetOwner();
    const UWorld* World = Mesh.GetWorld();
    if (!Owner || !World || !World->IsGameWorld()) return;

    const FName Name = FFXPointSockets::ForPoint(EFFXModelPoint::WeaponHand);
    FFFXPointSocket Authored;
    if (FFXPointSockets::FindPoint({ Owner }, Name, Authored)) return;

    const FFXGripBones::FArm& Arm = FFXGripBones::WeaponArm();
    const USkeletalMesh* Asset = Mesh.GetSkeletalMeshAsset();
    FString Error = TEXT("it shows no skeletal mesh");
    const TOptional<FFFXPalm> Palm = Asset ? FFFXPalm::OnMesh(*Asset, Arm, Error) : NullOpt;
    if (!Palm)
    {
        static TSet<FString> Reported;
        bool bReported = false;
        Reported.Add(GetPathNameSafe(Asset), &bReported);
        if (!bReported)
        {
            UE_LOG(LogTemp, Error, TEXT("[weapon-grip] %s has no %s and no palm to make one on (%s); FFX's weapons in its hand stay where FFX puts them"),
                   *Owner->GetName(), *Name.ToString(), *Error);
        }
        return;
    }

    USceneComponent* Point = NewObject<USceneComponent>(Owner, Name, RF_Transient);
    Point->SetupAttachment(&Mesh, Arm.Hand);
    Point->SetRelativeTransform(Palm->Place(FFXGripStandard::GripInPalm));
    Point->RegisterComponent();
}
