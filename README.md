# Space Giraffe VR and Gridrunner Revolution VR

I run the original Windows Steam games on Steam Frame through Proton Experimental ARM64. Each mod uses a Direct3D 9 wrapper to draw the stereo views and pass your controller input to the game. They share the OpenXR and DXVK code.

- **Motion-tracked steering:** Sweep the right controller along the rim to move the claw in Space Giraffe, or point across the playfield to move the ship in Gridrunner Revolution.
- **Volumetric 3D effects:** Both mods reconstruct particle depth and render the effects separately for each eye. Space Giraffe’s ribbons and light trails extend into the space around the web; Gridrunner’s sparks and explosions spread in front of and behind the playfield.

## What you'll need

Use a Steam account that owns the game you're setting up. I built against these Windows versions. The hashes are SHA-256 of the executables.

| Game | Steam app | Executable and hash |
|---|---|---|
| Space Giraffe 1.104, build 3679 | 27800 | `SpaceGiraffePC.exe` `b8bfad61c1d4560134dbfc7f49b281af1656082d650b531eb656069ec8b9b305` |
| Gridrunner Revolution | 27810 | `GridRunnerRev_PC.exe` `0236b84859e8e0e0aa8dcdf9a746571abfb888c30d3ec00f346d36e32dca05d4` |

## Build on Windows

I use Visual Studio Build Tools 2019 with x86 C++, the Windows 10 SDK with FXC, CMake 3.21 or newer and Python 3.9 or newer. From PowerShell in the checkout run

```powershell
cmake -S . -B build -G "Visual Studio 16 2019" -A Win32
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --component Frame --prefix "$PWD/package"
```

CMake downloads the pinned helpers and Khronos sources into the build directory. To run just the camera and controller checks on Linux, configure with `cmake -S . -B build-host -DHOST_TESTS_ONLY=ON`, then run `cmake --build build-host` and `ctest --test-dir build-host`.

## Install on Steam Frame

Copy the mod folder you want from `package/` into `~/devkit-game/`. Leave the original Steam installation intact. Copy these files from it into the mod folder beside `d3d9.dll`.

| Folder | Files and directories |
|---|---|
| `SpaceGiraffeVR` | `SpaceGiraffePC.exe`, `SpaceGiraffePC.exe.manifest`, `Acid-Mix.chunk`, `chunk.chunk` and `media/` |
| `GridrunnerRevolutionVR` | `GridRunnerRev_PC.exe`, `GridRunnerRev_PC.exe.manifest`, `chunk.chunk` and `Media/` |

Make `launch.sh` executable in each folder. Add the game's executable as a non-Steam VR shortcut. Enable Steam Play with `proton-experimental-arm64`. For launch options enter the full path to that folder's `launch.sh` followed by a space and `%command%`. Stay signed in to Steam. I use 120 Hz for each game.

Space Giraffe starts in Acid-Mix. Set `flavour = nuxx` in `sg_helper.txt` for Nuxx. Gridrunner picks English at launch. Hold Shift to keep the language picker.

## Controls

| Control | Space Giraffe | Gridrunner Revolution |
|---|---|---|
| Right controller | Sweep across the near rim to choose a lane | Point at a spot on the board to steer there |
| Left stick | Steer or navigate | Move or navigate |
| A | Start or select | Confirm |
| View | Recentre | Recentre |
| B and Menu | Follow the game's pad prompts | Back and Start |
| Right stick and triggers | Follow the game's pad prompts | From level 4, aim and switch ships |

The left stick takes over immediately. Centre it and sweep again to go back to pointing. In Gridrunner the D-pad also takes over. Pointing outside the board stops hand steering.

For a Windows desktop check I configure a separate Space Giraffe build with `-DSG_PREVIEW=ON -DSG_TEST=ON`. Copy `SpaceGiraffe/Release/d3d9.dll` from that build and `SpaceGiraffe/sg_helper.example` from the checkout into a separate copy of the game. Rename the example to `sg_helper.txt`. Set `SG_CAPTURE=1` and run `SpaceGiraffePC.exe` for the scripted stereo capture. The preview uses fixed views.

[Rendering notes](docs/VR_ARCHITECTURE.md) cover the camera and particle effects.

## Credits and licence

Jeff Minter and Llamasoft made the games. Thanks to [Tempest Collection](https://github.com/jedeyesniv-art/Tempest-Collection) for the Space Giraffe helper and [Gridrunner Collection](https://github.com/jedeyesniv-art/Gridrunner-Collection) for the Gridrunner helper.

My code is [MIT](LICENSE). See [third-party notices](THIRD_PARTY.md) for the sources and pins.
