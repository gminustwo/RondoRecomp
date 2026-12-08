# Assembles the SDK that Setup compiles rondo.exe from (no game material):
#   sdk/sources.txt          runtime + frontend sources to compile (relative to sdk/), and
#                            -I (relative to sdk/) and -D options for them
#   sdk/src/rcheevos/...     RetroAchievements' client library (third_party/rcheevos)
#   sdk/src/lzma/...         the LZMA SDK's LZMA decoder, for .chd images (third_party/lzma)
#   sdk/src/audio/...        custom music's decoders: stb_vorbis, dr_mp3, dr_flac, dr_wav
#                            (third_party/stb_vorbis, third_party/dr_libs)
#   sdk/src/recomp_saves/... save sync's engine (third_party/recomp_saves), C++: Setup compiles
#                            the list's .cpp sources with zig c++ and links with it
#   sdk/src/runtime/...      runtime sources and headers
#   sdk/src/frontend/...     windowed frontend
#   sdk/include/SDL3/        SDL3 headers
#   sdk/lib/libSDL3.dll.a    SDL3 import library (Windows)
#   sdk/lib/libSDL3.so.0     SDL3 itself (Linux): linked against and copied next to rondo
#   sdk/lib/libSDL3.0.dylib  the same on macOS
#   sdk/bin/*.dll            DLLs copied next to rondo.exe (Windows)
#
# cmake -DSRC=<repo> -DOUT=<sdk dir> -DSDL_INC=<dir containing SDL3/>
#       -DSDL_LIB=<libSDL3.dll.a | libSDL3.so.0 | libSDL3.0.dylib> -DSDL_BIN=<dir with SDL3.dll> -P tools/make_sdk.cmake

set(RUNTIME_SOURCES
  runtime/cpu/huc6280.c
  runtime/cpu/huc6280_info.c
  runtime/pce/pce.c
  runtime/pce/video.c
  runtime/pce/disc.c
  runtime/pce/chd.c
  runtime/pce/discid.c
  runtime/pce/bios_hle.c
  runtime/pce/kanji_font.c
  runtime/pce/bram.c
  runtime/pce/sound.c
  runtime/pce/state.c
  runtime/recomp/dispatch.c)
set(FRONTEND_SOURCES
  tools/frontend/main.c
  tools/frontend/locate.c
  tools/frontend/game.c
  tools/frontend/pausemenu.c
  tools/frontend/moves.c
  tools/frontend/secret.c
  tools/frontend/torchglow.c
  tools/frontend/prompt.c
  tools/frontend/wide.c
  tools/frontend/titleart.c
  tools/frontend/subpix.c
  tools/frontend/input.c
  tools/frontend/binds.c
  tools/frontend/menu.c
  tools/frontend/settings.c
  tools/frontend/video.c
  tools/frontend/theme.c
  tools/frontend/ui_fonts.c
  tools/frontend/http.c
  tools/frontend/achievements.c
  tools/frontend/update.c
  tools/frontend/child.c
  tools/frontend/showcase.c
  tools/frontend/discord.c
  tools/frontend/music.c
  tools/frontend/music_codecs.c
  tools/frontend/savesync.cpp)
# save sync's engine (C++17), the same files in every port that has it
set(SYNC_SOURCES
  recomp_saves_client.cpp
  recomp_saves_sync.cpp)
include("${SRC}/tools/rcheevos_sources.cmake")

file(REMOVE_RECURSE "${OUT}")
foreach(dir cpu pce recomp)
  file(COPY "${SRC}/runtime/${dir}" DESTINATION "${OUT}/src/runtime"
       FILES_MATCHING PATTERN "*.c" PATTERN "*.h")
endforeach()
file(COPY "${SRC}/tools/frontend/" DESTINATION "${OUT}/src/frontend"
     FILES_MATCHING PATTERN "*.c" PATTERN "*.cpp" PATTERN "*.h")
file(COPY "${SRC}/third_party/recomp_saves/" DESTINATION "${OUT}/src/recomp_saves"
     FILES_MATCHING PATTERN "*.cpp" PATTERN "*.h")
file(COPY "${SRC}/third_party/rcheevos/include" "${SRC}/third_party/rcheevos/src" "${SRC}/third_party/rcheevos/LICENSE"
     DESTINATION "${OUT}/src/rcheevos")
# the LZMA SDK's LZMA decoder (.chd images, runtime/pce/chd.c)
foreach(f LzmaDec.c LzmaDec.h 7zTypes.h Precomp.h Compiler.h)
  file(COPY "${SRC}/third_party/lzma/${f}" DESTINATION "${OUT}/src/lzma")
endforeach()
# custom music's decoders (tools/frontend/music_codecs.c)
file(COPY "${SRC}/third_party/stb_vorbis/stb_vorbis.c" DESTINATION "${OUT}/src/audio")
foreach(f dr_mp3.h dr_flac.h dr_wav.h)
  file(COPY "${SRC}/third_party/dr_libs/${f}" DESTINATION "${OUT}/src/audio")
endforeach()
# the capture input script, used by rondo.exe --autotest-features
file(COPY "${SRC}/tools/recomp/capture_script.h" DESTINATION "${OUT}/src/frontend")
file(COPY "${SDL_INC}/SDL3" DESTINATION "${OUT}/include")
# configure_file copies what a symlink (libSDL3.so.0 -> libSDL3.so.0.x.y) points to
get_filename_component(sdl_lib_name "${SDL_LIB}" NAME)
configure_file("${SDL_LIB}" "${OUT}/lib/${sdl_lib_name}" COPYONLY)
foreach(dll SDL3.dll libiconv-2.dll)
  if(EXISTS "${SDL_BIN}/${dll}")
    file(COPY "${SDL_BIN}/${dll}" DESTINATION "${OUT}/bin")
  endif()
endforeach()

set(list "# compiled by Setup together with build/gen/*.c (-I paths are relative to sdk/)\n")
string(APPEND list "-Isrc/rcheevos/include\n")
string(APPEND list "-Isrc/lzma\n")
string(APPEND list "-Isrc/audio\n")
string(APPEND list "-Isrc/recomp_saves\n")
string(APPEND list "src/lzma/LzmaDec.c\n")
foreach(d ${RCHEEVOS_DEFINES})
  string(APPEND list "-D${d}\n")
endforeach()
foreach(s ${RUNTIME_SOURCES})
  string(APPEND list "src/${s}\n")
endforeach()
foreach(s ${FRONTEND_SOURCES})
  string(REPLACE "tools/frontend/" "frontend/" s "${s}")
  string(APPEND list "src/${s}\n")
endforeach()
foreach(s ${RCHEEVOS_SOURCES})
  string(APPEND list "src/rcheevos/${s}\n")
endforeach()
foreach(s ${SYNC_SOURCES})
  string(APPEND list "src/recomp_saves/${s}\n")
endforeach()
file(WRITE "${OUT}/sources.txt" "${list}")
