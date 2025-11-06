# Mesh404

A safe horror game prototype with a faux desktop, creepy mini-games, and sandboxed file puzzles.

Inspiration
- Kinito-inspired: This project is inspired by Kinito/KinitoPET concepts with similar functionalities, but it is not a fork of kinitopet and shares no code with it.

Important safety notes
- This project only writes files inside a sandbox at %LOCALAPPDATA%/Mesh404. It will NOT touch arbitrary system locations.
- Any “adware” is purely cosmetic UI inside the emulator; nothing is downloaded or installed on your machine.

Features
- C++ (Direct3D 11) core renderer in a DLL
- C# WPF UI hosting the renderer, splash screen, faux desktop with windows/apps
- Fake Internet Explorer using WebView2 that loads local HTML to simulate browsing
- Sandboxed file puzzle: generates .txt files in the sandbox folder as part of progression
- Procedural 3D assets (rotating cube) and scene transitions
- Data saving under %LOCALAPPDATA%/Mesh404

Prerequisites
- Windows 10/11
- Visual Studio 2022 with Desktop development with C++ workload (includes Windows 10/11 SDK)
- CMake 3.22+
- .NET SDK 8.0+

Build
1) Build the native C++ core DLL
   - Create a build directory and build in Release (recommended):
     - PowerShell:
       cmake -S Mesh404.Core -B build/core -DCMAKE_BUILD_TYPE=Release
       cmake --build build/core --config Release
   - Output: build/core/Release/Mesh404.Core.dll

2) Build and run the WPF app
   - Restore and build:
     - PowerShell:
       dotnet build Mesh404.App -c Release
   - Run:
       dotnet run --project Mesh404.App -c Release

Notes
- On first run, the app will create the sandbox folder here:
  %LOCALAPPDATA%/Mesh404
- To view the generated puzzle files, use the Files app inside the faux desktop, or open the folder from Settings.
- If WebView2 runtime is not installed, install Microsoft Edge WebView2 Runtime from Microsoft.

Structure
- Mesh404.Core: C++ Direct3D 11 renderer (DLL)
- Mesh404.App: C# WPF UI hosting the core and the faux desktop
- Mesh404.App/Assets/Web: Local HTML for fake browsing
