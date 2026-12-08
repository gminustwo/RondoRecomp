/* Save sync with the player's own save server (third_party/recomp_saves, the engine the ports
 * share; recomp_saves_c.h has the rest of its calls: before boot, around save writes, at quit,
 * its status and the conflict's two answers). The save is the backup RAM, bram.bin (the English
 * patch) and bram-ja.bin (the Japanese original) in the profile folder, sent as one bundle;
 * nothing else there (settings, states, disc paths) is ever sent. It is on only when the
 * profile folder has save_server.json, and test runs never start it. C++ (savesync.cpp). */
#pragma once

#include <stdio.h>

#include "recomp_saves_c.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 1: on. profile_dir: the profile folder (locate_profile_dir); version: sent with uploads
 * ("Rondo Recomp 1.5"); log: each line as it happens (without "[sync] "), or NULL. */
int rondo_sync_start(const char *profile_dir, const char *version, void (*log)(const char *line));
/* Where the player is ("Stage 3, Richter"), sent with the next upload. */
void rondo_sync_note(const char *where);
/* This session's sync lines, "[sync] hh:mm:ss ...", for rondo.log. */
void rondo_sync_write_log(FILE *f);

#ifdef __cplusplus
}
#endif
