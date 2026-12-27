<div align="center">

# OutRun 2 SP SDX Recomp

**Two players. One PC. One more race.**

Race a friend in horizontal or vertical split-screen, chase your own ghost, or take the coastal route with your own music on the radio.

**[Download RC4 for Windows x64](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/releases/download/v0.8.0-rc4/SDX-Portable-win64-0.8.0-rc4.zip)** · [Release notes and checksums](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/releases/tag/v0.8.0-rc4) · [Setup guide](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/blob/main/README.md) · [Build from source](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/blob/main/BUILD.md)

</div>

> **Bring your own OutRun 2 SP SDX 1.003 arcade files.** This unofficial Windows project builds the game locally on your PC. The download contains the setup tool and source code. You supply the original game files.

## Start a race

1. Extract the **Portable** ZIP into a short, writable folder such as `D:\Games\SDX`, separate from your arcade files. Open **Start.exe** inside the extracted SDX folder.
2. Select your extracted `or2g`, `disk0` or `Jennifer` folder. Choose **Verify** to check all 2,063 files against the supported revision.
3. Choose your display, resolution and graphics profile. Select **Build & install**. The first build downloads about 117 MB of tools and may take a few minutes.
4. Choose **Save & play** and pick **Single Player** or **Split Screen**. Press **Start** during a race to pause. Hold **Shift** when launching to reopen setup.

Use Windows 11 x64, at least 3.2 GB of free space and a current graphics driver with an OpenGL 4.5 compatibility profile and the required ARB extensions. See the [full requirements and upgrade instructions](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/blob/main/README.md).

## Pick your rivalry

| Mode | On the road |
| --- | --- |
| Split Screen | Share one display with two controllers, or let Player 2 use the keyboard. Choose side-by-side or top-and-bottom views. |
| Versus Cup | Pick driver profiles and play a best-of-three or best-of-five series. |
| Time Attack Deluxe | Save a ghost of your fastest run and compare stage times on the next attempt. |

## Make it yours

- **Graphics** — Switch between Arcade Original, Arcade Plus, Deluxe and Sunset Edition. Adjust TAA, reflections, car shadows and CRT shaders from the pause menu.
- **Camera** — Tune how the camera responds to speed, then pause mid-drift and frame a shot in Photo Mode.
- **Custom Radio** — Put your tracks in `Local/Custom Radio` and switch songs while driving.
- **Display** — Choose 4K or ultrawide output. In 4K split-screen, both players share one 3840 × 2160 frame. The optional 120 Hz mode interpolates frames between 60 Hz simulation steps. Performance depends on your hardware.

## Release candidate 4

RC4 adds three TAA strengths and prepares shaders during loading to reduce start-line stutter. Testing on physical AMD and Intel GPUs is still pending. In a Windows VM, Mesa D3D12 on Microsoft Basic Render Driver passed the graphics check but failed at game launch. See [RC4 test notes](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/releases/tag/v0.8.0-rc4) for details.

[Report an issue](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/issues/new/choose) with your game mode, GPU, driver and steps to reproduce it. Remove personal paths from any log excerpts. Keep your game files, installed `Local` folder, saves and music private.

## Credits and notices

Built on [lindberghrecomp](https://github.com/lialan/lindberghrecomp) and [lindbergh-recomp-ports](https://github.com/lialan/lindbergh-recomp-ports). See the [project notices](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/blob/main/NOTICE.md) and [third-party terms](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/blob/main/THIRD-PARTY.txt).

An independent fan project with no affiliation with or endorsement from SEGA or the vehicle manufacturers.
