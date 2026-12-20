"""Bot: The assets kept as text in ContentSource, by kind."""
ANIM_BLUEPRINTS = (
    "/Game/FFX/Animation/ABP_FFXModel",
    "/Game/FFX/Animation/ABP_FFXMetaHuman",
    "/Game/FFX/Animation/ABP_FFXMetaHumanFace",
)
METAHUMAN_SKELETON = "/Game/MetaHumans/Common/Female/Medium/NormalWeight/Body/metahuman_base_skel"
HUMANOID_RIG = "/Game/FFX/Retargeting/IK_FFX_Humanoid"
RETARGETERS = (
    "/Game/FFX/Retargeting/IK_FFX_Humanoid_Retargeter",
    "/Game/FFX/Retargeting/IK_FFX_Doll_Retargeter",
    "/Game/FFX/Retargeting/IK_FFX_NPC_Retargeter",
)
# Bot: Loaded first: a retargeter drops its chain settings when its target rig isn't loaded.
METAHUMAN_RIG = "/MetaHumanCharacter/Animation/Retargeting/IK_MH_IKRig"
