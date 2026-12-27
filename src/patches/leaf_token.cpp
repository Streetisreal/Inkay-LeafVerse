/*  Copyright 2026 Streetisreal (LeafVerse)

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

/*
 * LeafVerse sign-in.
 *
 * When Miiverse asks nn::act for an independent service token, LeafVerse's
 * own token is returned instead of Pretendo's. The token is
 * base64(xor("pid,key,country,0,0,0/0/0,0,0", LEAF_TOKEN_KEY)). The key is
 * a random string kept per account on the SD card in
 * sd:/wiiu/leaf/acc_<pid>_key.txt, so a console stays linked to its
 * LeafVerse account. No birthday, gender or serial number is sent.
 * Every other app still gets its normal Pretendo token.
 */

#include "leaf_token.h"
#include "config.h"
#include "utils/logger.h"

#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <function_patcher/function_patching.h>
#include <nn/act.h>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <vector>

extern "C" nn::Result leaf_GetCountry(char *country) asm("GetCountry__Q2_2nn3actFPc");

namespace {
    constexpr char OLV_CLIENT_ID[] = "87cd32617f1985439ea608c2746e4610";
    constexpr char LEAF_TOKEN_KEY[] = "4PJ6irIjYC4buMyF";
    constexpr char LEAF_DIR_PARENT[] = "fs:/vol/external01/wiiu";
    constexpr char LEAF_DIR[] = "fs:/vol/external01/wiiu/leaf";
    constexpr size_t TOKEN_MAX = 513;
    constexpr size_t NEW_KEY_LENGTH = 32;

    char cached_token[TOKEN_MAX];
    uint32_t cached_pid = 0;
    std::vector<PatchedFunctionHandle> token_patches;

    uint64_t mix64(uint64_t z) {
        z += 0x9E3779B97F4A7C15ULL;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }

    void make_key(char *out, size_t length, uint32_t pid) {
        static const char charset[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
        uint64_t state = mix64(static_cast<uint64_t>(OSGetTime()) ^ (static_cast<uint64_t>(pid) << 32));
        for (int i = 0; i < 64; i++) {
            uint64_t before = OSGetTick();
            OSSleepTicks(OSMicrosecondsToTicks(20 + (state & 63)));
            uint64_t after = OSGetTick();
            state = mix64(state ^ (after - before) ^ (static_cast<uint64_t>(OSGetSystemTime()) << 17) ^
                          static_cast<uint64_t>(reinterpret_cast<uintptr_t>(&state)));
        }
        for (size_t i = 0; i < length; i++) {
            uint32_t pick;
            do {
                state = mix64(state ^ static_cast<uint64_t>(OSGetTick()));
                pick = static_cast<uint32_t>(state & 63);
            } while (pick >= sizeof(charset) - 1);
            out[i] = charset[pick];
        }
        out[length] = '\0';
    }

    bool key_is_valid(const char *key) {
        size_t len = strlen(key);
        if (len < 8 || len > 64) return false;
        for (size_t i = 0; i < len; i++) {
            if (key[i] <= ' ' || key[i] >= 127 || key[i] == ',') return false;
        }
        return true;
    }

    bool load_or_create_key(uint32_t pid, char *key, size_t key_size) {
        char path[96];
        snprintf(path, sizeof(path), "%s/acc_%u_key.txt", LEAF_DIR, pid);

        if (FILE *in = fopen(path, "r")) {
            char line[96] = {};
            bool got = fgets(line, sizeof(line), in) != nullptr;
            fclose(in);
            if (got) {
                size_t len = strlen(line);
                while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' ')) line[--len] = '\0';
                if (key_is_valid(line) && len < key_size) {
                    memcpy(key, line, len + 1);
                    return true;
                }
            }
            DEBUG_FUNCTION_LINE("LeafVerse: key file was unreadable, making a new one");
        }

        mkdir(LEAF_DIR_PARENT, 0777);
        if (mkdir(LEAF_DIR, 0777) != 0 && errno != EEXIST) {
            DEBUG_FUNCTION_LINE("LeafVerse: could not create %s", LEAF_DIR);
            return false;
        }

        char fresh[NEW_KEY_LENGTH + 1];
        make_key(fresh, NEW_KEY_LENGTH, pid);

