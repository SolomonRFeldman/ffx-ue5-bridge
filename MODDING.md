# Make a mod

Clone or check out the version you want to target, and [build it](BUILD.md):

```powershell
# a new clone
git clone --branch v0.2.0 https://github.com/SolomonRFeldman/ffx-ue5-bridge.git

# or in a clone you already have
git fetch --tags
git checkout v0.2.0
```

A mod is an Unreal plugin. To make one:

1. Create `ue5/Mods/MyMod/MyMod.uplugin`:

   ```json
   {
     "FileVersion": 3,
     "Version": 1,
     "VersionName": "0.1.0",
     "FriendlyName": "My Mod",
     "Description": "What it does.",
     "CreatedBy": "Me",
     "CanContainContent": true,
     "EnabledByDefault": false,
     "Plugins": []
   }
   ```

2. Add `MyMod` on a line of its own in `ue5/Mods/loadorder`. Make the file if it isn't there.
3. Open the project and turn the mod on in Edit > Plugins.
4. Make its content in the mod's own folder in the Content Browser.
5. (Optional) Add the Fahrenheit side of your mod to `ue5/Mods/MyMod/Fahrenheit`.

# Build Mod

1. Turn the mod off in Edit > Plugins and close the editor. Package the game, once per version:

   ```powershell
   .\ue5-tools\package.ps1 -Version 0.2.0 -Configuration Shipping
   ```

2. Build the mod, and put it in your installed game:

   ```powershell
   .\ue5-tools\build_mod.ps1 -Mod MyMod -Release 0.2.0 -InstallTo "<Fahrenheit>"
   ```

3. Enable the mod in Fahrenheit's launcher, and play.
