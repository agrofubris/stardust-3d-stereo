# Status

Super Stardust HD (NPEA00014) is an experimental, title-specific recompilation. The repository
contains the target's recompiler inputs and a native runtime, but compatibility is not complete.

On the current Windows stereo branch, the maintainer completed a full playthrough and verified
interlaced eye order on their display. The gameplay hang reported for the upstream alpha remains
open. Graphics fidelity and compatibility across other systems remain under test.

For the upstream alpha, the command-line builder was verified on Windows with Visual Studio 2026
and firmware 4.93. The 52-test CTest run passed, including `game_boot`. Two optional SPU LZMA tests
were skipped because their external fixture was unavailable. The stereo branch has also been built
with Visual Studio 2022 and firmware 4.93.