        FILE *out = fopen(path, "w");
        if (!out) {
            DEBUG_FUNCTION_LINE("LeafVerse: could not write %s", path);
            return false;
        }
        bool ok = fputs(fresh, out) >= 0;
        ok = (fclose(out) == 0) && ok;
        if (!ok || key_size <= NEW_KEY_LENGTH) return false;
        memcpy(key, fresh, NEW_KEY_LENGTH + 1);
        return true;
    }

    void base64_encode(const unsigned char *in, size_t len, char *out, size_t out_size) {
        static const char table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        size_t o = 0;
        for (size_t i = 0; i < len && o + 4 < out_size; i += 3) {
            uint32_t v = in[i] << 16;
            if (i + 1 < len) v |= in[i + 1] << 8;
            if (i + 2 < len) v |= in[i + 2];
            out[o++] = table[(v >> 18) & 63];
            out[o++] = table[(v >> 12) & 63];
            out[o++] = (i + 1 < len) ? table[(v >> 6) & 63] : '=';
            out[o++] = (i + 2 < len) ? table[v & 63] : '=';
        }
        out[o] = '\0';
    }

    int32_t leaf_token_for(char *token, const char *client_id) {
        if (!token || !client_id || strcmp(client_id, OLV_CLIENT_ID) != 0) return -1;
        if (!Config::connect_to_network || cached_token[0] == '\0') return -1;
        size_t len = strlen(cached_token);
        memcpy(token, cached_token, len + 1);
        return 0;
    }
}

DECL_FUNCTION(int32_t, leaf_AIST_menu, char *token, const char *client_id, uint32_t cache_seconds, bool a, bool b) {
    if (leaf_token_for(token, client_id) == 0) return 0;
    return real_leaf_AIST_menu(token, client_id, cache_seconds, a, b);
}

DECL_FUNCTION(int32_t, leaf_AIST_miiverse, char *token, const char *client_id, uint32_t cache_seconds, bool a, bool b) {
    if (leaf_token_for(token, client_id) == 0) return 0;
    return real_leaf_AIST_miiverse(token, client_id, cache_seconds, a, b);
}

void leaf_token_refresh() {
    if (!Config::connect_to_network) {
        cached_token[0] = '\0';
        return;
    }

    nn::act::Initialize();
    uint32_t pid = nn::act::GetSlotNo() != 0 ? nn::act::GetPrincipalId() : 0;
    char country[4] = {};
    if (pid != 0) leaf_GetCountry(country);
    nn::act::Finalize();

    if (pid == 0) {
        cached_token[0] = '\0';
        cached_pid = 0;
        return;
    }
    if (pid == cached_pid && cached_token[0] != '\0') return;

    char key[72] = {};
    if (!load_or_create_key(pid, key, sizeof(key))) {
        cached_token[0] = '\0';
        cached_pid = 0;
        return;
    }
    if (!country[0] || strchr(country, ',')) strcpy(country, "US");

    char plain[160];
    int len = snprintf(plain, sizeof(plain), "%u,%s,%s,0,0,0/0/0,0,0", pid, key, country);
    if (len <= 0 || len >= static_cast<int>(sizeof(plain))) {
        cached_token[0] = '\0';
        cached_pid = 0;
        return;
    }
    for (int i = 0; i < len; i++) {
        plain[i] ^= LEAF_TOKEN_KEY[i % (sizeof(LEAF_TOKEN_KEY) - 1)];
    }
    base64_encode(reinterpret_cast<unsigned char *>(plain), len, cached_token, sizeof(cached_token));
    memset(plain, 0, sizeof(plain));
    memset(key, 0, sizeof(key));
    cached_pid = pid;
    DEBUG_FUNCTION_LINE_VERBOSE("LeafVerse: sign-in token ready for this account");
}

void leaf_token_install() {
    auto add_patch = [](function_replacement_data_t repl, const char *name) {
        PatchedFunctionHandle handle = 0;
        if (FunctionPatcher_AddFunctionPatch(&repl, &handle, nullptr) != FUNCTION_PATCHER_RESULT_SUCCESS) {
            DEBUG_FUNCTION_LINE("LeafVerse: failed to patch %s", name);
            return;
        }
        token_patches.push_back(handle);
    };
    add_patch(REPLACE_FUNCTION_FOR_PROCESS(leaf_AIST_menu, LIBRARY_NN_ACT, AcquireIndependentServiceToken__Q2_2nn3actFPcPCcUibT4, FP_TARGET_PROCESS_GAME_AND_MENU), "AcquireIndependentServiceToken (games)");
    add_patch(REPLACE_FUNCTION_FOR_PROCESS(leaf_AIST_miiverse, LIBRARY_NN_ACT, AcquireIndependentServiceToken__Q2_2nn3actFPcPCcUibT4, FP_TARGET_PROCESS_MIIVERSE), "AcquireIndependentServiceToken (Miiverse)");
}

void leaf_token_remove() {
    for (auto handle : token_patches) {
        FunctionPatcher_RemoveFunctionPatch(handle);
    }
    token_patches.clear();
    cached_token[0] = '\0';
    cached_pid = 0;
}
