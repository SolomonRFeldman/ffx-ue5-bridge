# Phyre clusters (`*.dae.phyre`)

Notes on what a `*.dae.phyre` mesh cluster actually contains, gathered empirically rather than
guessed.

## What a cluster is

A `.phyre` file is a serialized Phyre "cluster" (`PCluster`, `petypes.cs`) - a self-describing
object graph, not a hand-rolled binary format. `FhPhyreLoaderModule.cluster_load` (`peloader.cs`)
doesn't parse this format itself: it asks the game's own `ClusterManager::loadPCluster` to
deserialize the file, then `PApplication::FixupClusters` to resolve any cross-references, and
hands back a live, fully-populated `PCluster*`. Every downstream field read (`PMesh`,
`PMeshInstance`, `PMaterial`, ...) is just a pointer cast onto memory the game itself built - no
custom deserializer needed for any Phyre asset type, mesh or otherwise.

A cluster groups its contained objects into `PInstanceList`s, one per distinct type, threaded
through `PCluster._0x1C_instance_lists`. Each list's type name lives at
`PInstanceList._0x08_free_list._0x10_name`. Prior consumers only ever filtered for
`"PMeshInstance"`/`"PMesh"` - nothing else in a cluster had been inventoried until now.

## Instance list survey (confirmed 2026-08-02)

A one-off diagnostic walked every distinct instance-list type name across 62 sampled
`*.dae.phyre` clusters
(`fahrenheit/logs/20260802_031908/Fahrenheit.Runtime.FhMeshExtractorModule.log`).
7 distinct shapes were found:

