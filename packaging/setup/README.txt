ss3x-recomp portable preview

Start ss3x-recomp.exe on Windows or ss3x-recomp on Linux. Keep this whole folder together
on a writable drive. On Linux, check your Steam library if you selected Add to Steam.
You can also add ss3x-recomp manually as a non-Steam game. Update the shortcut
if you move the folder. You need a Vulkan driver and sound.
Linux also needs SDL2, libpng16, zlib and PulseAudio or a compatible server.

The original disc image and installer are no longer needed to play.
Keep your original media for recovery. Your game data is in data/ssx3.pak.
Keep portable.txt beside the executable. Back up userdata before moving
the game. It contains settings, saves, replays and recovery files.

If you installed Remix, use --classic for one launch with original art.
To change the default, close the game and set interface_style under [video]
in userdata/settings.toml to "classic" or "remix". Remix needs mods/remix.

Choose Check for updates to find the latest stable Classic installer from
github.com/integerQuant/ss3x-recomp. On Linux choose Update Setup. Setup
checks the download and reopens. A private Remix installer saves Classic
beside itself. On Windows choose Open MSI, complete the installation and
use Update portable copy from Start. Your original Setup stays in place.

To update your game, close it and choose Update existing game in Setup.
Select this folder and confirm Update. Keep the installed game data in place.
Setup preserves userdata, artwork and shortcuts. If interrupted while replacing
files, run the same update again. New installations still require an ISO.
