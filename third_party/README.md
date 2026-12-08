# Third-party code

| Folder | What | Version | License | Used by |
|---|---|---|---|---|
| `rcheevos/` | RetroAchievements' client library | 12.5.0 | MIT | the game (RetroAchievements) |
| `lzma/` | the LZMA SDK's 7z decoder (`C/` of 7-Zip, the files its `Util/7z` sample builds from, without `7zFile.c`'s use: Setup reads through SDL) | 7-Zip 26.05, from github.com/ip7z/7zip | public domain | Setup (`tools/setup/sevenzip.c`): `.7z` input; its LZMA decoder (`LzmaDec.c`, in the SDK as `src/lzma`) also the game and Setup (`runtime/pce/chd.c`): `.chd` images |
| `stb_vorbis/` | Ogg Vorbis decoder, `stb_vorbis.c` | 1.22, nothings/stb commit 1ee679ca2ef753a528db5ba6801e1067b40481b8 | public domain or MIT | Setup (`tools/setup/vc.c`): Virtual Console audio; the game (`tools/frontend/music.c`): custom music in Ogg Vorbis |
| `dr_libs/` | MP3, FLAC and WAV decoders, `dr_mp3.h` (based on minimp3, CC0), `dr_flac.h`, `dr_wav.h` | mackron/dr_libs commit dfbebc36e7a17a0f9511798c1bd77d96f0e74413 (2026-11-26: dr_mp3 0.7.5, dr_flac 0.13.5, dr_wav 0.14.7, not yet released, the fixes after the last releases) | public domain or MIT-0 | the game (`tools/frontend/music.c`): custom music in MP3, FLAC and WAV |
| `recomp_saves/` | save sync's engine, the same files in every port that has it (`recomp_saves_client`, `recomp_saves_sync`, `recomp_saves_c.h`), from the recomp-saves project's `client/`, unchanged | recomp-saves commit 96b2597 | the port's own | the game (`tools/frontend/savesync.cpp`): save sync with the player's own save server |