| Count | Example | Instance list types | Interpretation |
|---|---|---|---|
| 1 | `chr/pc/c001` (Tidus) | `PAssetReference, PAssetReferenceImport, PCameraOrthographic, PCameraPerspective, PDataBlock, PMaterial, PMatrix4, PMesh, PMeshInstance, PMeshInstanceBounds, PMeshInstanceSegmentContext, PMeshSegment, PNode, PParameterBuffer, PSamplerState, PShaderParameterDefinition, PSkeletonJointBounds, PSkinBoneRemap, PString, PVertexStream, PWorldMatrix` | Full skinned character: geometry + materials + skeleton (`PSkeletonJointBounds`/`PSkinBoneRemap`) + baked-in preview cameras. **No animation-related type anywhere in this set.** |
| 1 | `chr/obj/f057` | `PAssetReference, PDataBlock, PMatrix4, PMesh, PMeshInstance, PMeshInstanceBounds, PMeshInstanceSegmentContext, PMeshSegment, PNode, PSkeletonJointBounds, PSkinBoneRemap, PString, PVertexStream, PWorldMatrix` | Skinned prop/object - has a skeleton like a character, but no `PMaterial`/`PParameterBuffer`/`PSamplerState`/`PShaderParameterDefinition` (simpler/shared shading, no per-object material params) and no cameras. |
| 12 | `chr/mon/m143` and 11 other monsters | `PAssetReference, PAssetReferenceImport, PDataBlock, PMaterial, PMesh, PMeshInstance, PMeshInstanceBounds, PMeshInstanceSegmentContext, PMeshSegment, PNode, PParameterBuffer, PSamplerState, PShaderParameterDefinition, PVertexStream, PWorldMatrix` | Same as c001 minus the skeleton types (`PSkeletonJointBounds`/`PSkinBoneRemap`) and cameras - these particular monster models are unrigged geometry. |
| 1 | `btlmap/bika/bika04_a` | `PAssetReference, PCameraOrthographic, PCameraPerspective, PNode, PWorldMatrix` | Camera-rig-only cluster, no mesh at all. |
| 3 | `btlmap/kami/kami03_a` and 2 others | `PAssetReference, PCameraPerspective, PNode, PWorldMatrix` | Same, perspective camera only. |
| 1 | `map/dome/dome05` | `PAssetReference, PAssetReferenceImport, PCameraPerspective, PMaterial, PNode, PParameterBuffer, PSamplerState, PShaderParameterDefinition, PWorldMatrix` | Materials + camera, no mesh - likely a lighting/material reference cluster. |
| 43 | `chr/mon/m999` and 42 others | *(empty)* | No instance lists at all - placeholder/stub clusters (`m999` is FFX's known debug dummy monster). |

**None of the 62 sampled clusters contain `PAnimationClip`, `PAnimationSet`,
`PAnimationClipBinding`, `PAnimationController`, or any other `Phyre::PAnimation::*` type.**
This rules out the hypothesis that a character's animation clips are bundled into the same
cluster as its mesh (unlike sibling textures, which *are* cross-referenced from the mesh
cluster - see `enumerate_sibling_texture_cluster_paths`). Wherever animation clips live, it's a
separate file this survey hasn't located yet - `chr/skl/kNNN/` (shared skeleton folders) remains
the most promising unexplored lead, though the `.dae.phyre` files found there so far only carry
the same mesh/skeleton types as above, not animation ones.

## Types already structurally mapped

Every type in the table above already has a field-offset struct in `petypes.cs` (hand-verified)
or `petypes.g.cs` (source-generated from the game's own class descriptors - see that file's
header comment for how, and note its fields are commented out until manually verified and moved
to `petypes.cs`). Nothing here required new reverse engineering to name; the survey only needed a
list of *which* of the already-known types actually show up together in a mesh cluster.

## Related: animation types are already mapped too, just not sourced from here

`petypes.g.cs` already carries a full, source-generated field layout for the entire
`Phyre::PAnimation` namespace - `PAnimationClip` (`m_channels`, `m_constantChannels`, `m_binding`,
`m_name`), `PAnimationChannel` (`m_times` + `m_valueKeys`, i.e. a keyframe time array and a
parallel value array), `PAnimationChannelTarget` (`m_name` - likely the target bone/property name -
plus `m_type`/`m_index`), and the rest of the clip/channel/binding graph. None of this came from a
`.dae.phyre` cluster (see above) - it's static, from the class descriptor generation pass - but it
means that once the actual animation-clip file is located, decoding it is a struct-field read, not
a new binary format to reverse-engineer from scratch.

## Which PMeshInstance fields are actually populated (measured 2026-08-16)

Read live at the `renderMeshInstance` hook (`FFX.exe` RVA `0x1B9C30`) across 185 instances: the
title screen, Besaid 02 and one character. `petypes.g.cs` names far more fields than the shipping
build fills in, so this records which ones carry signal.

**Usable:**

| field | offset | what it says |
|---|---|---|
| `m_objID` | `+0x58` | per-scene slot index (`0x00`-`0x0E` on bsil02) for registered map objects; **`0xCDCDCDCD` on runtime clones**, which is how every skinned actor is drawn |
| `m_animCt` | `+0x30` | non-zero on animated map objects |
| `m_animID0..3` | `+0x34` | distinct per animated object (0-5 on bsil02) |
| `m_mimeCt` | `+0x44` | morph count; tracks `m_animCt` exactly |
| `m_dynamicMeshInstance` | `+0x18` | non-null on the same animated set, plus on clones |
| `m_dObjFlag` | `+0x54` | `0x1` on the animated set, `0x100` on one group of four, else 0 - authored, not yet decoded |
| `m_localToWorldMatrix` | `+0x04` | pointer to a `PMatrix4x3`; hash it to detect rigid motion in one frame |

**Dead - read zero on all 185, so do not build on them:** `m_currentPose` (`+0x08`) is zero *even on
a skinned character*, which was the control; `m_DObjKind` (`+0x4C`), `m_RotType` (`+0x50`) and
`m_flags` (`+0x6C`) are zero everywhere.

Of bsil02's 24 map instances, 6 carry `animCt`/`mimeCt`/`dynamicMesh` together and 18 carry none;
no map instance's transform moved, while the character's and six unresolved actors' did. So
"is this geometry static" is answerable per draw from the game's own bookkeeping, without watching
vertices over time.

Two traps. `m_name` reads back missing its first character (`cene0layer13Shape` for
`scene0layer13Shape`), so never match it against a literal. And instance pointers sit above 2GB -
compare them as `nuint`, because `nint` makes them negative and any `>= 0x10000` guard silently
rejects every real object.
