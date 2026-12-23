[Install](INSTALL.md) · [Build](BUILD.md) · [Mod](MODDING.md)

## Early Release
This is an early release of this project.
- The API is unstable and not fully thought through, expect mods built for this to break with updates
- There are bugs
- The editor GUI tooling is not fully implemented
- There is no documentation of the asset replacement systems. The project was built using an agent and therefore is currently best to develop mods against this project with one

## Overview of Features
- Mirrors the vanilla ffx display onto unreal and hides the original. It is depth tested against the UE5 scene. This powers gradual asset replacement
- Modding system that handles load order and replacement conflicts, and supports C++ modding
- Replace the lighting and static meshes of level
- Replace effects, such as spells, hit effects, or field effects like waterfalls and rainbows
- Replace actors, such as characters or treasure chests, with their position tracked, and their animations played natively in ue5 on the replacement's skeleton
- Comes with a built in retargeter that retargets "humanoid" ffx animations against Metahuman skeletons
- Comes with an Anim BP node that translates FFX facial expressions and generic babble to Metahuman expressions
- Mirrors FFX's attachment points, so things like weapons and spheres get placed in a replacement actor's hands
- Adds dynamic IK to help replacement humanoids with slightly different proportions, land their hands on their original target
- Levels have their vanilla light dynamically translated to UE5 so replacement actors are lit and blend in with the scene, even if a level hasn't been reworked
- Levels have their wind dynamically translated into UE5, so things like cloth and foliage bob in the wind like vanilla cloth does
- Replace animations
- Has a UE5 native pause and settings menu, that is moddable, and can contain mod configuration
- Forwards sounds to the UE5 application, with configurable sound mixing. Sounds are not replaceable yet
- Forwards input from UE5 to FFX. Can rebind keys through UE5
- Bare-bones editor tooling such as the ability to preview a level as you replace it, or an actors and effects catalog
- Dynamically pull FFX actors, with their original geometry and textures, into the UE5 renderer. Set different materials on different sections of the pulled in mesh

### Not Supported Right Now
- Replacing sounds, movies, the UI, and menus
- FFX-2

## Contact

Email: `ffxue5bridge@gmail.com`

## License

Copyright (C) 2026 Solomon Raphael Feldman. Licensed under the GNU GPL, version 3 or later, with the additional
permissions in [EXCEPTIONS.md](EXCEPTIONS.md). See [LICENSE](LICENSE).

## Notices

FINAL FANTASY X|X-2 HD Remaster © 2001, 2003, 2019 SQUARE ENIX CO., LTD. All Rights Reserved. FFX-UE5 Bridge is not
affiliated with SQUARE ENIX CO., LTD. in any way.

FFX-UE5 Bridge uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United
States of America and elsewhere.

Unreal® Engine, Copyright 1998 – 2026, Epic Games, Inc. All rights reserved.

The licenses of the third-party software in the packaged game are in its `Licenses` folder.
