#pragma once

#include "../bambu_rfid.h"

#include <gui/view_dispatcher.h>

enum class BrMagicFamily : uint8_t {
    Unknown,
    Gen1A,
    Gen1B,
    Gen1Alt,
    Mf4Unsupported,
    Ufuid,
    Gen2,
    Gen3,
    Gen4,
};

struct BrWriteResult {
    bool ok;
    bool locked;
    bool blanked;
    // Test mode only: a verified Gen2/CUID clone left without a permanent lock.
    bool unlocked;
    BrMagicFamily family;
    char family_name[24];
    char message[160];
};


struct BrWipeContext {
    ViewDispatcher* dispatcher;
    volatile bool* cancel;
    uint32_t done_event;
    uint32_t progress_event;
    BrWriteResult* result;
};

struct BrWriteContext {
    Storage* storage;
    ViewDispatcher* dispatcher;
    volatile bool* cancel;
    uint32_t done_event;
    uint32_t progress_event;
    char source_path[BR_PATH_MAX];
    // Advanced > Unlocked CUID. When set, a Gen2/CUID tag that reaches the
    // no-lock fallback keeps its clone if it re-verifies, instead of being blanked.
    bool allow_unlocked_cuid;
    BrWriteResult* result;
};

int32_t br_write_worker(void* context);
int32_t br_wipe_worker(void* context);
const char* br_magic_family_name(BrMagicFamily family);
