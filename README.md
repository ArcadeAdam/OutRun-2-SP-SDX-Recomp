# OutRun 2 SP SDX • Portable kit

An unofficial Windows x64 port for the SDX 1.003 revision. This kit ships no game executable, generated game code, graphics, audio, saves or other original game files. You supply an extracted copy of the supported game. The installer reads that copy, validates 2,063 files and creates a separate local installation.

## Verifying Windows downloads

Microsoft Defender SmartScreen may warn about a new or unsigned build. Download from [this project's Releases](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/releases). In PowerShell, run `Get-FileHash .\YOUR-FILE -Algorithm SHA256` with the actual filename and compare it with the matching SHA-256 entry. If it differs, do not run the file.

For files with a GitHub build attestation, use `gh attestation verify .\YOUR-FILE -R davidptrssvea/OutRun-2-SP-SDX-Recomp` and check the reported workflow and revision. Older releases may have checksums only. Neither check is a Windows publisher signature or a guarantee of safety.

## 0.8.0-rc4

* Select **TAA Light**, **TAA Balanced** or **TAA Strong** under **Anti-aliasing** in the pause menu. This release also adjusts bright coastal surfaces and the way distant shadows appear.
* Press **Start** on the controller during a race to pause. Settings use smaller type and consistent styling for long profile names.
* The 120 Hz presentation path now prepares shaders during loading and reduces work at the starting line. Horizontal and vertical Split Screen share CRT processing for each pair of frames on supported hardware. The 4K shadow filter retains its sample pattern.
* For 4K Split Screen, choose **2160p** and **120 Hz** on a suitable display. The two views share one 3840 x 2160 output. Interpolation adds a display frame between simulation steps. Performance depends on your hardware, driver and display mode.

**Updating RC3**

Close the game and back up your installation. Extract the new kit over the old one, keeping the existing `Local` folder. Run `Setup.cmd`, leave the dump field empty and choose **Upgrade** to rebuild the runtime. Replacing the guide alone does not update the game. Your selected graphics profile may need a custom AA setting to enable TAA Strong.

## First drive

1. Extract the **Portable-win64** ZIP to a writable local folder such as `D:\Arcade\SDX`. Use a short path (90 characters or fewer) with ASCII characters. Spaces work. Avoid percent and exclamation marks. Keep the installation outside your game dump.
2. Run **Start.exe**. Select your extracted `or2g`, `disk0` or `Jennifer` folder. Choose **Verify**. The expected file is `disk0\Jennifer\Jennifer_VGA`, SHA-256 `08f8c25f1cfa76f5b413d57eff5a2cb38e875f459ef2d99a6d3ed9a1628f3725`. Disc images, archives and other revisions are unsupported. Restore any named missing or modified file from the same revision.
3. Pick your display, graphics profile, internal resolution and 60 or 120 Hz. Move a stick, press a trigger or use the arrow keys to check input. The guide tests up to two XInput controllers. The game uses SDL2.
4. Choose **Build & install**. Allow several minutes. The kit downloads about 117 MB of pinned MSYS2 packages, verifies every archive and compiles locally. No admin rights or preinstalled compiler, CMake, Git or Python needed. Your dump stays on your computer. Temporary tools and generated files are removed after the build.
5. Choose **Run benchmark** for an automatic Single Player drive, or **Save & play**. Future launches of **Start.exe** open Single Player and Split Screen from the same menu. Hold Shift while launching to reopen setup. You can also use **Setup.cmd**.

## Requirements

Use a recent x64 Windows 11 installation with .NET Framework 4.8, the system curl and tar with Zstandard support, a current graphics driver with an OpenGL 4.5 or newer compatibility profile and ARB fragment program support, and at least 3.2 GB free for setup. Internet access is needed for the initial build and rebuilds unless a verified package cache is supplied. The release is unsigned. Verify the archive checksum before running. Keep Windows security protections enabled.

## Graphics compatibility

The setup guide checks the driver after installing from the guide, before opening the game menu and before a benchmark. It also checks the actual rendering context at startup. Hold Shift while opening Start.exe to reopen setup after a failed check. Install the latest manufacturer driver if Windows is using Microsoft Basic Display Adapter.

The renderer chooses capabilities automatically. Drivers with complete NVIDIA vertex program support retain the original path. On other drivers, including compatible AMD and Intel drivers, the runtime translates the local vertex programs in memory to ARB vertex programs, adapts fragment program syntax and uses core OpenGL occlusion queries. This requires ARB vertex programs and at least 215 environment parameter slots. No shader files from the game are included. A driver version alone cannot establish compatibility.

The alternate path has been exercised on Mesa llvmpipe and on NVIDIA hardware. Physical AMD and Intel cards still need testing. For a graphics report include the GPU, driver version and the lines beginning with `[graphics]` from Local/setup.log. Remove private paths before sharing.

## Your local copy

Everything created during use stays under **Local**. Move the entire extracted folder while the game is closed. Make one shortcut to Start.exe. Recreate that shortcut after moving if necessary.

* **Local/OutRun.ini** and **Local/display.txt** store your preferences. **Local/Backups** contains settings snapshots. Restore settings loads the previous snapshot and saves your current settings first.
* The launcher, driver profiles, records, ghost runs, photos and custom music all live under Local. Put your own music in **Local/Custom Radio**. The pause menu contains graphics, controls, sound, arcade settings, camera, photo and Time Attack options.
* The setup benchmark applies the selected settings, uses isolated test records and reports average presentation rate and p99 interval for a short driving sample. It cannot certify sustained performance over a full race. 120 Hz adds interpolated frames where supported. Simulation remains at 60 ticks per second.
* For updates, close the game, back up Local and extract the new kit over the existing kit. Reopen setup and choose **Upgrade** or **Rebuild**. Leave the dump field empty to reuse verified local files, or select the original folder to repair modified files. Only listed game files are replaced during repair. User data is never part of a public build.
* After a move or update, hold Shift while starting the kit. Leave the game folder field empty and choose **Verify**. The guide checks the local game files, required runtime files and settings. If it reports invalid settings, back up your INI and restore a known good snapshot before applying changes.
* Keep Local private. **Never upload a configured installation**. Use the source ZIP for a repository and attach the clean portable ZIP to a release. See [BUILD.md](BUILD.md) and [NOTICE.md](NOTICE.md).

## LAN Link Mode

Two Windows PCs on the same home LAN can race as linked cabinets. Each PC runs one full-screen game and one local player. This reuses the original two-cabinet CommRace packets that Split Screen already exchanges on one PC.

1. Install the same kit revision on both PCs. Use wired Ethernet when you can.
2. Hold Shift, open setup, and pick the LAN adapter by name and IPv4 address. Enter the other cabinet's IPv4 address, UDP port (default **27015**), and role: **Host / P1**, **Join / P2**, or **Auto**.
3. Allow inbound UDP 27015 on both Windows firewalls for private networks.
4. Start **Link Mode** from the launcher, from setup, or with `Start.exe --link` (LaunchBox / BigBox can use that flag).
5. Each player chooses a car and course on their own cabinet. The race starts when both cabinets are ready, as on the original link.

If the peer is missing, the handshake times out (default 8 seconds) and that cabinet continues as normal Single Player. If the peer drops mid-race, the local player can keep driving; the remote car holds its last received state. Single Player and Split Screen are unchanged when Link Mode is not selected.

Link settings are stored in `Local/OutRun.ini` under `[Link]`: `adapter`, `bind`, `peer`, `port`, `role`, `timeout`, `delay`. The pause menu **Arcade settings → LAN link** can change the adapter for the next launch.

## Wheel force feedback

MOZA and other DirectInput wheels can take force from the original cabinet drive-board commands. Gamepad rumble is unchanged and stays on the controller path.

1. In MOZA Pit House, leave the wheel in its normal DirectInput mode. Set game force feedback strength near 100%, and turn off extra Pit House centering or damper so the game effects are not doubled. Start with a moderate maximum torque until the wheel feels safe.
2. Pause, open **Drivers & feedback → Wheel force feedback**. Turn feedback on, pick the wheel if more than one force-feedback device is connected, and use **Test wheel**.
3. Overall strength, constant force, spring, damper, rumble, invert, and minimum force are saved in `Local/OutRun.ini` under `[Wheel]`.
4. Leave **Diagnostic log** on for the first hardware session. The game writes raw drive-board packets and the effect values to `Local/ffb.log`.

Feedback stops on pause, menu, focus loss, and exit. Each cabinet or split-screen seat drives its own wheel. If the log shows no drive-board packets, the game did not open the serial port on that run; keep the log and the wheel selection for the next check.
