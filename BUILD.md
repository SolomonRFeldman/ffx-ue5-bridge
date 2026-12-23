# Requirements

- [FINAL FANTASY X/X-2 HD Remaster](https://store.steampowered.com/app/359870/) on Steam
- [.NET 11 SDK](https://dotnet.microsoft.com/download/dotnet/11.0), and its .NET Runtime for x86
- Unreal Engine 5.8.4, from the Epic Games Launcher
- Visual Studio, [set up for Unreal Engine](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine), with its C++ Clang tools
- [PowerShell 7](https://learn.microsoft.com/powershell/scripting/install/install-powershell-on-windows)

# Build

In PowerShell 7:

```powershell
git clone https://github.com/SolomonRFeldman/ffx-ue5-bridge.git
cd ffx-ue5-bridge
.\build.ps1
```

Run `fahrenheit\fhstart.exe` and set **Path to Game** to your FFX folder.

Then open `ue5/FFXUE5Bridge.uproject`. The editor starts FFX; press Play to see it.
